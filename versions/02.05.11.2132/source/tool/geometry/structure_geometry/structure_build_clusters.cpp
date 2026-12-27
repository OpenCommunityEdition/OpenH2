/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/progress.h"
#include "errors/error_report.h"
#include "math/color_math.h"
#include "math/convex_hulls.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "physics/bsp3d.h"
#include "structures/leaf_map.h"
#include "tag_files/tag_groups.h"
#include "tool/geometry/collision_geometry/collision_geometry.h"
#include "tool/geometry/structure_geometry/structure_builder.h"

#include <math.h>

/* ---------- constants */

#define THIS_FILE "geometry\\structure_geometry\\structure_build_clusters.cpp"

enum
{
	MAXIMUM_VERTICES_PER_LEAF_CONNECTION = 64,
	MAXIMUM_NEARBY_CLUSTER_ITERATIONS = 1000,
	MAXIMUM_LEAVES_PER_DEGENERATE_CLUSTER = 32
};

/* a cluster may touch both sides of a portal, if it is this little on one of them */
#define MAXIMUM_IGNORED_LEAK_AREA 0.0625f

/* how much of a connection has to be covered by portals to be closed, or to be suspicious */
static real const k_connection_closed_ratio = 0.75f;
static real const k_connection_partially_closed_ratio = 0.25f;

static real const k_leaf_map_epsilon = _bsp3d_epsilon;

/* ---------- code */

bool structure_builder::build_leaf_map()
{
	leaf_map_input_data leaf_map_input;
	bool success = true;

	match_assert(THIS_FILE, 60, !TEST_FLAG(status_flags, _structure_builder_status_built_leaf_map_bit));
	match_assert(THIS_FILE, 62, TEST_FLAG(status_flags, _structure_builder_status_cut_leaves_by_portals_bit) || TEST_FLAG(status_flags, _structure_builder_status_cut_leaves_by_portal_planes_bit));

	collision->build_leaf_map_parameters(&leaf_map_input);
	SET_FLAG(leaf_map_input.flags, _leaf_map_input_remove_sliver_connections_bit, true);

	if (!leaf_map_new(&leaf_map, &leaf_map_input, k_leaf_map_epsilon))
	{
		error(_error_silent, "### ERROR couldn't build leaf map during portalization");
		success = false;
	}

	SET_FLAG(status_flags, _structure_builder_status_built_leaf_map_bit, true);

	return success;
}

bool structure_builder::close_leaf_connections()
{
	long portal_index;

	match_assert(THIS_FILE, 94, !TEST_FLAG(status_flags, _structure_builder_status_closed_leaf_connections_bit));
	match_assert(THIS_FILE, 95, TEST_FLAG(status_flags, _structure_builder_status_built_leaf_map_bit));

	leaf_portal_connections.resize(leaf_map.connections.count);
	progress_new("closing leaf connections");

	for (portal_index = 0; portal_index < portals.count; portal_index++)
	{
		structure_builder_portal const &portal = portals.element(portal_index);

		progress_update(portal_index, portals.count);

		if (!portal.discarded && close_leaf_connections_on_portal(portal_index) == 0)
		{
			long report_index = match_report_warning(THIS_FILE, 111)(error_state, "portal ineffective", "portal #%d did not divide any space", portal_index);

			error_state->add_polygon(report_index, portal.connected_points.elements, portal.connected_points.count, global_real_argb_green);
			discard_portal(portal_index);
		}
	}

	progress_done();
	SET_FLAG(status_flags, _structure_builder_status_closed_leaf_connections_bit, true);
	assert_leaf_portal_connections_valid();

	return true;
}

long structure_builder::close_leaf_connections_on_portal(long portal_index)
{
	structure_builder_portal const &portal = portals.element(portal_index);
	long bsp_plane_index = LARGE_BSP3D_DESIGNATOR_INDEX(portal.bsp_plane_designator);
	bool portal_reversed = LARGE_BSP3D_DESIGNATOR_FLAG(portal.bsp_plane_designator);
	array_template<real_point2d> portal_points;
	long closed_connection_count = 0;
	long connection_index;

	portal_points.resize(portal.connected_points.count);
	portal_plane_project_points(portal_index, portal.connected_points.count, portal.connected_points.get_elements(), portal_points.get_elements());
	ensure_winding2d(portal_points.count, portal_points.get_elements());

	for (connection_index = 0; connection_index < leaf_map.connections.count; connection_index++)
	{
		leaf_connection const *connection = TAG_BLOCK_GET_ELEMENT(&leaf_map.connections, connection_index, leaf_connection);

		if (connection->plane_index == bsp_plane_index)
		{
			real_point2d connection_points[MAXIMUM_VERTICES_PER_LEAF_CONNECTION];
			real_point2d intersection_points[MAXIMUM_VERTICES_PER_LEAF_CONNECTION];
			short intersection_point_count;

			portal_plane_project_points(portal_index, connection->vertices.count, (real_point3d const *)connection->vertices.address, connection_points);
			intersection_point_count = convex_hull2d_intersect((short)portal_points.count, portal_points.get_elements(), (short)connection->vertices.count, connection_points,
				MAXIMUM_VERTICES_PER_LEAF_CONNECTION, intersection_points, _bsp3d_epsilon);

			if (intersection_point_count > 0)
			{
				real area = polygon2d_area(intersection_point_count, intersection_points);
				real perimeter = polygon2d_perimeter(intersection_point_count, intersection_points);

				leaf_map_close_connection(&leaf_map, connection_index);
				closed_connection_count++;
				leaf_portal_connections.element(connection_index).portal_designators.new_element() = LARGE_BSP3D_DESIGNATOR(portal_index, portal_reversed);
			}
			else
			{
				match_vassert(THIS_FILE, 176, intersection_point_count!=NONE, "portal vs leaf hull intersection failed when closing leaf connections");
			}
		}
	}

	return closed_connection_count;
}

