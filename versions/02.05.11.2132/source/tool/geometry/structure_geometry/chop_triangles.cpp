/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/progress.h"
#include "errors/error_report.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "physics/bsp3d.h"
#include "tool/geometry/collision_geometry/bsp_chopper.h"
#include "tool/geometry/collision_geometry/collision_geometry.h"
#include "tool/geometry/collision_geometry/real_polygon.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"
#include "tool/geometry/structure_geometry/structure_builder.h"

#include <math.h>
#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "geometry\\structure_geometry\\chop_triangles.cpp"

/* a triangle may be this far on the other side of a portal, or have this much area there */
#define MINIMUM_SPLIT_DISTANCE (1.0f / 1024.0f)
#define MINIMUM_SPLIT_AREA (1.0f / 1024.0f)

/* ---------- types */

/* Cuts triangles at the portals, until each one is in only one cluster. */
struct triangle_cluster_axe_s : public bsp_polygon_chopper
{
	triangle_cluster_axe_s(structure_builder &builder);

	long chop(long triangle_index);
	bool triangle_should_be_chopped(long triangle_index);
	bool triangle_intersects_portal(long triangle_index, long portal_index, real epsilon);
	virtual void leaf_handler(long leaf_index, real_polygon3d const &polygon, long on_node_index);

	connected_geometry *connected;
	bool verbose;
	bool debug;
	array_template<long> &connected_to_bsp_plane_indices;
	array_template<structure_builder_leaf> &leaves;
	array_template<structure_builder_cluster> &clusters;
	array_template<structure_builder_portal> &portals;
	array_template<long> &original_leaf_indices;
	long not_in_world_section_index;

	/* the current triangle */
	long triangle_index;
	real_plane3d triangle_plane;
	long leaf_count;
	array_template<real> cluster_areas;
};

/* ---------- code */

triangle_cluster_axe_s::triangle_cluster_axe_s(structure_builder &builder) :
	bsp_polygon_chopper(builder.collision->bsp3d_nodes.count, builder.collision->bsp3d_nodes.get_elements(), builder.collision->planes.count, builder.collision->planes.get_elements(), 0.0f, false, false),
	connected(builder.connected),
	verbose(TEST_FLAG(builder.parameter_flags, _structure_builder_parameter_verbose_bit)),
	debug(false),
	connected_to_bsp_plane_indices(builder.collision->connected_to_bsp_plane_indices),
	leaves(builder.leaves),
	clusters(builder.clusters),
	portals(builder.portals),
	original_leaf_indices(builder.original_leaf_indices),
	not_in_world_section_index(builder.not_in_world_section_index)
{
}

bool triangle_cluster_axe_s::triangle_should_be_chopped(long triangle_index)
{
	connected_material const &material = connected->materials.element(connected->triangles.element(triangle_index).material_index);

	return TEST_FLAG(material.flags, _connected_material_render_bit) || TEST_FLAG(material.flags, _connected_material_collision_bit);
}

