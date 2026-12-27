/* ---------- headers */

#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "cseries/progress.h"
#include "errors/error_report.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "physics/bsp2d.h"
#include "physics/bsp3d.h"
#include "tool/geometry/collision_geometry/bsp_chopper.h"
#include "tool/geometry/collision_geometry/collision_geometry.h"
#include "tool/geometry/collision_geometry/real_polygon.h"

#include <float.h>
#include <stdio.h>

/* ---------- constants */

#define THIS_FILE ".\\geometry\\collision_geometry\\build_collision_bsp.cpp"

#define BSP2D_EPSILON (1.0f / 8192.0f)
#define BSP3D_EPSILON (1.0f / 4096.0f)

/* test_surface */
enum
{
	_surface_below_plane_bit = 0,
	_surface_above_plane_bit
};

/* ---------- types */

/* the surfaces of a leaf that lie in one plane */
struct surface_plane_s
{
	long plane_designator;
	array_template<long> surface_indices;
};

struct leaf_s
{
	surface_plane_s &get_surface_plane(long plane_designator)
	{
		for (long surface_plane_index = 0; surface_plane_index < surface_planes.count; surface_plane_index++)
		{
			surface_plane_s &surface_plane = surface_planes.element(surface_plane_index);

			if (surface_plane.plane_designator == plane_designator)
			{
				return surface_plane;
			}
		}

		surface_plane_s &surface_plane = surface_planes.new_element();

		surface_plane.plane_designator = plane_designator;

		return surface_plane;
	}

	array_template<surface_plane_s> surface_planes;
};

/* Chops the surfaces into the leaves. */
struct surface_axe_s : public bsp_polygon_chopper
{
	surface_axe_s(collision_geometry const *geometry, array_template<leaf_s> *leaves)
		: bsp_polygon_chopper(geometry->bsp3d_nodes.count, geometry->bsp3d_nodes.get_elements(), geometry->planes.count, geometry->planes.get_elements(), -BSP3D_EPSILON, false, false),
		geometry(geometry),
		leaves(leaves)
	{
	}

	void chop(long surface_index)
	{
		real_polygon3d polygon;

		this->surface_index = surface_index;
		polygon.resize(MAXIMUM_VERTICES_PER_COLLISION_SURFACE);
		polygon.resize(geometry->collision_surface_polygon(surface_index, polygon.get_elements()));
		bsp_polygon_chopper::chop(polygon, geometry->surfaces.element(surface_index).plane_designator);
	}

	virtual void leaf_handler(long leaf_index, real_polygon3d const &polygon, long on_node_index)
	{
		if (leaf_index != NONE && on_node_index != NONE)
		{
			leaf_s &leaf = leaves->element(leaf_index);
			surface_plane_s &surface_plane = leaf.get_surface_plane(polygon_plane_designator);

			surface_plane.surface_indices.new_element() = surface_index;
		}
	}

	collision_geometry const *geometry;
	array_template<leaf_s> *leaves;
	long surface_index;
};

struct collision_bsp_engineer_s
{
	collision_bsp_engineer_s(collision_geometry &geometry)
		: geometry(geometry)
	{
	}

	void build_leaves();
	void build_collision_leaves();

	word build_leaf_flags(leaf_s const &leaf);
	long build_bsp2d(short projection, bool projection_sign, array_template<long> &surface_indices);
	bool find_splitting_plane(short projection, bool projection_sign, array_template<long> const &surface_indices, real_plane2d &splitting_plane);
	double compute_split_cost(short projection, bool projection_sign, array_template<long> const &surface_indices, real_plane2d const &plane);
	void build_surface_indices(short projection, bool projection_sign, array_template<long> const &surface_indices, real_plane2d const &plane, array_template<long> &below_surface_indices, array_template<long> &above_surface_indices);
	byte test_surface(real_plane2d const &plane, short projection, bool projection_sign, long surface_index);

	collision_geometry &geometry;
	array_template<leaf_s> leaves;
	array_template<unsigned long> overlapping_surface_flags; // the surfaces that are in an error report already
};

/* ---------- code */

