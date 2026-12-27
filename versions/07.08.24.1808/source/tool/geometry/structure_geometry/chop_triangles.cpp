/* ---------- headers */

#include "architect/h2alang/h2alang.h"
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
#include <wchar.h>

/* ---------- constants */

#define THIS_FILE ".\\geometry\\structure_geometry\\chop_triangles.cpp"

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
	long get_bsp_plane_designator(long connected_plane_designator);
	bool triangle_intersects_portal(long triangle_index, long portal_index, real epsilon);
	bool triangle_should_be_inside_bsp(long triangle_index);
	virtual void leaf_handler(long leaf_index, real_polygon3d const &polygon, long on_node_index);

	connected_geometry *connected;
	bool verbose;
	bool debug;
	array_template<long> const &connected_to_bsp_plane_indices;
	array_template<structure_builder_leaf> const &leaves;
	array_template<structure_builder_cluster> const &clusters;
	array_template<structure_builder_portal> const &portals;
	array_template<long> const &original_leaf_indices;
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

long triangle_cluster_axe_s::get_bsp_plane_designator(long connected_plane_designator)
{
	long bsp_plane_index = connected_to_bsp_plane_indices.element(TRIANGLE_PLANE_DESIGNATOR_INDEX(connected_plane_designator));

	return bsp_plane_index != NONE ? LARGE_BSP3D_DESIGNATOR(bsp_plane_index, TRIANGLE_PLANE_DESIGNATOR_REVERSED(connected_plane_designator)) : NONE;
}