void structure_builder::portal_plane_project_points(long portal_index, long point_count, real_point3d const *points, real_point2d *projected_points) const
{
	structure_builder_portal const &portal = portals.element(portal_index);
	long point_index;

	for (point_index = 0; point_index < point_count; point_index++)
	{
		project_point3d(&points[point_index], (short)portal.plane_projection, portal.plane_projection_sign, &projected_points[point_index]);
	}
}

void structure_builder::ensure_winding2d(long point_count, real_point2d *points) const
{
	long point_index;

	for (point_index = 0; point_index < point_count; point_index++)
	{
		long next_point_index = point_index + 1;
		real_point2d const *point0 = &points[point_index];
		real_point2d const *point1 = &points[next_point_index % point_count];
		real_point2d const *point2 = &points[(next_point_index + 1) % point_count];
		real_vector2d edge0;
		real_vector2d edge1;
		real cross_product;

		vector_from_points2d(point0, point1, &edge0);
		vector_from_points2d(point1, point2, &edge1);
		cross_product = cross_product2d(&edge0, &edge1);

		/* the first corner that is not straight tells the direction */
		if (fabs(cross_product) > _valid_real_epsilon)
		{
			if (cross_product < 0.0f)
			{
				long swap_index;

				for (swap_index = 0; swap_index < point_count / 2; swap_index++)
				{
					real_point2d point = points[swap_index];

					points[swap_index] = points[point_count - swap_index - 1];
					points[point_count - swap_index - 1] = point;
				}
			}

			break;
		}
	}
}

bool structure_builder::classify_leaf_connections()
{
	array_template<real> connection_closure_areas;
	long portal_plane_index;
	long connection_index;

	match_assert(THIS_FILE, 314, !TEST_FLAG(status_flags, _structure_builder_status_classified_leaf_connections_bit));
	match_assert(THIS_FILE, 315, TEST_FLAG(status_flags, _structure_builder_status_built_leaf_map_bit));

	connection_closure_areas.resize(leaf_map.connections.count);
	progress_new("classifying leaf connections");

	for (portal_plane_index = 0; portal_plane_index < portal_planes.count; portal_plane_index++)
	{
		structure_builder_portal_plane &portal_plane = portal_planes.element(portal_plane_index);
		long fragment_index;

		portal_plane.adjacent_leaf_bitvectors[0].resize(BIT_VECTOR_SIZE_IN_LONGS(leaf_map.leaves.count));
		portal_plane.adjacent_leaf_bitvectors[1].resize(BIT_VECTOR_SIZE_IN_LONGS(leaf_map.leaves.count));
		portal_plane.tested_connection_bitvectors[0].resize(BIT_VECTOR_SIZE_IN_LONGS(leaf_map.connections.count));
		portal_plane.tested_connection_bitvectors[1].resize(BIT_VECTOR_SIZE_IN_LONGS(leaf_map.connections.count));
		portal_plane.adjacent_connection_bitvectors[0].resize(BIT_VECTOR_SIZE_IN_LONGS(leaf_map.connections.count));
		portal_plane.adjacent_connection_bitvectors[1].resize(BIT_VECTOR_SIZE_IN_LONGS(leaf_map.connections.count));
		progress_update(portal_plane_index, portal_planes.count);

		for (fragment_index = 0; fragment_index < portal_plane.fragments.count; fragment_index++)
		{
			structure_builder_portal_fragment const &fragment = portal_plane.fragments.element(fragment_index);

			mark_leaf_adjacent_to_portal(portal_plane_index, false, fragment.leaf_indices[0]);
			mark_leaf_adjacent_to_portal(portal_plane_index, true, fragment.leaf_indices[1]);
			connection_index = find_leaf_connection(fragment.leaf_indices[0], fragment.leaf_indices[1]);

			if (connection_index != NONE)
			{
				connection_closure_areas.element(connection_index) += fragment.area;
			}
			else if (TEST_FLAG(parameter_flags, _structure_builder_parameter_verbose_bit))
			{
				long report_index = match_report_warning(THIS_FILE, 353)(error_state, "fragment without connection", "portal plane #%d fragment #%d area %f (leaves %d/%d) has no associated leaf connection",
					portal_plane_index, fragment_index, fragment.area, fragment.leaf_indices[0], fragment.leaf_indices[1]);

				error_state->add_polygon(report_index, portal_plane.fragment_points.get_element(fragment.first_point_index), fragment.point_count, global_real_argb_yellow);
			}
		}
	}

	progress_done();
	progress_new("closing leaf connections");

	for (connection_index = 0; connection_index < leaf_map.connections.count; connection_index++)
	{
		leaf_connection const *connection = TAG_BLOCK_GET_ELEMENT(&leaf_map.connections, connection_index, leaf_connection);

		progress_update(connection_index, leaf_map.connections.count);

		if (k_connection_closed_ratio * connection->area <= connection_closure_areas.element(connection_index))
		{
			leaf_map_close_connection(&leaf_map, connection_index);
		}
		else if (k_connection_partially_closed_ratio * connection->area <= connection_closure_areas.element(connection_index))
		{
			if (TEST_FLAG(parameter_flags, _structure_builder_parameter_verbose_bit))
			{
				long report_index = match_report_warning(THIS_FILE, 379)(error_state, "connection partially closed", "connection %d (leaves %d/%d) area %f closure area %f (ratio %f) but NOT CLOSED",
					connection_index, connection->leaf_indices[0], connection->leaf_indices[1], connection->area, connection_closure_areas.element(connection_index), connection_closure_areas.element(connection_index) / connection->area);

				error_state->add_polygon(report_index, (real_point3d const *)connection->vertices.address, connection->vertices.count, global_real_argb_orange);
			}
		}
	}

	progress_done();
	SET_FLAG(status_flags, _structure_builder_status_classified_leaf_connections_bit, true);

	return true;
}