bool collision_geometry::build_collision_bsp()
{
	bool success = false;

	match_assert(THIS_FILE, 133, !TEST_BIT(status_flags, _collision_geometry_status_built_collision_bsp_bit));

	{
		collision_bsp_engineer_s engineer(*this);

		engineer.build_leaves();
		engineer.build_collision_leaves();

		if (TEST_FLAG(parameter_flags, _collision_geometry_verbose_bit))
		{
			// "built collision bsp - %d leaves %d bsp2d nodes %d bsp2d references\n"
			wprintf(c_string_resource(3458).c_str(), leaves.count, bsp2d_nodes.count, bsp2d_references.count);
		}

		success = true;
	}

	SET_FLAG(status_flags, _collision_geometry_status_built_collision_bsp_bit, true);

	return success;
}

void collision_bsp_engineer_s::build_leaves()
{
	if (geometry.bsp3d_nodes.count > 0)
	{
		surface_axe_s surface_axe(&geometry, &leaves);

		leaves.resize(geometry.leaf_count);

		progress_new(c_string_resource(5068).c_str()); // "building initial leaves..."
		for (long surface_index = 0; surface_index < geometry.surfaces.count; surface_index++)
		{
			progress_update(surface_index, geometry.surfaces.count);
			if (geometry.surface_is_valid(surface_index))
			{
				surface_axe.chop(surface_index);
			}
		}
		progress_done();
	}
}

void collision_bsp_engineer_s::build_collision_leaves()
{
	geometry.leaves.resize(0);
	geometry.bsp2d_references.resize(0);
	geometry.bsp2d_nodes.resize(0);

	geometry.leaves.resize(geometry.leaf_count);
	overlapping_surface_flags.resize(BIT_VECTOR_SIZE_IN_LONGS(geometry.surfaces.count));

	progress_new(c_string_resource(5069).c_str()); // "building collision leaves..."
	for (long leaf_index = 0; leaf_index < geometry.leaf_count; leaf_index++)
	{
		leaf_s &leaf = leaves.element(leaf_index);
		large_collision_leaf &collision_leaf = geometry.leaves.element(leaf_index);

		progress_update(leaf_index, geometry.leaf_count);

		collision_leaf.flags = build_leaf_flags(leaf);
		collision_leaf.bsp2d_reference_count = (short)leaf.surface_planes.count;
		collision_leaf.first_bsp2d_reference_index = leaf.surface_planes.count ? geometry.bsp2d_references.count : NONE;
		geometry.bsp2d_references.resize(geometry.bsp2d_references.count + (short)collision_leaf.bsp2d_reference_count);

		for (long surface_plane_index = 0; surface_plane_index < leaf.surface_planes.count; surface_plane_index++)
		{
			surface_plane_s &surface_plane = leaf.surface_planes.element(surface_plane_index);
			large_bsp2d_reference &reference = geometry.bsp2d_references.element(collision_leaf.first_bsp2d_reference_index + surface_plane_index);
			real_plane3d const &plane = geometry.planes.element(LARGE_BSP3D_DESIGNATOR_INDEX(surface_plane.plane_designator));
			short projection = projection_from_vector3d(&plane.n);
			bool projection_sign = projection_sign_from_vector3d(&plane.n, projection) != LARGE_BSP3D_DESIGNATOR_FLAG(surface_plane.plane_designator);

			reference.plane_designator = surface_plane.plane_designator;
			reference.root_index = build_bsp2d(projection, projection_sign, surface_plane.surface_indices);
		}
	}
	progress_done();
}

word collision_bsp_engineer_s::build_leaf_flags(leaf_s const &leaf)
{
	word flags = 0;

	for (long surface_plane_index = 0; surface_plane_index < leaf.surface_planes.count; surface_plane_index++)
	{
		surface_plane_s const &surface_plane = leaf.surface_planes.element(surface_plane_index);

		for (long surface_index = 0; surface_index < surface_plane.surface_indices.count; surface_index++)
		{
			long collision_surface_index = surface_plane.surface_indices.element(surface_index);

			if (TEST_FLAG(geometry.surfaces.element(collision_surface_index).flags, _collision_surface_two_sided_bit))
			{
				SET_FLAG(flags, _collision_leaf_contains_two_sided_bit, true);
				break;
			}
		}
	}

	return flags;
}

