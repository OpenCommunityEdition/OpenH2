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
#include "structures/leaf_map.h"
#include "tag_files/tag_groups.h"
#include "tool/geometry/collision_geometry/collision_geometry.h"
#include "tool/geometry/structure_geometry/structure_builder.h"

#include <math.h>

/* ---------- constants */

#define THIS_FILE ".\\geometry\\structure_geometry\\structure_build_clusters.cpp"

enum
{
	MAXIMUM_NEARBY_CLUSTER_ITERATIONS = 1000,
	MAXIMUM_LEAVES_PER_DEGENERATE_CLUSTER = 32
};

/* how much of a connection has to be covered by portals to be closed, or to be suspicious */
static real const k_connection_closed_ratio = 0.75f;
static real const k_connection_partially_closed_ratio = 0.25f;

static real const k_leaf_map_sliver_epsilon = 1.0f / 4096.0f; /* the name is a guess */

/* ---------- code */

bool structure_builder::build_leaf_map()
{
	bool success = true;
	leaf_map_input_data leaf_map_input;

	match_assert(THIS_FILE, 61, !TEST_BIT(status_flags, _structure_builder_status_built_leaf_map_bit));
	match_assert(THIS_FILE, 62, TEST_BIT(status_flags, _structure_builder_status_cut_leaves_by_portal_planes_bit));

	collision->build_leaf_map_parameters(&leaf_map_input);
	SET_FLAG(leaf_map_input.flags, _leaf_map_input_remove_sliver_connections_bit, true);

	if (!leaf_map_new(&leaf_map, &leaf_map_input, k_leaf_map_sliver_epsilon))
	{
		error(_error_silent, c_string_resource(3768).c_str());
		success = false;
	}

	SET_FLAG(status_flags, _structure_builder_status_built_leaf_map_bit, true);

	return success;
}

void structure_builder::portal_plane_project_points(long portal_index, long point_count, real_point3d const *points, real_point2d *projected_points) const
{
	structure_builder_portal const &portal = *portals.get_element(portal_index);
	long point_index;

	for (point_index = 0; point_index < point_count; point_index++)
	{
		project_point3d(&points[point_index], (short)portal.plane_projection, portal.plane_projection_sign, &projected_points[point_index]);
	}
}

bool structure_builder::classify_leaf_connections()
{
	bool success = true;
	long portal_plane_index;
	long connection_index;
	array_template<real> connection_closure_areas;

	match_assert(THIS_FILE, 92, !TEST_BIT(status_flags, _structure_builder_status_classified_leaf_connections_bit));
	match_assert(THIS_FILE, 93, TEST_BIT(status_flags, _structure_builder_status_built_leaf_map_bit));

	connection_closure_areas.resize(leaf_map.connections.count);
	progress_new(c_string_resource(0x1354).c_str());

	for (portal_plane_index = 0; portal_plane_index < portal_planes.count; portal_plane_index++)
	{
		structure_builder_portal_plane &portal_plane = *portal_planes.get_element(portal_plane_index);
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

			if (fragment.closes_connection)
			{
				mark_leaf_adjacent_to_portal(portal_plane_index, false, fragment.leaf_indices[0]);
				mark_leaf_adjacent_to_portal(portal_plane_index, true, fragment.leaf_indices[1]);

				long fragment_connection_index = find_leaf_connection(fragment.leaf_indices[0], fragment.leaf_indices[1]);

				if (fragment_connection_index != NONE)
				{
					connection_closure_areas.element(fragment_connection_index) += fragment.area;
				}
				else if (TEST_BIT(parameter_flags, _structure_builder_parameter_verbose_bit) && !fragment.sliver)
				{
					long report_index = match_report_warning(THIS_FILE, 139)(error_state, "fragment without connection", "portal plane #%d fragment #%d area %f (leaves %d/%d) has no associated leaf connection",
						portal_plane_index, fragment_index, fragment.area, fragment.leaf_indices[0], fragment.leaf_indices[1]);

					error_state->add_polygon(report_index, portal_plane.fragment_points.get_element(fragment.first_point_index), fragment.point_count, global_real_argb_yellow);
				}
			}
		}
	}

	progress_done();
	progress_new(c_string_resource(0x1355).c_str());

	for (connection_index = 0; connection_index < leaf_map.connections.count; connection_index++)
	{
		leaf_connection const *connection = TAG_BLOCK_GET_ELEMENT(&leaf_map.connections, connection_index, leaf_connection);

		progress_update(connection_index, leaf_map.connections.count);

		if (connection_closure_areas.element(connection_index) >= (real)(k_connection_closed_ratio * connection->area))
		{
			leaf_map_close_connection(&leaf_map, connection_index);
		}
		else if (connection_closure_areas.element(connection_index) >= (real)(k_connection_partially_closed_ratio * connection->area))
		{
			if (TEST_BIT(parameter_flags, _structure_builder_parameter_verbose_bit))
			{
				long report_index = match_report_warning(THIS_FILE, 166)(error_state, "connection partially closed", "connection %d (leaves %d/%d) area %f closure area %f (ratio %f) but NOT CLOSED",
					connection_index, connection->leaf_indices[0], connection->leaf_indices[1], connection->area, connection_closure_areas.element(connection_index), connection_closure_areas.element(connection_index) / connection->area);

				error_state->add_polygon(report_index, (real_point3d const *)tag_block_get_address(&connection->vertices), connection->vertices.count, global_real_argb_orange);
			}
		}
	}

	progress_done();
	SET_FLAG(status_flags, _structure_builder_status_classified_leaf_connections_bit, true);

	return success;
}