void structure_builder::mark_leaf_adjacent_to_portal(long portal_plane_index, bool leaf_above_plane, long leaf_index)
{
	structure_builder_portal_plane *portal_plane = portal_planes.get_element(portal_plane_index);

	match_assert(THIS_FILE, 405, !portal_plane->adjacent_leaf_bitvectors[!leaf_above_plane].bit_vector_test_flag(leaf_index));
	portal_plane->adjacent_leaf_bitvectors[leaf_above_plane].bit_vector_set_flag(leaf_index, true);
}

long structure_builder::find_leaf_connection(long leaf0_index, long leaf1_index) const
{
	map_leaf const *leaf = TAG_BLOCK_GET_ELEMENT(&leaf_map.leaves, LARGE_BSP3D_DESIGNATOR_INDEX(leaf0_index), map_leaf);
	long connection_index = NONE;
	long index;

	for (index = 0; index < leaf->connection_designators.count; index++)
	{
		long leaf_connection_index = *TAG_BLOCK_GET_ELEMENT(&leaf->connection_designators, index, long) & k_leaf_connection_designator_index_mask;
		leaf_connection const *connection = TAG_BLOCK_GET_ELEMENT(&leaf_map.connections, leaf_connection_index, leaf_connection);
		bool found = false;

		if (connection->leaf_indices[0] == leaf0_index)
		{
			found = connection->leaf_indices[1] == leaf1_index;
		}
		else if (connection->leaf_indices[1] == leaf0_index)
		{
			found = connection->leaf_indices[0] == leaf1_index;
		}
		else
		{
			match_vassert(THIS_FILE, 439, false, "structure_builder::find_leaf_connection: leaf map is corrupt");
		}

		if (found)
		{
			match_assert(THIS_FILE, 445, connection_index==NONE);
			connection_index = leaf_connection_index;
		}
	}

	return connection_index;
}

bool structure_builder::build_leaves()
{
	long leaf_index;

	match_assert(THIS_FILE, 462, !TEST_FLAG(status_flags, _structure_builder_status_built_leaves_bit));
	match_assert(THIS_FILE, 463, TEST_FLAG(status_flags, _structure_builder_status_built_leaf_map_bit));
	match_assert(THIS_FILE, 465, TEST_FLAG(status_flags, _structure_builder_status_cut_leaves_by_portals_bit) || TEST_FLAG(status_flags, _structure_builder_status_cut_leaves_by_portal_planes_bit));

	progress_new("building leaves");
	leaves.resize(leaf_map.leaves.count);

	for (leaf_index = 0; leaf_index < leaves.count; leaf_index++)
	{
		structure_builder_leaf &leaf = leaves.element(leaf_index);

		progress_update(leaf_index, leaves.count);
		leaf.cluster_index = NONE;
		leaf.sky_index = NONE;
		leaf.bounds = *global_null_rectangle3d;
	}

	progress_done();
	SET_FLAG(status_flags, _structure_builder_status_built_leaves_bit, true);

	return true;
}

bool structure_builder::color_portal_fragments()
{
	long portal_plane_index;

	match_assert(THIS_FILE, 499, !TEST_FLAG(status_flags, _structure_builder_status_colored_fragments_bit));
	match_assert(THIS_FILE, 500, TEST_FLAG(status_flags, _structure_builder_status_built_portal_fragments_bit));
	match_assert(THIS_FILE, 501, TEST_FLAG(status_flags, _structure_builder_status_built_leaf_map_bit));
	match_assert(THIS_FILE, 502, TEST_FLAG(status_flags, _structure_builder_status_classified_leaf_connections_bit));

	progress_new("coloring portal fragments");

	for (portal_plane_index = 0; portal_plane_index < portal_planes.count; portal_plane_index++)
	{
		structure_builder_portal_plane &portal_plane = portal_planes.element(portal_plane_index);
		long fragment_index;

		portal_plane.leaf_color_indices.resize_fill(leaf_map.leaves.count, NONE);
		progress_update(portal_plane_index, portal_planes.count);

		for (fragment_index = 0; fragment_index < portal_plane.fragments.count; fragment_index++)
		{
			structure_builder_portal_fragment &fragment = portal_plane.fragments.element(fragment_index);

			if (!fragment.sliver)
			{
				fragment.color_indices[0] = color_portal_adjacent_leaf(portal_plane_index, false, fragment.leaf_indices[0], NONE, NONE);
				fragment.color_indices[1] = color_portal_adjacent_leaf(portal_plane_index, true, fragment.leaf_indices[1], NONE, NONE);
			}
		}
	}

	progress_done();
	SET_FLAG(status_flags, _structure_builder_status_colored_fragments_bit, true);

	return true;
}