/* Returns a child index: of a node, or of the only surface. */
long collision_bsp_engineer_s::build_bsp2d(short projection, bool projection_sign, array_template<long> &surface_indices)
{
	long child_index = NONE;
	bool reported = false;
	real_plane2d plane;

	/* Surfaces that no plane divides lie on top of each other: drop the smallest ones. */
	while (surface_indices.count > 1 && !find_splitting_plane(projection, projection_sign, surface_indices, plane))
	{
		if (!reported)
		{
			long report_index = NONE;

			for (long index = 0; index < surface_indices.count; index++)
			{
				long surface_index = surface_indices.element(index);

				if (!overlapping_surface_flags.bit_vector_test_flag(surface_index))
				{
					if (report_index == NONE)
					{
						char surface_string[512];

						csstrnzcpy(surface_string, "", sizeof(surface_string));
						for (long string_index = 0; string_index < surface_indices.count; string_index++)
						{
							long string_surface_index = surface_indices.element(string_index);
							array_template<long> const &triangle_designators = geometry.surface_to_connected_triangle_designators.element(string_surface_index).triangle_designators;
							long unused = 0; // the original has a local here that it only clears

							if (string_index > 0)
							{
								csstrnzcat(surface_string, ", ", sizeof(surface_string));
							}
							csnzappendf(surface_string, sizeof(surface_string), "%d(", string_surface_index);

							for (long triangle_index = 0; triangle_index < triangle_designators.count; triangle_index++)
							{
								long triangle_designator = triangle_designators.element(triangle_index);
								long connected_triangle_index = LARGE_BSP3D_DESIGNATOR_INDEX(triangle_designator);
								bool reversed = LARGE_BSP3D_DESIGNATOR_FLAG(triangle_designator);

								if (triangle_index > 0)
								{
									csstrnzcat(surface_string, ", ", sizeof(surface_string));
								}
								csnzappendf(surface_string, sizeof(surface_string), "%d%c", connected_triangle_index, reversed ? 'b' : 'f');
							}

							csstrnzcat(surface_string, ")", sizeof(surface_string));
							if (strlen(surface_string) + 128 >= sizeof(surface_string))
							{
								csstrnzcat(surface_string, ", [... more]", sizeof(surface_string));
								break;
							}
						}

						report_index = match_report_warning(THIS_FILE, 328)(geometry.error_state, "overlapping surfaces", "(surfaces %s) - may be caused by t-junctions or slivers from the triangle chopper", surface_string);
					}

					geometry.error_add_collision_surface(report_index, surface_index, global_real_argb_red);
					overlapping_surface_flags.bit_vector_set_flag(surface_index, true);
				}
			}

			if (report_index != NONE)
			{
				reported = true;
			}
		}

		real smallest_area = REAL_MAX;
		long smallest_index = NONE;

		for (long index = 0; index < surface_indices.count; index++)
		{
			real area = geometry.collision_surface_area(surface_indices.element(index));

			if (smallest_area > area)
			{
				smallest_area = area;
				smallest_index = index;
			}
		}
		surface_indices.delete_element(smallest_index);
	}

	if (surface_indices.count > 1)
	{
		long node_index = geometry.bsp2d_nodes.new_element_index();
		array_template<long> below_surface_indices;
		array_template<long> above_surface_indices;

		build_surface_indices(projection, projection_sign, surface_indices, plane, below_surface_indices, above_surface_indices);

		long below_child_index = build_bsp2d(projection, projection_sign, below_surface_indices);
		long above_child_index = build_bsp2d(projection, projection_sign, above_surface_indices);
		large_bsp2d_node &node = geometry.bsp2d_nodes.element(node_index);

		node.plane = plane;
		node.child_indices[0] = below_child_index;
		node.child_indices[1] = above_child_index;
		child_index = node_index;
	}
	else
	{
		child_index = surface_indices.element(0) | k_large_bsp2d_leaf_flag;
	}

	return child_index;
}