void structure_builder::mark_leaf_adjacent_to_portal(long portal_plane_index, bool leaf_above_plane, long leaf_index)
{
	structure_builder_portal_plane *portal_plane = portal_planes.get_element(portal_plane_index);

	match_assert(THIS_FILE, 210, !portal_plane->adjacent_leaf_bitvectors[!leaf_above_plane].bit_vector_test_flag(leaf_index));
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
			match_vassert(THIS_FILE, 244, false, "structure_builder::find_leaf_connection: leaf map is corrupt");
		}

		if (found)
		{
			match_assert(THIS_FILE, 250, connection_index==NONE);
			connection_index = leaf_connection_index;
		}
	}

	return connection_index;
}

bool structure_builder::build_leaves()
{
	bool success = true;
	long leaf_index;

	match_assert(THIS_FILE, 267, !TEST_BIT(status_flags, _structure_builder_status_built_leaves_bit));
	match_assert(THIS_FILE, 268, TEST_BIT(status_flags, _structure_builder_status_built_leaf_map_bit));
	match_assert(THIS_FILE, 269, TEST_BIT(status_flags, _structure_builder_status_cut_leaves_by_portal_planes_bit));

	progress_new(c_string_resource(0x1356).c_str());
	leaves.resize(leaf_map.leaves.count);

	for (leaf_index = 0; leaf_index < leaves.count; leaf_index++)
	{
		structure_builder_leaf &leaf = *leaves.get_element(leaf_index);

		progress_update(leaf_index, leaves.count);
		leaf.cluster_index = NONE;
		leaf.sky_index = NONE;
		leaf.media_index = NONE;
		leaf.media_plane_designator = NONE;
		leaf.bounds = *global_null_rectangle3d;
	}

	progress_done();
	SET_FLAG(status_flags, _structure_builder_status_built_leaves_bit, true);

	return success;
}

bool structure_builder::color_portal_fragments()
{
	bool success = true;
	long portal_plane_index;

	match_assert(THIS_FILE, 305, !TEST_BIT(status_flags, _structure_builder_status_colored_fragments_bit));
	match_assert(THIS_FILE, 306, TEST_BIT(status_flags, _structure_builder_status_built_portal_fragments_bit));
	match_assert(THIS_FILE, 307, TEST_BIT(status_flags, _structure_builder_status_built_leaf_map_bit));
	match_assert(THIS_FILE, 308, TEST_BIT(status_flags, _structure_builder_status_classified_leaf_connections_bit));

	progress_new(c_string_resource(0x1357).c_str());

	for (portal_plane_index = 0; portal_plane_index < portal_planes.count; portal_plane_index++)
	{
		structure_builder_portal_plane &portal_plane = *portal_planes.get_element(portal_plane_index);
		long fragment_index;

		portal_plane.leaf_color_indices.resize_fill(leaf_map.leaves.count, NONE);
		progress_update(portal_plane_index, portal_planes.count);

		for (fragment_index = 0; fragment_index < portal_plane.fragments.count; fragment_index++)
		{
			structure_builder_portal_fragment &fragment = portal_plane.fragments.element(fragment_index);

			if (fragment.sliver || fragment.closes_connection)
			{
			}
			else
			{
				fragment.color_indices[0] = color_portal_adjacent_leaf(portal_plane_index, false, fragment.leaf_indices[0], NONE, NONE);
				fragment.color_indices[1] = color_portal_adjacent_leaf(portal_plane_index, true, fragment.leaf_indices[1], NONE, NONE);
			}
		}
	}

	progress_done();
	SET_FLAG(status_flags, _structure_builder_status_colored_fragments_bit, true);

	return success;
}