bool triangle_cluster_axe_s::triangle_intersects_portal(long triangle_index, long portal_index, real epsilon)
{
	connected_triangle const &triangle = connected->triangles.element(triangle_index);
	structure_builder_portal const &portal = portals.element(portal_index);
	bool intersects = false;
	long point_count = 0;
	real_point3d points[k_vertices_per_line_count];
	real_point3d const *point0 = &connected->points.element(connected->vertices.element(triangle.vertex_indices[k_vertices_per_triangle_count - 1]).point_index).position;
	real distance0 = plane3d_distance_to_point(&portal.plane, point0);
	bool below0 = distance0 < -epsilon;
	bool above0 = distance0 > epsilon;
	long vertex_index;

	/* the line in which the triangle cuts the plane of the portal */
	for (vertex_index = 0; vertex_index < k_vertices_per_triangle_count; vertex_index++)
	{
		real_point3d const *point1 = &connected->points.element(connected->vertices.element(triangle.vertex_indices[vertex_index]).point_index).position;
		real distance1 = plane3d_distance_to_point(&portal.plane, point1);
		bool below1 = distance1 < -epsilon;
		bool above1 = distance1 > epsilon;

		if ((below0 || below1) && (above0 || above1))
		{
			intersects = true;

			if (point_count < k_vertices_per_line_count)
			{
				points_interpolate(point0, point1, distance0 / (distance0 - distance1), &points[point_count]);
				point_count++;
			}
		}
		else if (!below1 && !above1 && point_count < k_vertices_per_line_count)
		{
			points[point_count] = *point1;
			point_count++;
		}

		point0 = point1;
		distance0 = distance1;
		below0 = below1;
		above0 = above1;
	}

	if (intersects)
	{
		real_point2d line_point0;
		real_point2d line_point1;
		real_vector2d line_vector;
		real t0;
		real t1;
		long point_index;

		match_assert(THIS_FILE, 132, point_count==k_vertices_per_line_count);

		t0 = 0.0f;
		t1 = 1.0f;
		project_point3d(&points[0], (short)portal.plane_projection, portal.plane_projection_sign, &line_point0);
		project_point3d(&points[1], (short)portal.plane_projection, portal.plane_projection_sign, &line_point1);
		vector_from_points2d(&line_point0, &line_point1, &line_vector);

		/* clip the line to the edges of the portal */
		for (point_index = 0; point_index < portal.projected_points.count; point_index++)
		{
			real_point2d const *edge_point0 = portal.projected_points.get_element(point_index);
			real_point2d const *edge_point1 = portal.projected_points.get_element((point_index + 1) % portal.projected_points.count);
			real_plane2d plane;
			real distance;
			real velocity;

			plane2d_from_points(&plane, edge_point0, edge_point1);
			plane.d += epsilon;
			distance = plane2d_distance_to_point(&plane, &line_point0);
			velocity = dot_product2d(&line_vector, &plane.n);

			if (!realcmp(velocity, 0.0f))
			{
				real t = -(distance / velocity);

				if (velocity > 0.0f)
				{
					if (t1 > t)
					{
						t1 = t;
					}
				}
				else if (t0 < t)
				{
					t0 = t;
				}

				if (t0 > t1)
				{
					return false;
				}
			}
			else if (distance > 0.0f)
			{
				return false;
			}
		}

		return true;
	}

	return false;
}

void triangle_cluster_axe_s::leaf_handler(long leaf_index, real_polygon3d const &polygon, long on_node_index)
{
	if (leaf_index != NONE)
	{
		long cluster_index = leaves.element(leaf_index).cluster_index;

		if (debug)
		{
			error(_error_silent, "### chopthrowing! triangle %d leaf %d [pre-sorted index %d] %s cluster %d -> area %f",
				triangle_index, leaf_index, original_leaf_indices.element(leaf_index), on_node_index == NONE ? "" : " (on node)", cluster_index, polygon.area(triangle_plane));
		}

		leaf_count++;
		cluster_areas.element(cluster_index) += polygon.area(triangle_plane);
	}
}