/* Tries the lines through all edges of the surfaces. */
bool collision_bsp_engineer_s::find_splitting_plane(short projection, bool projection_sign, array_template<long> const &surface_indices, real_plane2d &splitting_plane)
{
	double best_cost = DBL_MAX;

	for (long index = 0; index < surface_indices.count; index++)
	{
		long surface_index = surface_indices.element(index);
		long first_edge_index = geometry.surfaces.element(surface_index).first_edge_index;
		long edge_index = first_edge_index;

		do
		{
			large_collision_edge const &edge = geometry.edges.element(edge_index);
			bool edge_side = edge.surface_indices[1] == surface_index;
			real_point2d p0;
			real_point2d p1;
			real_plane2d plane;

			project_point3d(&geometry.vertices.element(edge.vertex_indices[edge_side]).point, projection, projection_sign, &p0);
			project_point3d(&geometry.vertices.element(edge.vertex_indices[!edge_side]).point, projection, projection_sign, &p1);
			plane2d_from_points(&plane, &p0, &p1);

			double cost = compute_split_cost(projection, projection_sign, surface_indices, plane);

			if (best_cost > cost)
			{
				best_cost = cost;
				splitting_plane = plane;
			}

			edge_index = edge.edge_indices[edge_side];
		}
		while (edge_index != first_edge_index);
	}

	return best_cost < DBL_MAX;
}

/* DBL_MAX for a plane that does not divide the surfaces */
double collision_bsp_engineer_s::compute_split_cost(short projection, bool projection_sign, array_template<long> const &surface_indices, real_plane2d const &plane)
{
	double cost = DBL_MAX;
	long below_count = 0;
	long above_count = 0;

	for (long index = 0; index < surface_indices.count; index++)
	{
		byte flags = test_surface(plane, projection, projection_sign, surface_indices.element(index));

		if (TEST_FLAG(flags, _surface_below_plane_bit))
		{
			below_count++;
		}
		if (TEST_FLAG(flags, _surface_above_plane_bit))
		{
			above_count++;
		}
	}

	if (below_count > 0 && below_count < surface_indices.count && above_count > 0 && above_count < surface_indices.count)
	{
		cost = bsp_plane_split_cost(below_count, above_count);
	}

	return cost;
}

void collision_bsp_engineer_s::build_surface_indices(short projection, bool projection_sign, array_template<long> const &surface_indices, real_plane2d const &plane, array_template<long> &below_surface_indices, array_template<long> &above_surface_indices)
{
	for (long index = 0; index < surface_indices.count; index++)
	{
		long surface_index = surface_indices.element(index);
		byte flags = test_surface(plane, projection, projection_sign, surface_index);

		if (TEST_FLAG(flags, _surface_below_plane_bit))
		{
			below_surface_indices.new_element() = surface_index;
		}
		if (TEST_FLAG(flags, _surface_above_plane_bit))
		{
			above_surface_indices.new_element() = surface_index;
		}
	}
}

byte collision_bsp_engineer_s::test_surface(real_plane2d const &plane, short projection, bool projection_sign, long surface_index)
{
	byte flags = 0;
	long first_edge_index = geometry.surfaces.element(surface_index).first_edge_index;
	long edge_index = first_edge_index;

	do
	{
		large_collision_edge const &edge = geometry.edges.element(edge_index);
		bool edge_side = edge.surface_indices[1] == surface_index;
		real_point2d p;
		real distance;

		project_point3d(&geometry.vertices.element(edge.vertex_indices[edge_side]).point, projection, projection_sign, &p);
		distance = plane2d_distance_to_point(&plane, &p);
		if (distance < -BSP2D_EPSILON)
		{
			SET_FLAG(flags, _surface_below_plane_bit, true);
		}
		if (distance > BSP2D_EPSILON)
		{
			SET_FLAG(flags, _surface_above_plane_bit, true);
		}
		if (TEST_FLAG(flags, _surface_below_plane_bit) && TEST_FLAG(flags, _surface_above_plane_bit))
		{
			break;
		}

		edge_index = edge.edge_indices[edge_side];
	}
	while (edge_index != first_edge_index);

	return flags;
}