/* gives the leaf, and all leaves that are connected with it on this side of the portal plane, a color; returns the color */
long structure_builder::color_portal_adjacent_leaf(long portal_plane_index, bool leaf_above_plane, long leaf_index, long connection_index, long color_index)
{
	structure_builder_portal_plane *portal_plane = portal_planes.get_element(portal_plane_index);
	long leaf_color_index = portal_plane->leaf_color_indices.element(leaf_index);

	if (leaf_color_index != NONE)
	{
		if (color_index != NONE && color_index != leaf_color_index && TEST_BIT(parameter_flags, _structure_builder_parameter_verbose_bit))
		{
			long report_index = match_report_warning(THIS_FILE, 363)(error_state, "portal color mismatch", "portal plane #%d color #%d found leaf %d already had color #%d",
				portal_plane_index, color_index, leaf_index, leaf_color_index);
			leaf_connection const *connection = TAG_BLOCK_GET_ELEMENT(&leaf_map.connections, connection_index, leaf_connection);

			error_state->add_polygon(report_index, TAG_BLOCK_GET_ELEMENT(&connection->vertices, 0, real_point3d), connection->vertices.count, global_real_argb_red);
		}

		color_index = leaf_color_index;
	}
	else
	{
		bool leaf_adjacent = portal_plane->adjacent_leaf_bitvectors[leaf_above_plane].bit_vector_test_flag(leaf_index);
		structure_builder_leaf const *leaf = leaves.get_element(leaf_index);
		map_leaf const *map_leaf_pointer = TAG_BLOCK_GET_ELEMENT(&leaf_map.leaves, LARGE_BSP3D_DESIGNATOR_INDEX(leaf_index), map_leaf);
		long index;

		if (color_index == NONE)
		{
			color_index = portal_plane->colors.new_element_index();
			portal_plane->colors.element(color_index).cluster_index = leaf->cluster_index;
		}

		match_assert(THIS_FILE, 393, !portal_plane->adjacent_leaf_bitvectors[!leaf_above_plane].bit_vector_test_flag(leaf_index));

		long cluster_index = portal_plane->colors.element(color_index).cluster_index;
		match_assert(THIS_FILE, 397, leaf->cluster_index==cluster_index);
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
					if (TEST_BIT(parameter_flags, _structure_builder_parameter_verbose_bit))
					{
						long report_index = match_report_warning(THIS_FILE, 431)(error_state, "portal color leak", "portal plane #%d color #%d leaked to other side of portal (leaf indices %d/%d, clusters %d/%d)",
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
	}

	return color_index;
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
			bool correct_side_of_plane = true;
			long above_count = 0;
			long below_count = 0;
			long on_plane_count = 0;
			long vertex_index;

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

			if (leaf_above_plane)
			{
				correct_side_of_plane = correct_side_of_plane && below_count == 0;
			}
			else
			{
				correct_side_of_plane = correct_side_of_plane && above_count == 0;
			}

			if (leaf_adjacent)
			{
				match_assert(THIS_FILE, 508, correct_side_of_plane);
			}

			if (on_plane_count == connection->vertices.count && TEST_BIT(parameter_flags, _structure_builder_parameter_verbose_bit))
			{
				long report_index = match_report_warning(THIS_FILE, 519)(error_state, "connection on portal plane", "portal plane #%d found connection #%d on its plane but plane index #%d!=#%d",
					portal_plane_index, connection_index, connection->plane_index, LARGE_BSP3D_DESIGNATOR_INDEX(portal_plane->bsp_plane_designator));

				error_state->add_polygon(report_index, (real_point3d const *)tag_block_get_address(&connection->vertices), connection->vertices.count, global_real_argb_blue);
			}

			if (correct_side_of_plane && on_plane_count > 0)
			{
				adjacent = true;
			}
		}

		if (leaf_above_plane)
		{
			portal_plane->tested_connection_bitvectors[1].bit_vector_set_flag(connection_index, true);
			portal_plane->adjacent_connection_bitvectors[1].bit_vector_set_flag(connection_index, adjacent);
		}
		else
		{
			portal_plane->tested_connection_bitvectors[0].bit_vector_set_flag(connection_index, true);
			portal_plane->adjacent_connection_bitvectors[0].bit_vector_set_flag(connection_index, adjacent);
		}
	}

	return portal_plane->adjacent_connection_bitvectors[leaf_above_plane ? 1 : 0].bit_vector_test_flag(connection_index);
}