/* returns how often the triangle was split; the new triangles are at the end of the array, and get their turn later */
long triangle_cluster_axe_s::chop(long triangle_index)
{
	long split_count = 0;
	long cluster_index = NONE;

	if (triangle_should_be_chopped(triangle_index))
	{
		if (!cluster_areas.count)
		{
			cluster_areas.resize_fill(clusters.count, 0);
		}
		else
		{
			array_template<real> *areas = &cluster_areas;

			if (areas->count > 0)
			{
				csmemset(areas->elements, 0, areas->element_size * areas->count);
			}
		}

		this->triangle_index = triangle_index;

		while (true)
		{
			real primary_area = 0.0f;
			long primary_cluster_index = NONE;
			real_polygon3d polygon;
			connected_triangle const &triangle = connected->triangles.element(triangle_index);
			long connected_plane_designator = triangle.plane_designator;
			long bsp_plane_index = connected_to_bsp_plane_indices.element(TRIANGLE_PLANE_DESIGNATOR_INDEX(connected_plane_designator));
			long bsp_plane_designator = bsp_plane_index != NONE ? LARGE_BSP3D_DESIGNATOR(bsp_plane_index, TRIANGLE_PLANE_DESIGNATOR_REVERSED(connected_plane_designator)) : NONE;
			long area_index;
			bool split = false;

			polygon.resize(k_vertices_per_triangle_count);
			polygon.element(0) = connected->points.element(connected->vertices.element(triangle.vertex_indices[0]).point_index).position;
			polygon.element(1) = connected->points.element(connected->vertices.element(triangle.vertex_indices[1]).point_index).position;
			polygon.element(2) = connected->points.element(connected->vertices.element(triangle.vertex_indices[2]).point_index).position;

			if (TRIANGLE_PLANE_DESIGNATOR_REVERSED(triangle.plane_designator))
			{
				plane3d_negate(&connected->planes.element(TRIANGLE_PLANE_DESIGNATOR_INDEX(triangle.plane_designator)).plane, &triangle_plane);
			}
			else
			{
				triangle_plane = connected->planes.element(TRIANGLE_PLANE_DESIGNATOR_INDEX(triangle.plane_designator)).plane;
			}

			leaf_count = 0;
			epsilon = 0.0f;
			snap_to_plane = false;
			bsp_polygon_chopper::chop(polygon, bsp_plane_designator);

			if (leaf_count == 0 && cluster_index == NONE)
			{
				epsilon = -_bsp3d_epsilon;
				snap_to_plane = false;
				bsp_polygon_chopper::chop(polygon, bsp_plane_designator);

				if (verbose && leaf_count > 0)
				{
					long report_index = match_report_warning(THIS_FILE, 289)(connected->error_state, "triangle chopped sloppily", "triangle #%d doesn't touch any leaves but generous epsilon touches %d leaves", triangle_index, leaf_count);

					connected->error_add_triangle(report_index, connected->error_state, triangle_index, global_real_argb_purple, false);
				}
			}

			for (area_index = 0; area_index < cluster_areas.count; area_index++)
			{
				real area = cluster_areas.element(area_index);

				if (primary_area < area)
				{
					primary_area = area;
					primary_cluster_index = area_index;
				}
			}

			if (primary_cluster_index != NONE)
			{
				structure_builder_cluster const &cluster = clusters.element(primary_cluster_index);
				real secondary_area = 0.0f;
				long secondary_cluster_index = NONE;
				long index;

				if (verbose && cluster_index != NONE && primary_cluster_index != cluster_index)
				{
					long report_index = match_report_warning(THIS_FILE, 326)(connected->error_state, "triangle split to different cluster", "triangle #%d was in cluster #%d but after %d splits it now has cluster area #%d/%f", triangle_index, cluster_index, split_count, primary_cluster_index, primary_area);

					connected->error_add_triangle(report_index, connected->error_state, triangle_index, global_real_argb_red, false);
				}

				cluster_index = primary_cluster_index;

				/* the largest part that is in a neighbour of this cluster */
				for (index = 0; index < cluster.portal_designators.count; index++)
				{
					long portal_designator = cluster.portal_designators.element(index);
					long portal_index = portal_designator & MASK(31);
					bool portal_side = TEST_FLAG(portal_designator, 31);
					structure_builder_portal const &portal = portals.element(portal_index);
					long adjacent_cluster_index = portal.cluster_indices[!portal_side];
					real area = cluster_areas.element(adjacent_cluster_index);

					if (area > MINIMUM_SPLIT_AREA && secondary_area < area)
					{
						secondary_area = area;
						secondary_cluster_index = adjacent_cluster_index;
					}
				}

				match_assert(THIS_FILE, 367, secondary_cluster_index!=primary_cluster_index);

				if (secondary_cluster_index != NONE)
				{
					for (index = 0; index < cluster.portal_designators.count; index++)
					{
						long portal_designator = cluster.portal_designators.element(index);
						long portal_index = portal_designator & MASK(31);
						bool portal_side = TEST_FLAG(portal_designator, 31);
						structure_builder_portal const &portal = portals.element(portal_index);

						if (portal.cluster_indices[!portal_side] == secondary_cluster_index && triangle_intersects_portal(triangle_index, portal_index, _bsp3d_epsilon))
						{
							real_plane3d split_plane;

							if (portal_side)
							{
								split_plane = portal.plane;
							}
							else
							{
								plane3d_negate(&portal.plane, &split_plane);
							}

							if (debug)
							{
								real min_distance;
								real max_distance;

								polygon.distance(split_plane, min_distance, max_distance);
								error(_error_silent, "### testing! triangle #%d vs portal #%d (current count %d) with cluster areas #%d/%f #%d/%f and plane distances [%f, %f]",
									triangle_index, portal_index, split_count, primary_cluster_index, primary_area, secondary_cluster_index, secondary_area, min_distance, max_distance);
							}

							if (primary_area * 0.01f > secondary_area)
							{
								real min_distance;
								real max_distance;

								polygon.distance(split_plane, min_distance, max_distance);

								if (min_distance > -MINIMUM_SPLIT_DISTANCE)
								{
									if (verbose && min_distance < -_bsp3d_epsilon && max_distance > _bsp3d_epsilon)
									{
										long report_index = match_report_warning(THIS_FILE, 434)(connected->error_state, "triangle ignored split", "triangle #%d ignoring split vs portal #%d (current count %d) with cluster areas %d/%f %d/%f and plane distances [%f, %f]",
											triangle_index, portal_index, split_count, primary_cluster_index, primary_area, secondary_cluster_index, secondary_area, min_distance, max_distance);

										connected->error_add_triangle(report_index, connected->error_state, triangle_index, global_real_argb_blue, false);
									}
								}
							}

							if (connected->split_triangle_by_plane(triangle_index, &split_plane, _bsp3d_epsilon))
							{
								if (debug)
								{
									error(_error_silent, "### chopping! triangle #%d (primary cluster #%d/%f) split to secondary cluster #%d/%f portal #%d",
										this->triangle_index, primary_cluster_index, primary_area, secondary_cluster_index, secondary_area, portal_index);
								}

								split_count++;
								split = true;
								match_assert(THIS_FILE, 472, !triangle_intersects_portal(triangle_index, portal_index, _bsp3d_epsilon));
								break;
							}
						}
					}
				}
			}

			if (!split)
			{
				break;
			}
		}

		if (cluster_index == NONE)
		{
			connected_material const &material = connected->materials.element(connected->triangles.element(triangle_index).material_index);

			if (verbose || TEST_FLAG(material.flags, _connected_material_structure_bit))
			{
				long report_index = match_report_warning(THIS_FILE, 492)(connected->error_state, "triangle outside bsp", "triangle #%d didn't chop into any clusters", triangle_index);

				connected->error_add_triangle(report_index, connected->error_state, triangle_index, global_real_argb_cyan, false);
			}
		}
	}

	{
		connected_triangle &triangle = connected->triangles.element(triangle_index);

		triangle.section_index = cluster_index == NONE ? not_in_world_section_index : cluster_index;
	}

	connected->update_triangle_associated_section_indices(triangle_index);

	return split_count;
}