/* gives the leaf, and all leaves that are connected with it on this side of the portal plane, a color; returns the color */
long structure_builder::color_portal_adjacent_leaf(long portal_plane_index, bool leaf_above_plane, long leaf_index, long connection_index, long color_index)
{
	structure_builder_portal_plane *portal_plane = portal_planes.get_element(portal_plane_index);
	long leaf_color_index = portal_plane->leaf_color_indices.element(leaf_index);

	if (leaf_color_index != NONE)
	{
		if (color_index != NONE && color_index != leaf_color_index && TEST_FLAG(parameter_flags, _structure_builder_parameter_verbose_bit))
		{
			long report_index = match_report_warning(THIS_FILE, 557)(error_state, "portal color mismatch", "portal plane #%d color #%d found leaf %d already had color #%d",
				portal_plane_index, color_index, leaf_index, leaf_color_index);
			leaf_connection const *connection = TAG_BLOCK_GET_ELEMENT(&leaf_map.connections, connection_index, leaf_connection);

			error_state->add_polygon(report_index, TAG_BLOCK_GET_ELEMENT(&connection->vertices, 0, real_point3d), connection->vertices.count, global_real_argb_red);
		}

		return leaf_color_index;
	}
	else
	{
		bool leaf_adjacent = portal_plane->adjacent_leaf_bitvectors[leaf_above_plane].bit_vector_test_flag(leaf_index);
		structure_builder_leaf const *leaf = leaves.get_element(leaf_index);
		map_leaf const *map_leaf_pointer = TAG_BLOCK_GET_ELEMENT(&leaf_map.leaves, LARGE_BSP3D_DESIGNATOR_INDEX(leaf_index), map_leaf);
		long cluster_index;
		long index;

		if (color_index == NONE)
		{
			color_index = portal_plane->colors.new_element_index();
			portal_plane->colors.element(color_index).cluster_index = leaf->cluster_index;
		}

		match_assert(THIS_FILE, 587, !portal_plane->adjacent_leaf_bitvectors[!leaf_above_plane].bit_vector_test_flag(leaf_index));

		cluster_index = portal_plane->colors.element(color_index).cluster_index;
		match_assert(THIS_FILE, 591, leaf->cluster_index==cluster_index);
		portal_plane->leaf_color_indices.element(leaf_index) = color_index;

		for (index = 0; index < map_leaf_pointer->connection_designators.count; index++)
		{
			long connection_designator = *TAG_BLOCK_GET_ELEMENT(&map_leaf_pointer->connection_designators, index, long);
			long adjacent_connection_index = connection_designator & k_leaf_connection_designator_index_mask;

			if (adjacent_connection_index != connection_index && !TEST_FLAG(connection_designator, 31) &&
				connection_adjacent_to_portal(portal_plane_index, leaf_above_plane, leaf_adjacent, adjacent_connection_index))
			{
				leaf_connection const *connection = TAG_BLOCK_GET_ELEMENT(&leaf_map.connections, adjacent_connection_index, leaf_connection);
				long adjacent_leaf_index = connection->leaf_indices[0] == leaf_index ? connection->leaf_indices[1] : connection->leaf_indices[0];
				structure_builder_leaf const *adjacent_leaf = leaves.get_element(adjacent_leaf_index);

				if (portal_plane->adjacent_leaf_bitvectors[!leaf_above_plane].bit_vector_test_flag(adjacent_leaf_index) || adjacent_leaf->cluster_index != cluster_index)
				{
					if (TEST_FLAG(parameter_flags, _structure_builder_parameter_verbose_bit))
					{
						long report_index = match_report_warning(THIS_FILE, 625)(error_state, "portal color leak", "portal plane #%d color #%d leaked to other side of portal (leaf indices %d/%d, clusters %d/%d)",
							portal_plane_index, color_index, leaf_index, adjacent_leaf_index, cluster_index, adjacent_leaf->cluster_index);

						error_state->add_polygon(report_index, TAG_BLOCK_GET_ELEMENT(&connection->vertices, 0, real_point3d), connection->vertices.count, global_real_argb_yellow);
					}
				}
				else
				{
					color_portal_adjacent_leaf(portal_plane_index, leaf_above_plane, adjacent_leaf_index, adjacent_connection_index, color_index);
				}
			}
		}

		return color_index;
	}
}