bool structure_builder::build_clusters()
{
	bool success = true;
	long leaf_index;

	match_assert(THIS_FILE, 631, !TEST_BIT(status_flags, _structure_builder_status_built_clusters_bit));
	match_assert(THIS_FILE, 632, TEST_BIT(status_flags, _structure_builder_status_built_leaves_bit));
	match_assert(THIS_FILE, 633, TEST_BIT(status_flags, _structure_builder_status_built_leaf_map_bit));
	match_assert(THIS_FILE, 634, TEST_BIT(status_flags, _structure_builder_status_classified_leaf_connections_bit));

	progress_new(c_string_resource(0x135b).c_str());

	for (leaf_index = 0; leaf_index < leaves.count; leaf_index++)
	{
		structure_builder_leaf const &leaf = *leaves.get_element(leaf_index);

		progress_update(leaf_index, leaves.count);

		if (leaf.cluster_index == NONE)
		{
			grow_cluster(new_cluster(), leaf_index);
		}
	}

	progress_done();
	progress_new(c_string_resource(0x135c).c_str());

	long map_leaf_index;

	for (map_leaf_index = 0; map_leaf_index < leaf_map.leaves.count; map_leaf_index++)
	{
		map_leaf const *leaf = TAG_BLOCK_GET_ELEMENT(&leaf_map.leaves, LARGE_BSP3D_DESIGNATOR_INDEX(map_leaf_index), map_leaf);
		long cluster_index = leaves.get_element(map_leaf_index)->cluster_index;

		progress_update(map_leaf_index, leaves.count);
		clusters.get_element(cluster_index)->leaf_count++;
	}

	SET_FLAG(status_flags, _structure_builder_status_built_clusters_bit, true);
	assert_portals_valid();
	assert_clusters_valid();

	return success;
}

long structure_builder::new_cluster()
{
	long cluster_index = clusters.new_element_index();
	structure_builder_cluster *cluster = clusters.get_element(cluster_index);

	cluster->bounds = *global_null_rectangle3d;
	cluster->sky_index = NONE;
	cluster->media_index = NONE;
	cluster->media_plane_designator = NONE;

	return cluster_index;
}

void structure_builder::grow_cluster(long cluster_index, long leaf_index)
{
	structure_builder_leaf &leaf = *leaves.get_element(leaf_index);

	if (leaf.cluster_index == NONE)
	{
		leaf.cluster_index = cluster_index;

		map_leaf const *map_leaf_pointer = TAG_BLOCK_GET_ELEMENT(&leaf_map.leaves, LARGE_BSP3D_DESIGNATOR_INDEX(leaf_index), map_leaf);
		short index;

		for (index = 0; index < map_leaf_pointer->connection_designators.count; index++)
		{
			long connection_designator = *TAG_BLOCK_GET_ELEMENT(&map_leaf_pointer->connection_designators, index, long);

			if (TEST_FLAG(connection_designator, 31))
			{
				/* closed: the cluster ends here */
			}
			else
			{
				leaf_connection const *connection = TAG_BLOCK_GET_ELEMENT(&leaf_map.connections, connection_designator & k_leaf_connection_designator_index_mask, leaf_connection);

				grow_cluster(cluster_index, connection->leaf_indices[0] == leaf_index ? connection->leaf_indices[1] : connection->leaf_indices[0]);
			}
		}
	}
}