bool structure_builder::chop_triangles()
{
	long portal_index;

	match_assert(THIS_FILE, 644, !TEST_FLAG(status_flags, _structure_builder_status_chopped_triangles_bit));

	{
		triangle_cluster_axe_s triangle_cluster_axe(*this);
		long chopped_triangle_count = 0;
		long split_count = 0;
		long maximum_split_count = 0;
		long triangle_index;

		progress_new("chopping triangles");

		/* the triangles that are split off are added to the end */
		for (triangle_index = 0; triangle_index < connected->triangles.count; triangle_index++)
		{
			long triangle_split_count = triangle_cluster_axe.chop(triangle_index);

			progress_update(triangle_index, connected->triangles.count);

			if (triangle_split_count > 0)
			{
				chopped_triangle_count++;
				split_count += triangle_split_count;
				maximum_split_count = MAX(maximum_split_count, triangle_split_count);
			}
		}

		progress_done();

		if (TEST_FLAG(parameter_flags, _structure_builder_parameter_verbose_bit))
		{
			printf("chopped %d triangles by %d planes (max splits %d)\n", chopped_triangle_count, split_count, maximum_split_count);
		}
	}

	connected->assert_geometry_is_valid();
	connected->assert_meta_info_is_valid();

	/* the triangles and edges have other indices now */
	for (portal_index = 0; portal_index < portals.count; portal_index++)
	{
		structure_builder_portal &portal = portals.element(portal_index);

		portal.edge_designators.clear();
		portal.connected_triangle_indices.clear();
	}

	SET_FLAG(status_flags, _structure_builder_status_removed_original_portals_bit, true);
	SET_FLAG(status_flags, _structure_builder_status_chopped_triangles_bit, true);

	return true;
}