bool structure_builder::connection_adjacent_to_portal(long portal_plane_index, bool leaf_above_plane, bool leaf_adjacent, long connection_index)
{
	structure_builder_portal_plane *portal_plane = portal_planes.get_element(portal_plane_index);

	if (!portal_plane->tested_connection_bitvectors[leaf_above_plane].bit_vector_test_flag(connection_index))
	{
		leaf_connection const *connection = TAG_BLOCK_GET_ELEMENT(&leaf_map.connections, connection_index, leaf_connection);
		bool adjacent = false;

		if (connection->plane_index != LARGE_BSP3D_DESIGNATOR_INDEX(portal_plane->bsp_plane_designator))
		{
			long above_count = 0;
			long below_count = 0;
			long on_plane_count = 0;
			long vertex_index;
			bool correct_side_of_plane;

			for (vertex_index = 0; vertex_index < connection->vertices.count; vertex_index++)
			{
				real distance = plane3d_distance_to_point(&portal_plane->plane, TAG_BLOCK_GET_ELEMENT(&connection->vertices, vertex_index, real_point3d));

				if (distance < -_bsp3d_epsilon)
				{
					below_count++;
				}
				else if (distance > _bsp3d_epsilon)
				{
					above_count++;
				}
				else
				{
					on_plane_count++;
				}
			}

			correct_side_of_plane = (leaf_above_plane ? below_count : above_count) == 0;

			if (leaf_adjacent)
			{
				match_assert(THIS_FILE, 702, correct_side_of_plane);
			}

			if (on_plane_count == connection->vertices.count && TEST_FLAG(parameter_flags, _structure_builder_parameter_verbose_bit))
			{
				long report_index = match_report_warning(THIS_FILE, 713)(error_state, "connection on portal plane", "portal plane #%d found connection #%d on its plane but plane index #%d!=#%d",
					portal_plane_index, connection_index, connection->plane_index, LARGE_BSP3D_DESIGNATOR_INDEX(portal_plane->bsp_plane_designator));

				error_state->add_polygon(report_index, (real_point3d const *)connection->vertices.address, connection->vertices.count, global_real_argb_blue);
			}

			if (correct_side_of_plane && on_plane_count > 0)
			{
				adjacent = true;
			}
		}

		portal_plane->tested_connection_bitvectors[leaf_above_plane].bit_vector_set_flag(connection_index, true);
		portal_plane->adjacent_connection_bitvectors[leaf_above_plane].bit_vector_set_flag(connection_index, adjacent);
	}

	return portal_plane->adjacent_connection_bitvectors[leaf_above_plane].bit_vector_test_flag(connection_index);
}

bool structure_builder::build_clusters()
{
	long leaf_index;
	long portal_index;

	match_assert(THIS_FILE, 817, !TEST_FLAG(status_flags, _structure_builder_status_built_clusters_bit));
	match_assert(THIS_FILE, 818, TEST_FLAG(status_flags, _structure_builder_status_built_leaves_bit));
	match_assert(THIS_FILE, 819, TEST_FLAG(status_flags, _structure_builder_status_built_leaf_map_bit));
	match_assert(THIS_FILE, 821, TEST_FLAG(status_flags, _structure_builder_status_closed_leaf_connections_bit) || TEST_FLAG(status_flags, _structure_builder_status_classified_leaf_connections_bit));

	progress_new("floodfilling clusters");

	for (leaf_index = 0; leaf_index < leaves.count; leaf_index++)
	{
		structure_builder_leaf const &leaf = leaves.element(leaf_index);

		progress_update(leaf_index, leaves.count);

		if (leaf.cluster_index == NONE)
		{
			long cluster_index = clusters.new_element_index();
			structure_builder_cluster &cluster = clusters.element(cluster_index);

			cluster.bounds = *global_null_rectangle3d;
			cluster.sky_index = NONE;
			grow_cluster(cluster_index, leaf_index);
		}
	}

	progress_done();
	progress_new("connecting portals to clusters");

	for (leaf_index = 0; leaf_index < leaf_map.leaves.count; leaf_index++)
	{
		map_leaf const *leaf = TAG_BLOCK_GET_ELEMENT(&leaf_map.leaves, LARGE_BSP3D_DESIGNATOR_INDEX(leaf_index), map_leaf);
		long cluster_index = leaves.element(leaf_index).cluster_index;
		long index;

		progress_update(leaf_index, leaves.count);
		clusters.element(cluster_index).leaf_count++;

		for (index = 0; index < leaf->connection_designators.count; index++)
		{
			long connection_designator = *TAG_BLOCK_GET_ELEMENT(&leaf->connection_designators, index, long);

			if (TEST_FLAG(connection_designator, 31))
			{
				long connection_index = connection_designator & k_leaf_connection_designator_index_mask;
				leaf_connection const *connection = TAG_BLOCK_GET_ELEMENT(&leaf_map.connections, connection_index, leaf_connection);
				structure_builder_leaf_portal_connection const &portal_connection = leaf_portal_connections.element(connection_index);
				long portal_designator_index;

				for (portal_designator_index = 0; portal_designator_index < portal_connection.portal_designators.count; portal_designator_index++)
				{
					long portal_designator = portal_connection.portal_designators.element(portal_designator_index);
					bool portal_reversed = LARGE_BSP3D_DESIGNATOR_FLAG(portal_designator);

					link_portal_to_cluster(LARGE_BSP3D_DESIGNATOR(portal_designator, (connection->leaf_indices[0] == leaf_index) == portal_reversed), cluster_index, connection->area);
				}
			}
		}
	}

	progress_done();
	progress_new("determining portal links");

	for (portal_index = 0; portal_index < portals.count; portal_index++)
	{
		structure_builder_portal const &portal = portals.element(portal_index);

		progress_update(portal_index, portals.count);

		if (!portal.discarded)
		{
			determine_portal_links(portal_index);
		}
	}

	progress_done();
	SET_FLAG(status_flags, _structure_builder_status_built_clusters_bit, true);
	assert_portals_valid();
	assert_clusters_valid();

	return true;
}

void structure_builder::grow_cluster(long cluster_index, long leaf_index)
{
	structure_builder_leaf &leaf = leaves.element(leaf_index);

	if (leaf.cluster_index == NONE)
	{
		map_leaf const *map_leaf_pointer;
		short index;

		leaf.cluster_index = cluster_index;
		map_leaf_pointer = TAG_BLOCK_GET_ELEMENT(&leaf_map.leaves, LARGE_BSP3D_DESIGNATOR_INDEX(leaf_index), map_leaf);

		for (index = 0; index < map_leaf_pointer->connection_designators.count; index++)
		{
			long connection_designator = *TAG_BLOCK_GET_ELEMENT(&map_leaf_pointer->connection_designators, index, long);

			if (!TEST_FLAG(connection_designator, 31))
			{
				leaf_connection const *connection = TAG_BLOCK_GET_ELEMENT(&leaf_map.connections, connection_designator & k_leaf_connection_designator_index_mask, leaf_connection);

				grow_cluster(cluster_index, connection->leaf_indices[0] == leaf_index ? connection->leaf_indices[1] : connection->leaf_indices[0]);
			}
		}
	}
}