bool triangle_cluster_axe_s::triangle_intersects_portal(long triangle_index, long portal_index, real epsilon)
{
	connected_triangle const &triangle = connected->triangles.element(triangle_index);
	structure_builder_portal const &portal = portals.element(portal_index);
	real_point3d points[k_vertices_per_line_count];
	bool intersects = false;
	long point_count = 0;
	real_point3d const *point0 = &connected->points.get_element(connected->vertices.get_element(triangle.vertex_indices[k_vertices_per_triangle_count - 1])->point_index)->position;
	real distance0 = plane3d_distance_to_point(&portal.plane, point0);
	bool below0 = distance0 < -epsilon;
	bool above0 = distance0 > epsilon;
	long vertex_index;

	/* the line in which the triangle cuts the plane of the portal */
	for (vertex_index = 0; vertex_index < k_vertices_per_triangle_count; vertex_index++)
	{
		real_point3d const *point1 = &connected->points.get_element(connected->vertices.get_element(triangle.vertex_indices[vertex_index])->point_index)->position;
		real distance1 = plane3d_distance_to_point(&portal.plane, point1);
		bool below1 = distance1 < -epsilon;
		bool above1 = distance1 > epsilon;

		if ((below0 || below1) && (above0 || above1))
		{
			intersects = true;

			if (point_count < k_vertices_per_line_count)
			{
				points_interpolate(point0, point1, (real)(distance0 / (distance0 - distance1)), &points[point_count++]);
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
		match_assert(THIS_FILE, 132, point_count==k_vertices_per_line_count);
	}
	else
	{
		return false;
	}

	return true;
}

bool triangle_cluster_axe_s::triangle_should_be_inside_bsp(long triangle_index)
{
	connected_material const &material = connected->materials.element(connected->triangles.element(triangle_index).material_index);

	return verbose || TEST_FLAG(material.flags, _connected_material_structure_bit);
}

void triangle_cluster_axe_s::leaf_handler(long leaf_index, real_polygon3d const &polygon, long on_node_index)
{
	if (leaf_index != NONE)
	{
		long cluster_index = leaves.element(leaf_index).cluster_index;

		if (debug)
		{
			error(_error_silent, c_string_resource(3755).c_str(),
				triangle_index, leaf_index, original_leaf_indices.element(leaf_index), on_node_index == NONE ? L"" : c_string_resource(0x1394).c_str(), cluster_index, polygon.area(triangle_plane));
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
		if (cluster_areas.count == 0)
		{
			cluster_areas.resize_fill(clusters.count, 0);
		}
		else
		{
			cluster_areas.fill(0);
		}

		this->triangle_index = triangle_index;

		while (true)
		{
			bool split = false;
			real primary_area = 0.0f;
			long primary_cluster_index = NONE;
			real_polygon3d polygon;
			connected_triangle const &triangle = connected->triangles.element(triangle_index);
			long bsp_plane_designator = get_bsp_plane_designator(triangle.plane_designator);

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
			set_epsilon(0.0f, false);
			bsp_polygon_chopper::chop(polygon, bsp_plane_designator);

			if (leaf_count == 0 && cluster_index == NONE)
			{
				set_epsilon(-_bsp3d_epsilon, false);
				bsp_polygon_chopper::chop(polygon, bsp_plane_designator);

				if (verbose && leaf_count > 0)
				{
					long report_index = match_report_warning(THIS_FILE, 225)(connected->error_state, "triangle chopped sloppily", "triangle #%d doesn't touch any leaves but generous epsilon touches %d leaves", triangle_index, leaf_count);

					connected->error_add_triangle(report_index, connected->error_state, triangle_index, global_real_argb_purple, false);
				}
			}

			for (long area_index = 0; area_index < cluster_areas.count; area_index++)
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

				if (verbose && cluster_index != NONE && primary_cluster_index != cluster_index)
				{
					long report_index = match_report_warning(THIS_FILE, 262)(connected->error_state, "triangle split to different cluster", "triangle #%d was in cluster #%d but after %d splits it now has cluster area #%d/%f", triangle_index, cluster_index, split_count, primary_cluster_index, primary_area);

					connected->error_add_triangle(report_index, connected->error_state, triangle_index, global_real_argb_red, false);
				}

				cluster_index = primary_cluster_index;

				/* the largest part that is in a neighbour of this cluster */
				for (long index = 0; index < cluster.portal_designators.count; index++)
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

				match_assert(THIS_FILE, 303, secondary_cluster_index!=primary_cluster_index);

				if (secondary_cluster_index != NONE)
				{
					for (long index = 0; index < cluster.portal_designators.count; index++)
					{
						long portal_designator = cluster.portal_designators.element(index);
						long portal_index = portal_designator & MASK(31);
						bool portal_side = TEST_FLAG(portal_designator, 31);
						structure_builder_portal const &portal = portals.element(portal_index);

						if (portal.cluster_indices[!portal_side] == secondary_cluster_index && triangle_intersects_portal(triangle_index, portal_index, _bsp3d_epsilon))
						{
							real_plane3d split_plane;
							bool should_split = true;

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
								error(_error_silent, c_string_resource(3753).c_str(),
									triangle_index, portal_index, split_count, primary_cluster_index, primary_area, secondary_cluster_index, secondary_area, min_distance, max_distance);
							}

							if (secondary_area < primary_area * 0.01f)
							{
								real min_distance;
								real max_distance;

								polygon.distance(split_plane, min_distance, max_distance);

								if (min_distance > -MINIMUM_SPLIT_DISTANCE)
								{
									if (verbose && min_distance < -_bsp3d_epsilon && max_distance > _bsp3d_epsilon)
									{
										long report_index = match_report_warning(THIS_FILE, 370)(connected->error_state, "triangle ignored split", "triangle #%d ignoring split vs portal #%d (current count %d) with cluster areas %d/%f %d/%f and plane distances [%f, %f]",
											triangle_index, portal_index, split_count, primary_cluster_index, primary_area, secondary_cluster_index, secondary_area, min_distance, max_distance);

										connected->error_add_triangle(report_index, connected->error_state, triangle_index, global_real_argb_blue, false);
									}
								}
							}

							if (should_split && connected->split_triangle_by_plane(triangle_index, &split_plane, _bsp3d_epsilon))
							{
								if (debug)
								{
									error(_error_silent, c_string_resource(3754).c_str(),
										this->triangle_index, primary_cluster_index, primary_area, secondary_cluster_index, secondary_area, portal_index);
								}

								split_count++;
								split = true;
								match_assert(THIS_FILE, 408, !triangle_intersects_portal(triangle_index, portal_index, _bsp3d_epsilon));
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
			if (triangle_should_be_inside_bsp(triangle_index))
			{
				long report_index = match_report_warning(THIS_FILE, 428)(connected->error_state, "triangle outside bsp", "triangle #%d didn't chop into any clusters", triangle_index);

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
	bool success = true;

	match_assert(THIS_FILE, 580, !TEST_BIT(status_flags, _structure_builder_status_chopped_triangles_bit));

	{
		triangle_cluster_axe_s triangle_cluster_axe(*this);
		long triangle_index;
		long chopped_triangle_count = 0;
		long split_count = 0;
		long maximum_split_count = 0;

		progress_new(c_string_resource(0x1350).c_str());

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
			wprintf(c_string_resource(3756).c_str(), chopped_triangle_count, split_count, maximum_split_count);
		}
	}

	connected->assert_meta_info_is_valid();
	connected->assert_geometry_is_valid();

	SET_FLAG(status_flags, _structure_builder_status_chopped_triangles_bit, true);

	return success;
}