/* tiny clusters without portals come from inaccuracies: their leaves go to the clusters nearby */
bool structure_builder::fix_degenerate_clusters()
{
	bool success = true;
	long cluster_index;
	long degenerate_cluster_count = 0;

	for (cluster_index = 0; cluster_index < clusters.count; cluster_index++)
	{
		structure_builder_cluster &cluster = *clusters.get_element(cluster_index);

		if (cluster.portal_designators.count == 0 &&
			cluster.leaf_count < MAXIMUM_LEAVES_PER_DEGENERATE_CLUSTER &&
			(real)cluster.leaf_count / collision->leaf_count < 0.05f)
		{
			cluster.degenerate = true;
			degenerate_cluster_count++;
		}
	}

	valid_cluster_count = clusters.count - degenerate_cluster_count;

	if (valid_cluster_count == 0)
	{
		match_report_warning(THIS_FILE, 1063)(error_state, "no valid clusters found", "all %d clusters appear to be degenerate", clusters.count);

		long valid_cluster_index;

		for (valid_cluster_index = 0; valid_cluster_index < clusters.count; valid_cluster_index++)
		{
			structure_builder_cluster &cluster = *clusters.get_element(valid_cluster_index);

			cluster.degenerate = false;
		}

		valid_cluster_count = clusters.count;
	}
	else if (valid_cluster_count < clusters.count)
	{
		array_template<long> old_cluster_indices;
		array_template<long> new_cluster_indices;
		long portal_index;

		old_cluster_indices.resize(clusters.count);
		new_cluster_indices.resize(clusters.count);
		clusters.map_sort(degenerate_cluster_comparison, NULL, &old_cluster_indices, &new_cluster_indices);

		for (portal_index = 0; portal_index < portals.count; portal_index++)
		{
			structure_builder_portal *portal = portals.get_element(portal_index);

			if (!portal->discarded)
			{
				long portal_side;

				for (portal_side = 0; portal_side < 2; portal_side++)
				{
					if (portal->cluster_indices[portal_side] != NONE)
					{
						portal->cluster_indices[portal_side] = (short)new_cluster_indices.element(portal->cluster_indices[portal_side]);
						match_assert(THIS_FILE, 1104, (portal->cluster_indices[portal_side] >= 0) && (portal->cluster_indices[portal_side] < valid_cluster_count));
					}
				}
			}
		}

		long leaf_index;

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
				match_assert(THIS_FILE, 1132, cluster->degenerate);
				match_assert(THIS_FILE, 1133, cluster->leaf_count > 0);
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
				match_assert(THIS_FILE, 1150, !new_cluster->degenerate);
				new_cluster->leaf_count++;
			}
		}
	}

	assert_portals_valid();
	assert_clusters_valid();

	return success;
}

bool structure_builder::degenerate_cluster_comparison(structure_builder_cluster const *cluster0, structure_builder_cluster const *cluster1, void const *data)
{
	return cluster0->degenerate && !cluster1->degenerate;
}

long structure_builder::find_nearby_cluster(long leaf_index) const
{
	long cluster_index = NONE;
	real_point3d center;
	real original_radius;
	real radius;
	long iteration_count = 0;

	leaf_map_get_leaf_bounds(&leaf_map, leaf_index, &center, &original_radius);
	match_assert(THIS_FILE, 1185, original_radius > 0.0f);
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
		long report_index = match_report_error(THIS_FILE, 1208)(error_state, "degenerate leaf couldn't find a cluster", "leaf #%d (%f %f %f / %f) ran %d iterations to radius %f but didn't find any clusters",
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
		large_bsp3d_node const &node = *collision->bsp3d_nodes.get_element(node_index);
		real distance = plane3d_distance_to_point(collision->planes.get_element(node.plane_index), point);

		if (distance < radius)
		{
			visited_leaf_count += find_nearby_cluster_recursive(point, radius, node.child_indices[0], cluster_index);
		}

		if (*cluster_index == NONE && distance > -radius)
		{
			visited_leaf_count += find_nearby_cluster_recursive(point, radius, node.child_indices[1], cluster_index);
		}
	}
	else if (node_index != NONE)
	{
		*cluster_index = leaves.get_element(LARGE_BSP3D_DESIGNATOR_INDEX(node_index))->cluster_index;
		visited_leaf_count = 1;
	}

	return visited_leaf_count;
}