void structure_builder::link_portal_to_cluster(long portal_designator, long cluster_index, real area)
{
	bool existing_link = false;
	structure_builder_cluster &cluster = clusters.element(cluster_index);
	long index;

	for (index = 0; index < cluster.portal_designators.count; index++)
	{
		long existing_designator = cluster.portal_designators.element(index);

		if (existing_designator == portal_designator)
		{
			existing_link = true;
			break;
		}
	}

	if (!existing_link)
	{
		cluster.portal_designators.new_element() = portal_designator;
	}

	{
		structure_builder_portal &portal = portals.element(LARGE_BSP3D_DESIGNATOR_INDEX(portal_designator));

		for (index = 0; index < portal.cluster_links.count; index++)
		{
			structure_builder_cluster_link &link = portal.cluster_links.element(index);

			if (link.cluster_index == cluster_index && link.portal_side == LARGE_BSP3D_DESIGNATOR_FLAG(portal_designator))
			{
				match_assert(THIS_FILE, 1298, existing_link);
				link.area += area;
				break;
			}
		}

		if (index >= portal.cluster_links.count)
		{
			structure_builder_cluster_link &link = portal.cluster_links.new_element();

			match_assert(THIS_FILE, 1309, !existing_link);
			link.cluster_index = cluster_index;
			link.portal_side = LARGE_BSP3D_DESIGNATOR_FLAG(portal_designator);
			link.area = area;
		}
	}
}

bool structure_builder::determine_portal_links(long portal_index)
{
	structure_builder_portal &portal = portals.element(portal_index);
	structure_builder_cluster_link *best_links[2][2] = { { NULL, NULL }, { NULL, NULL } };
	long leak_cluster_index = NONE;
	bool leak_ignorable = false;
	real leak_areas[2];
	bool success = true;
	long report_index;
	long link_index;
	long portal_side;

	for (link_index = 0; link_index < portal.cluster_links.count; link_index++)
	{
		structure_builder_cluster_link *link = portal.cluster_links.get_element(link_index);

		if (!best_links[link->portal_side][0] || link->area > best_links[link->portal_side][0]->area)
		{
			structure_builder_cluster_link *other_link = best_links[!link->portal_side][0];
			bool discard_link = false;

			if (other_link && other_link->cluster_index == link->cluster_index)
			{
				bool ignorable = false;

				match_assert(THIS_FILE, 1350, other_link->portal_side == !link->portal_side);

				if (link->area > other_link->area)
				{
					if (other_link->area <= MAXIMUM_IGNORED_LEAK_AREA)
					{
						best_links[!link->portal_side][0] = best_links[!link->portal_side][1];
						best_links[!link->portal_side][1] = NULL;
						ignorable = true;
					}
				}
				else if (link->area <= MAXIMUM_IGNORED_LEAK_AREA)
				{
					discard_link = true;
					ignorable = true;
				}

				leak_cluster_index = link->cluster_index;
				leak_areas[0] = link->area;
				leak_areas[1] = other_link->area;
				leak_ignorable = ignorable;
			}

			if (!discard_link)
			{
				best_links[link->portal_side][1] = best_links[link->portal_side][0];
				best_links[link->portal_side][0] = link;
			}
		}
		else if (!best_links[link->portal_side][1] || link->area > best_links[link->portal_side][1]->area)
		{
			best_links[link->portal_side][1] = link;
		}
	}

	if (leak_cluster_index != NONE && (!best_links[0][0] || !best_links[1][0] || !leak_ignorable))
	{
		report_index = match_report_warning(THIS_FILE, 1407)(error_state, "portal leakage", "portal #%d was touched by cluster #%d on both sides, so somehow the cluster leaked around the portal (leaf areas %f/%f)",
			portal_index, leak_cluster_index, leak_areas[0], leak_areas[1]);

		success = false;
	}
	else if (leak_cluster_index != NONE && TEST_FLAG(parameter_flags, _structure_builder_parameter_verbose_bit))
	{
		match_report_warning(THIS_FILE, 1415)(error_state, "portal possible leakage", "portal #%d was touched by cluster #%d on both sides (but it's ignorable) - maybe the cluster leaked around the portal (leaf areas %f/%f)",
			portal_index, leak_cluster_index, leak_areas[0], leak_areas[1]);
	}

	if (success)
	{
		for (portal_side = 0; portal_side < 2; portal_side++)
		{
			if (!best_links[portal_side][0])
			{
				report_index = match_report_warning(THIS_FILE, 1431)(error_state, "portal missing link", "portal #%d couldn't find a cluster on side #%d", portal_index, portal_side);

				success = false;
				break;
			}
			else if (best_links[portal_side][1])
			{
				real best_link_area = best_links[portal_side][0]->area;
				real next_link_area = best_links[portal_side][1]->area;

				match_assert(THIS_FILE, 1441, best_link_area >= next_link_area);

				if (next_link_area / best_link_area > 0.2f)
				{
					report_index = match_report_warning(THIS_FILE, 1445)(error_state, "portal couldn't pick cluster", "portal #%d side #%d found two good cluster choices (#%d/%f, #%d/%f)",
						portal_index, portal_side, best_links[portal_side][0]->cluster_index, best_link_area, best_links[portal_side][1]->cluster_index, next_link_area);

					success = false;
					break;
				}
			}
		}
	}

	if (success)
	{
		match_assert(THIS_FILE, 1458, best_links[0][0] && best_links[1][0]);

		best_links[0][0]->valid = true;
		best_links[1][0]->valid = true;
		portal.cluster_indices[0] = (short)best_links[0][0]->cluster_index;
		portal.cluster_indices[1] = (short)best_links[1][0]->cluster_index;
	}
	else
	{
		error_state->add_polygon(report_index, portal.vertices.get_elements(), portal.vertices.count, global_real_argb_yellow);
		portal.unconnected = true;
	}

	for (link_index = 0; link_index < portal.cluster_links.count; link_index++)
	{
		structure_builder_cluster_link const &link = portal.cluster_links.element(link_index);

		if (!link.valid)
		{
			structure_builder_cluster &cluster = clusters.element(link.cluster_index);
			bool found = false;
			long index;

			for (index = 0; index < cluster.portal_designators.count; index++)
			{
				long portal_designator = cluster.portal_designators.element(index);

				if (LARGE_BSP3D_DESIGNATOR_INDEX(portal_designator) == portal_index && LARGE_BSP3D_DESIGNATOR_FLAG(portal_designator) == link.portal_side)
				{
					cluster.portal_designators.delete_element(index);
					found = true;
					break;
				}
			}

			match_assert(THIS_FILE, 1496, found);
		}
	}

	return success;
}

/* tiny clusters without portals come from inaccuracies: their leaves go to the clusters nearby */
bool structure_builder::fix_degenerate_clusters()
{
	long degenerate_cluster_count = 0;
	long cluster_index;

	for (cluster_index = 0; cluster_index < clusters.count; cluster_index++)
	{
		structure_builder_cluster &cluster = clusters.element(cluster_index);

		if (cluster.portal_designators.count == 0 && cluster.leaf_count < MAXIMUM_LEAVES_PER_DEGENERATE_CLUSTER)
		{
			real leaf_fraction = (real)cluster.leaf_count;

			leaf_fraction /= (real)collision->leaf_count;

			if (leaf_fraction < 0.05f)
			{
				cluster.degenerate = true;
				degenerate_cluster_count++;
			}
		}
	}

	valid_cluster_count = clusters.count - degenerate_cluster_count;

	if (valid_cluster_count == 0)
	{
		match_report_warning(THIS_FILE, 1537)(error_state, "no valid clusters found", "all %d clusters appear to be degenerate", clusters.count);

		for (cluster_index = 0; cluster_index < clusters.count; cluster_index++)
		{
			clusters.element(cluster_index).degenerate = false;
		}

		valid_cluster_count = clusters.count;
	}
	else if (valid_cluster_count < clusters.count)
	{
		array_template<long> old_cluster_indices;
		array_template<long> new_cluster_indices;
		long portal_index;
		long leaf_index;

		old_cluster_indices.resize(clusters.count);
		new_cluster_indices.resize(clusters.count);
		clusters.map_sort(degenerate_cluster_comparison, NULL, &old_cluster_indices, &new_cluster_indices);

		for (portal_index = 0; portal_index < portals.count; portal_index++)
		{
			structure_builder_portal *portal = portals.get_element(portal_index);

			if (!portal->discarded)
			{
				long portal_side;
				long link_index;

				for (portal_side = 0; portal_side < 2; portal_side++)
				{
					if (portal->cluster_indices[portal_side] != NONE)
					{
						portal->cluster_indices[portal_side] = (short)new_cluster_indices.element(portal->cluster_indices[portal_side]);
						match_assert(THIS_FILE, 1578, (portal->cluster_indices[portal_side] >= 0) && (portal->cluster_indices[portal_side] < valid_cluster_count));
					}
				}

				for (link_index = 0; link_index < portal->cluster_links.count; link_index++)
				{
					structure_builder_cluster_link *link = portal->cluster_links.get_element(link_index);

					link->cluster_index = new_cluster_indices.element(link->cluster_index);

					if (link->valid)
					{
						match_assert(THIS_FILE, 1590, (link->cluster_index >= 0) && (link->cluster_index < valid_cluster_count));
					}
				}
			}
		}

		for (leaf_index = 0; leaf_index < leaves.count; leaf_index++)
		{
			structure_builder_leaf *leaf = leaves.get_element(leaf_index);
			long new_cluster_index = new_cluster_indices.element(leaf->cluster_index);

			if (new_cluster_index < valid_cluster_count)
			{
				leaf->cluster_index = new_cluster_index;
			}
			else
			{
				structure_builder_cluster *cluster = clusters.get_element(new_cluster_index);

				leaf->cluster_index = NONE;
				match_assert(THIS_FILE, 1617, cluster->degenerate);
				match_assert(THIS_FILE, 1618, cluster->leaf_count > 0);
				cluster->leaf_count--;
			}
		}

		for (leaf_index = 0; leaf_index < leaves.count; leaf_index++)
		{
			structure_builder_leaf *leaf = leaves.get_element(leaf_index);

			if (leaf->cluster_index == NONE)
			{
				structure_builder_cluster *new_cluster;

				leaf->cluster_index = find_nearby_cluster(leaf_index);
				new_cluster = clusters.get_element(leaf->cluster_index);
				match_assert(THIS_FILE, 1635, !new_cluster->degenerate);
				new_cluster->leaf_count++;
			}
		}
	}

	assert_portals_valid();
	assert_clusters_valid();

	return true;
}