bool structure_builder::build_cluster_bounds()
{
	bool success = true;
	long leaf_index;

	progress_new(c_string_resource(0x135d).c_str());
	match_assert(THIS_FILE, 1269, leaves.count==leaf_map.leaves.count);

	for (leaf_index = 0; leaf_index < leaf_map.leaves.count; leaf_index++)
	{
		structure_builder_cluster &cluster = *clusters.get_element(leaves.get_element(leaf_index)->cluster_index);
		map_leaf const *leaf = TAG_BLOCK_GET_ELEMENT(&leaf_map.leaves, LARGE_BSP3D_DESIGNATOR_INDEX(leaf_index), map_leaf);
		long index;

		progress_update(leaf_index, leaf_map.leaves.count);

		for (index = 0; index < leaf->connection_designators.count; index++)
		{
			leaf_connection const *connection = TAG_BLOCK_GET_ELEMENT(&leaf_map.connections, *TAG_BLOCK_GET_ELEMENT(&leaf->connection_designators, index, long) & k_leaf_connection_designator_index_mask, leaf_connection);

			real_rectangle3d_enclose_points(&cluster.bounds, connection->vertices.count, (real_point3d const *)tag_block_get_address(&connection->vertices));
		}
	}

	progress_done();

	return success;
}

bool structure_builder::compute_cluster_properties()
{
	bool success = true;
	long leaf_index;

	progress_new(c_string_resource(0x135e).c_str());

	for (leaf_index = 0; leaf_index < leaves.count; leaf_index++)
	{
		structure_builder_leaf const &leaf = *leaves.get_element(leaf_index);
		structure_builder_cluster &cluster = *clusters.get_element(leaf.cluster_index);

		progress_update(leaf_index, leaves.count);

		if (leaf.sky_index != NONE)
		{
			if (cluster.sky_index == NONE || cluster.sky_index == leaf.sky_index)
			{
				cluster.sky_index = leaf.sky_index;
			}
			else
			{
				long report_index = match_report_warning(THIS_FILE, 1321)(error_state, "cluster contains multiple skies", "cluster #%d contains skies #%d and #%d", leaf.cluster_index, cluster.sky_index, leaf.sky_index);
				real_point3d midpoint;

				error_state->add_vertex(report_index, rectangle3d_center(&cluster.bounds, &midpoint), 1.0f, global_real_argb_blue);
			}
		}

		if (leaf.media_index != NONE)
		{
			if (cluster.media_index == NONE)
			{
				cluster.media_index = leaf.media_index;
				cluster.media_plane_designator = leaf.media_plane_designator;
			}
			else if (cluster.media_index != leaf.media_index)
			{
				long report_index = match_report_warning(THIS_FILE, 1343)(error_state, "cluster contains multiple media", "cluster #%d contains media #%d and #%d", leaf.cluster_index, cluster.media_index, leaf.media_index);
				real_point3d midpoint;

				error_state->add_vertex(report_index, rectangle3d_center(&cluster.bounds, &midpoint), 1.0f, global_real_argb_blue);
			}
			else if (cluster.media_plane_designator != leaf.media_plane_designator)
			{
				long report_index = match_report_warning(THIS_FILE, 1356)(error_state, "cluster contains multiple media planes", "cluster #%d contains media #%d on planes #%d%s and #%d%s",
					leaf.cluster_index, leaf.media_index,
					LARGE_BSP3D_DESIGNATOR_INDEX(leaf.media_plane_designator), LARGE_BSP3D_DESIGNATOR_FLAG(leaf.media_plane_designator) ? "(flipped)" : "",
					LARGE_BSP3D_DESIGNATOR_INDEX(cluster.media_plane_designator), LARGE_BSP3D_DESIGNATOR_FLAG(cluster.media_plane_designator) ? "(flipped)" : "");
				real_point3d midpoint;

				error_state->add_vertex(report_index, rectangle3d_center(&cluster.bounds, &midpoint), 1.0f, global_real_argb_blue);
			}
		}
	}

	progress_done();

	return success;
}