bool structure_builder::degenerate_cluster_comparison(structure_builder_cluster const *cluster0, structure_builder_cluster const *cluster1, void const *data)
{
	return cluster0->degenerate && !cluster1->degenerate;
}

long structure_builder::find_nearby_cluster(long leaf_index) const
{
	long cluster_index = NONE;
	long iteration_count = 0;
	real_point3d center;
	real original_radius;
	real radius;

	leaf_map_get_leaf_bounds(&leaf_map, leaf_index, &center, &original_radius);
	match_assert(THIS_FILE, 1670, original_radius > 0.0f);
	radius = PIN(original_radius, 0.001f, 0.125f);

	do
	{
		long visited_leaf_count = find_nearby_cluster_recursive(&center, radius, 0, &cluster_index);

		if (visited_leaf_count >= leaves.count || iteration_count >= MAXIMUM_NEARBY_CLUSTER_ITERATIONS)
		{
			break;
		}

		radius *= 2.0f;
		iteration_count++;
	} while (cluster_index == NONE);

	if (cluster_index == NONE)
	{
		long report_index = match_report_error(THIS_FILE, 1693)(error_state, "degenerate leaf couldn't find a cluster", "leaf #%d (%f %f %f / %f) ran %d iterations to radius %f but didn't find any clusters",
			leaf_index, center.x, center.y, center.z, original_radius, iteration_count, radius);

		error_state->add_vertex(report_index, &center, MAX(original_radius, 0.2f), global_real_argb_cyan);
		cluster_index = 0;
	}

	return cluster_index;
}

/* returns the number of leaves that were visited */
long structure_builder::find_nearby_cluster_recursive(real_point3d const *point, real radius, long node_index, long *cluster_index) const
{
	long visited_leaf_count = 0;

	if (!LARGE_BSP3D_DESIGNATOR_FLAG(node_index))
	{
		large_bsp3d_node const &node = collision->bsp3d_nodes.element(node_index);
		real distance = plane3d_distance_to_point(&collision->planes.element(node.plane_index), point);

		if (distance < radius)
		{
			visited_leaf_count = find_nearby_cluster_recursive(point, radius, node.child_indices[0], cluster_index);
		}

		if (*cluster_index == NONE && distance > -radius)
		{
			visited_leaf_count += find_nearby_cluster_recursive(point, radius, node.child_indices[1], cluster_index);
		}
	}
	else if (node_index != NONE)
	{
		*cluster_index = leaves.element(LARGE_BSP3D_DESIGNATOR_INDEX(node_index)).cluster_index;
		visited_leaf_count = 1;
	}

	return visited_leaf_count;
}

bool structure_builder::build_cluster_bounds()
{
	long leaf_index;

	progress_new("building cluster bounds");
	match_assert(THIS_FILE, 1754, leaves.count==leaf_map.leaves.count);

	for (leaf_index = 0; leaf_index < leaf_map.leaves.count; leaf_index++)
	{
		structure_builder_cluster &cluster = clusters.element(leaves.element(leaf_index).cluster_index);
		map_leaf const *leaf = TAG_BLOCK_GET_ELEMENT(&leaf_map.leaves, LARGE_BSP3D_DESIGNATOR_INDEX(leaf_index), map_leaf);
		long index;

		progress_update(leaf_index, leaf_map.leaves.count);

		for (index = 0; index < leaf->connection_designators.count; index++)
		{
			long const *connection_designator = TAG_BLOCK_GET_ELEMENT(&leaf->connection_designators, index, long);
			leaf_connection const *connection = TAG_BLOCK_GET_ELEMENT(&leaf_map.connections, *connection_designator & k_leaf_connection_designator_index_mask, leaf_connection);

			real_rectangle3d_enclose_points(&cluster.bounds, connection->vertices.count, (real_point3d const *)connection->vertices.address);
		}
	}

	progress_done();

	return true;
}

bool structure_builder::compute_cluster_properties()
{
	long leaf_index;

	progress_new("computing cluster properties");

	for (leaf_index = 0; leaf_index < leaves.count; leaf_index++)
	{
		structure_builder_leaf const &leaf = leaves.element(leaf_index);

		progress_update(leaf_index, leaves.count);

		if (leaf.sky_index != NONE)
		{
			structure_builder_cluster &cluster = clusters.element(leaf.cluster_index);

			if (cluster.sky_index != NONE && cluster.sky_index != leaf.sky_index)
			{
				long report_index = match_report_warning(THIS_FILE, 1807)(error_state, "cluster contains multiple skies", "cluster #%d contains skies #%d and #%d", leaf.cluster_index, cluster.sky_index, leaf.sky_index);
				real_point3d midpoint;

				midpoint.x = (cluster.bounds.x1 + cluster.bounds.x0) * 0.5f;
				midpoint.y = (cluster.bounds.y1 + cluster.bounds.y0) * 0.5f;
				midpoint.z = (cluster.bounds.z1 + cluster.bounds.z0) * 0.5f;
				error_state->add_vertex(report_index, &midpoint, 1.0f, global_real_argb_blue);
			}
			else
			{
				cluster.sky_index = leaf.sky_index;
			}
		}
	}

	progress_done();

	return true;
}
