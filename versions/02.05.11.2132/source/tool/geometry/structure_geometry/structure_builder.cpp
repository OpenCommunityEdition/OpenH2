/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/progress.h"
#include "math/real_math.h"
#include "objects/scenery_definitions.h"
#include "structures/leaf_map.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"
#include "tool/geometry/structure_geometry/structure_builder.h"
#include "tool/tool.h"

#include <float.h>
#include <stdio.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "geometry\\structure_geometry\\structure_builder.cpp"

enum
{
	MAXIMUM_SUBCLUSTER_SURFACE_COUNT_BUCKETS = 256
};

/* ---------- globals */

static char const render_directory_name[] = "\\render\\";
static char const data_directory_name[] = "\\data\\";

/* ---------- code */

structure_builder::structure_builder()
{
	csstrnzcpy(name, "", sizeof(name));
	connected = NULL;
	collision = NULL;
	error_state = NULL;
	status_flags = 0;
	parameter_flags = 0;
	not_in_world_section_index = NONE;
	leaf_map_initialize(&leaf_map);
}

structure_builder::~structure_builder()
{
	leaf_map_delete(&leaf_map);
}

void structure_builder::setup(connected_geometry *connected, collision_geometry *collision, error_report_state *error_state, unsigned long parameter_flags)
{
	match_assert(THIS_FILE, 59, connected);
	match_assert(THIS_FILE, 60, collision);
	match_assert(THIS_FILE, 61, error_state);
	match_assert(THIS_FILE, 62, VALID_FLAGS(parameter_flags, NUMBER_OF_STRUCTURE_BUILDER_PARAMETER_FLAGS));
	match_assert(THIS_FILE, 65, !this->connected);

	this->connected = connected;
	this->collision = collision;
	this->error_state = error_state;
	this->parameter_flags = parameter_flags;
	csstrnzcpy(name, connected->name, sizeof(name));
}

bool structure_builder::build_portals_and_clusters()
{
	bool success = true;

	if (TEST_FLAG(parameter_flags, _structure_builder_parameter_convex_portals_only_bit))
	{
		success = success && find_portals();
		warn_about_exposed_edges();
		success = success && cut_leaves_by_portals();
		success = success && clip_portals_to_bsp();
		success = success && convex_portals();
		success = success && build_leaf_map();
		success = success && build_leaves();
		success = success && close_leaf_connections();
		success = success && build_clusters();
	}
	else
	{
		success = success && build_portal_planes();
		success = success && cut_leaves_by_portal_planes();
		success = success && build_leaf_map();
		leaf_portal_connections.resize_fill(leaf_map.connections.count, 0);
		success = success && build_portal_fragments();
		success = success && classify_leaf_connections();
		success = success && build_leaves();
		success = success && build_clusters();
		success = success && color_portal_fragments();
		success = success && collect_portal_fragments();
		SET_FLAG(status_flags, _structure_builder_status_clipped_portals_bit, true);
		success = success && convex_portals();
	}

	success = success && fix_degenerate_clusters();
	success = success && collect_valid_portals();
	success = success && build_cluster_bounds();

	if (TEST_FLAG(parameter_flags, _structure_builder_parameter_verbose_bit))
	{
		print_cluster_diagnostics("new pipeline");
	}

	success = success && finalize_portals_and_clusters();

	if (TEST_FLAG(parameter_flags, _structure_builder_parameter_verbose_bit))
	{
		printf("built clusters - %d clusters %d portals\n", portals.count, clusters.count);
	}

	return success;
}

void structure_builder::report_summary(structure_builder_summary *summary) const
{
	long cluster_index;

	match_assert(THIS_FILE, 299, summary);

	csmemset(summary, 0, sizeof(*summary));
	summary->portal_count = portals.count;
	summary->cluster_count = clusters.count;
	summary->subcluster_count = 0;
	summary->environment_object_palette_count = environment_object_palette.count;
	summary->environment_object_count = environment_objects.count;

	for (cluster_index = 0; cluster_index < clusters.count; cluster_index++)
	{
		structure_builder_cluster const *cluster = clusters.get_element(cluster_index);

		summary->subcluster_count += cluster->subclusters.count;
	}
}

void structure_builder::print_cluster_diagnostics(char const *description) const
{
	long adjacent_leaf_count = 0;
	long discarded_portal_count = 0;
	long unconnected_portal_count = 0;
	long minimum_vertex_count = LONG_MAX;
	long maximum_vertex_count = LONG_MIN;
	long degenerate_cluster_count = 0;
	long minimum_portal_count = LONG_MAX;
	long maximum_portal_count = LONG_MIN;
	long leaf_index;
	long portal_index;
	long cluster_index;

	for (leaf_index = 0; leaf_index < leaf_map.leaves.count; leaf_index++)
	{
		map_leaf const *leaf = TAG_BLOCK_GET_ELEMENT(&leaf_map.leaves, leaf_index & MASK(31), map_leaf);
		long connection_index;

		for (connection_index = 0; connection_index < leaf->connection_designators.count; connection_index++)
		{
			if (*TAG_BLOCK_GET_ELEMENT(&leaf->connection_designators, connection_index, long) & k_leaf_connection_designator_closed_flag)
			{
				adjacent_leaf_count++;
				break;
			}
		}
	}

	for (portal_index = 0; portal_index < portals.count; portal_index++)
	{
		structure_builder_portal const *portal = portals.get_element(portal_index);

		if (portal->discarded)
		{
			discarded_portal_count++;
		}
		else if (portal->unconnected)
		{
			unconnected_portal_count++;
		}
		else
		{
			minimum_vertex_count = MIN(minimum_vertex_count, portal->vertices.count);
			maximum_vertex_count = MAX(maximum_vertex_count, portal->vertices.count);
		}
	}
	if (portals.count == 0)
	{
		minimum_vertex_count = maximum_vertex_count = 0;
	}

	for (cluster_index = 0; cluster_index < clusters.count; cluster_index++)
	{
		structure_builder_cluster const *cluster = clusters.get_element(cluster_index);

		if (cluster->degenerate)
		{
			degenerate_cluster_count++;
		}
		else
		{
			minimum_portal_count = MIN(minimum_portal_count, cluster->portal_designators.count);
			maximum_portal_count = MAX(maximum_portal_count, cluster->portal_designators.count);
		}
	}
	if (clusters.count == 0)
	{
		minimum_portal_count = maximum_portal_count = 0;
	}

	printf("=== printing portal and cluster diagnostics for %s\n", description);
	printf("    %d leaves (%d with adjacent cluster portals)\n", leaves.count, adjacent_leaf_count);
	printf("    %d valid portals (%d discarded, %d unconnected), vertex counts in [%d,%d]\n", valid_portal_count, discarded_portal_count, unconnected_portal_count, minimum_vertex_count, maximum_vertex_count);
	printf("    %d valid clusters (%d degenerate), portal counts in [%d,%d]\n", valid_cluster_count, degenerate_cluster_count, minimum_portal_count, maximum_portal_count);
}

void structure_builder::print_render_bsp_diagnostics() const
{
	printf("=== printing render bsp diagnostics\n");
	printf("    world bounds (%.2f %.2f %.2f) - (%.2f %.2f %.2f)\n", world_bounds.x0, world_bounds.y0, world_bounds.z0, world_bounds.x1, world_bounds.y1, world_bounds.z1);
	printf("    render bsp has %d nodes, %d leaves\n", nodes.count, leaves.count);
}

void structure_builder::print_subcluster_diagnostics(char const *description) const
{
	real maximum_bucket_sizes[MAXIMUM_SUBCLUSTER_SURFACE_COUNT_BUCKETS];
	real minimum_bucket_sizes[MAXIMUM_SUBCLUSTER_SURFACE_COUNT_BUCKETS];
	long bucket_counts[MAXIMUM_SUBCLUSTER_SURFACE_COUNT_BUCKETS];
	long minimum_subcluster_count = LONG_MAX;
	long maximum_subcluster_count = LONG_MIN;
	long minimum_surface_count = LONG_MAX;
	long maximum_surface_count = LONG_MIN;
	long valid_cluster_count = 0;
	long valid_subcluster_count = 0;
	real minimum_size = REAL_MAX;
	real maximum_size = -REAL_MAX;
	real total_minimum_size = 0.0f;
	real total_maximum_size = 0.0f;
	long total_surface_count = 0;
	real median_surface_count = 0.0f;
	long mode_surface_count = 0;
	long cluster_index;
	long bucket_index;

	for (bucket_index = 0; bucket_index < MAXIMUM_SUBCLUSTER_SURFACE_COUNT_BUCKETS; bucket_index++)
	{
		bucket_counts[bucket_index] = 0;
		minimum_bucket_sizes[bucket_index] = REAL_MAX;
		maximum_bucket_sizes[bucket_index] = -REAL_MAX;
	}
	csmemset(bucket_counts, 0, sizeof(bucket_counts));

	for (cluster_index = 0; cluster_index < clusters.count; cluster_index++)
	{
		structure_builder_cluster const *cluster = clusters.get_element(cluster_index);

		if (!cluster->degenerate)
		{
			long cluster_subcluster_count = 0;
			long subcluster_index;

			valid_cluster_count++;

			for (subcluster_index = 0; subcluster_index < cluster->subclusters.count; subcluster_index++)
			{
				structure_builder_subcluster const *subcluster = cluster->subclusters.get_element(subcluster_index);
				long bucket_index = MIN(subcluster->surface_count, MAXIMUM_SUBCLUSTER_SURFACE_COUNT_BUCKETS - 1);

				if (!subcluster->discarded && subcluster->surface_count != 0)
				{
					real_vector3d size;
					real subcluster_minimum_size;
					real subcluster_maximum_size;

					size.i = subcluster->bounds.x1 - subcluster->bounds.x0;
					size.j = subcluster->bounds.y1 - subcluster->bounds.y0;
					size.k = subcluster->bounds.z1 - subcluster->bounds.z0;
					subcluster_minimum_size = MIN(size.i, MIN(size.j, size.k));
					subcluster_maximum_size = MAX(size.i, MAX(size.j, size.k));

					minimum_size = MIN(minimum_size, subcluster_maximum_size);
					maximum_size = MAX(maximum_size, subcluster_maximum_size);
					minimum_bucket_sizes[bucket_index] = MIN(minimum_bucket_sizes[bucket_index], subcluster_maximum_size);
					maximum_bucket_sizes[bucket_index] = MAX(maximum_bucket_sizes[bucket_index], subcluster_maximum_size);
					valid_subcluster_count++;
					total_minimum_size += subcluster_minimum_size;
					cluster_subcluster_count++;
					total_maximum_size += subcluster_maximum_size;
				}

				if (!subcluster->discarded)
				{
					minimum_surface_count = MIN(minimum_surface_count, subcluster->surface_count);
					maximum_surface_count = MAX(maximum_surface_count, subcluster->surface_count);
					total_surface_count += subcluster->surface_count;
					bucket_counts[bucket_index]++;
				}
			}

			minimum_subcluster_count = MIN(minimum_subcluster_count, cluster_subcluster_count);
			maximum_subcluster_count = MAX(maximum_subcluster_count, cluster_subcluster_count);
		}
	}

	if (valid_subcluster_count > 0)
	{
		long median_index = valid_subcluster_count / 2 + 1;
		long subcluster_count = 0;
		long maximum_bucket_count = LONG_MIN;

		for (bucket_index = 0; bucket_index < MAXIMUM_SUBCLUSTER_SURFACE_COUNT_BUCKETS; bucket_index++)
		{
			long bucket_count = bucket_counts[bucket_index];

			if (subcluster_count < median_index && subcluster_count + bucket_count >= median_index)
			{
				if (bucket_index == 0)
				{
					median_surface_count = 0.0f;
				}
				else
				{
					real interp = (real)(median_index - subcluster_count) / (real)bucket_count;

					match_assert(THIS_FILE, 538, (interp >= 0.0f) && (interp <= 1.0f));
					median_surface_count = (real)(bucket_index - 1) + interp;
				}
			}
			subcluster_count += bucket_count;

			if (bucket_count > maximum_bucket_count)
			{
				maximum_bucket_count = bucket_count;
				mode_surface_count = bucket_index;
			}
		}
	}

	printf("=== printing subcluster diagnostics for %s\n", description);
	printf("    %d clusters have %d subclusters (counts [%d, %d])\n", valid_cluster_count, valid_subcluster_count, minimum_subcluster_count, maximum_subcluster_count);

	if (valid_subcluster_count > 0)
	{
		printf("    subcluster size range %.2f - %.2f (avg %.2f, avg minsize %.2f)\n", minimum_size, maximum_size, total_maximum_size / (real)valid_subcluster_count, total_minimum_size / (real)valid_subcluster_count);
		printf("    surface count range %d - %d (mean %.2f, median %.2f, mode %d)\n", minimum_surface_count, maximum_surface_count, (real)total_surface_count / (real)valid_subcluster_count, median_surface_count, mode_surface_count);

		if (TEST_FLAG(parameter_flags, _structure_builder_parameter_print_subcluster_distribution_bit))
		{
			printf("    subcluster distribution by surface count:\n");

			for (bucket_index = 0; bucket_index <= maximum_surface_count; bucket_index++)
			{
				printf("      %3d:%4d", bucket_index, bucket_counts[bucket_index]);
				if (bucket_counts[bucket_index] > 0)
				{
					printf(" (sizes %.2f - %.2f)", minimum_bucket_sizes[bucket_index], maximum_bucket_sizes[bucket_index]);
				}
				printf("\n");
			}
		}
	}
}

bool structure_builder::divide_geometry_by_clusters()
{
	long cluster_count = clusters.count;
	long region_count = cluster_count + 2;

	connected->divide_section_into_clusters(0, region_count, cluster_count);
	match_assert(THIS_FILE, 595, connected->regions.count == region_count);
	match_assert(THIS_FILE, 596, connected->sections.count == region_count);

	sky_section_index = clusters.count;
	not_in_world_section_index = clusters.count + 1;

	return true;
}

bool structure_builder::divide_geometry_by_subclusters()
{
	long cluster_index;
	long triangle_index;

	match_assert(THIS_FILE, 611, !TEST_FLAG(status_flags, _structure_builder_status_divided_triangles_by_subsection_bit));
	match_assert(THIS_FILE, 617, connected->sections.count == clusters.count + 2);

	for (cluster_index = 0; cluster_index < clusters.count; cluster_index++)
	{
		structure_builder_cluster *cluster = clusters.get_element(cluster_index);
		connected_section *section = connected->sections.get_element(cluster_index);

		section->subsection_count = cluster->subclusters.count;
	}

	for (triangle_index = 0; triangle_index < connected->triangles.count; triangle_index++)
	{
		connected_triangle *triangle = connected->triangles.get_element(triangle_index);
		connected_material *material = connected->materials.get_element(triangle->material_index);

		if (TEST_FLAG(material->flags, _connected_material_render_bit) && triangle->section_index >= 0 && triangle->section_index < clusters.count)
		{
			connected_section *section = connected->sections.get_element(triangle->section_index);
			structure_builder_cluster *cluster = clusters.get_element(triangle->section_index);
			long subcluster_index = connected_triangle_subcluster_indices.element(triangle_index);

			match_assert(THIS_FILE, 643, cluster->subclusters.is_valid_index(subcluster_index));
			match_assert(THIS_FILE, 644, section->subsection_count == cluster->subclusters.count);
			match_assert(THIS_FILE, 645, (subcluster_index >= 0) && (subcluster_index < section->subsection_count));
			match_assert(THIS_FILE, 646, triangle->subsection_index == NONE);
			triangle->subsection_index = subcluster_index;
		}
	}

	SET_FLAG(status_flags, _structure_builder_status_divided_triangles_by_subsection_bit, true);
	connected->assert_geometry_is_valid();
	connected->assert_meta_info_is_valid();

	return true;
}

bool structure_builder::remap_connected_indices(array_template<long> const *point_remap_table, array_template<long> const *vertex_remap_table, array_template<long> const *edge_remap_table, array_template<long> const *triangle_remap_table)
{
	long triangle_index;

	match_assert(THIS_FILE, 685, TEST_FLAG(status_flags, _structure_builder_status_removed_original_portals_bit));

	if (TEST_FLAG(status_flags, _structure_builder_status_built_subclusters_bit))
	{
		if (triangle_remap_table)
		{
			array_template<long> new_triangle_subcluster_indices;
			long cluster_index;

			new_triangle_subcluster_indices.resize_fill(connected->triangles.count, NONE);

			for (cluster_index = 0; cluster_index < clusters.count; cluster_index++)
			{
				structure_builder_cluster *cluster = clusters.get_element(cluster_index);

				if (!cluster->degenerate)
				{
					long subcluster_index;

					for (subcluster_index = 0; subcluster_index < cluster->subclusters.count; subcluster_index++)
					{
						structure_builder_subcluster *subcluster = cluster->subclusters.get_element(subcluster_index);

						if (!subcluster->discarded)
						{
							long subcluster_triangle_index;

							for (subcluster_triangle_index = 0; subcluster_triangle_index < subcluster->triangle_designators.count; subcluster_triangle_index++)
							{
								long triangle_designator = subcluster->triangle_designators.element(subcluster_triangle_index);
								long triangle_index = SUBCLUSTER_TRIANGLE_DESIGNATOR_INDEX(triangle_designator);
								bool triangle_reversed = SUBCLUSTER_TRIANGLE_DESIGNATOR_REVERSED(triangle_designator);

								match_assert(THIS_FILE, 718, connected_triangle_subcluster_indices.element(triangle_index) == subcluster_index);

								triangle_index = triangle_remap_table->element(triangle_index);
								subcluster->triangle_designators.element(subcluster_triangle_index) = SUBCLUSTER_TRIANGLE_DESIGNATOR(triangle_index, triangle_reversed);
								new_triangle_subcluster_indices.element(triangle_index) = subcluster_index;

								match_assert(THIS_FILE, 728, connected->triangles.get_element(triangle_index)->section_index == cluster_index);
								match_assert(THIS_FILE, 729, connected->triangles.get_element(triangle_index)->subsection_index == subcluster_index);
							}
						}
					}
				}
			}

			connected_triangle_subcluster_indices.swap(&new_triangle_subcluster_indices);
		}
	}

	if (TEST_FLAG(status_flags, _structure_builder_status_built_render_bsp_bit))
	{
		if (triangle_remap_table)
		{
			long leaf_index;

			for (leaf_index = 0; leaf_index < leaves.count; leaf_index++)
			{
				structure_builder_leaf *leaf = leaves.get_element(leaf_index);
				long reference_index;

				for (reference_index = 0; reference_index < leaf->surface_references.count; reference_index++)
				{
					leaf_surface_reference *surface_reference = leaf->surface_references.get_element(reference_index);

					surface_reference->connected_triangle_index = triangle_remap_table->element(surface_reference->connected_triangle_index);
				}
			}
		}
	}

	original_triangle_indices.resize_fill(connected->triangles.count, NONE);
	for (triangle_index = 0; triangle_index < connected->triangles.count; triangle_index++)
	{
		original_triangle_indices.element(triangle_remap_table == NULL ? triangle_index : triangle_remap_table->element(triangle_index)) = triangle_index;
	}

	return true;
}

bool structure_builder::finalize_portals_and_clusters()
{
	match_assert(THIS_FILE, 786, !TEST_FLAG(status_flags, _structure_builder_status_final_portals_and_clusters_bit));

	clusters.resize_fill(valid_cluster_count, 0);
	portals.resize_fill(valid_portal_count, 0);
	SET_FLAG(status_flags, _structure_builder_status_final_portals_and_clusters_bit, true);

	return true;
}

void structure_builder::write_portals_and_clusters(structure_bsp *structure) const
{
	long cluster_index;
	long portal_index;
	long other_cluster_index;

	match_assert(THIS_FILE, 808, TEST_FLAG(status_flags, _structure_builder_status_final_portals_and_clusters_bit));

	tool_tag_block_resize(THIS_FILE, 810, &structure->clusters, clusters.count);
	tool_tag_block_resize(THIS_FILE, 811, &structure->cluster_portals, portals.count);
	tool_tag_data_resize(THIS_FILE, 812, &structure->cluster_data, clusters.count*BIT_VECTOR_SIZE_IN_BYTES(clusters.count));
	tool_tag_data_resize(THIS_FILE, 813, &structure->sound_cluster_data, structure_bsp_encoded_sound_data_row_offset(structure, clusters.count-1));
	tool_tag_block_resize(THIS_FILE, 814, &structure->leaf_map.leaves, 0);
	tool_tag_block_resize(THIS_FILE, 815, &structure->leaf_map.connections, 0);

	for (cluster_index = 0; cluster_index < clusters.count; cluster_index++)
	{
		structure_builder_cluster const *cluster = clusters.get_element(cluster_index);
		structure_cluster *tag_cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);
		long cluster_portal_index;

		match_assert(THIS_FILE, 827, !cluster->degenerate);

		tag_cluster->sky_index = (short)cluster->sky_index;
		tag_cluster->visible_sky_index = (short)cluster->sky_index;
		tag_cluster->fog_designator = NONE;
		tag_cluster->background_sound_palette_index = NONE;
		tag_cluster->sound_environment_palette_index = NONE;
		tag_cluster->weather_palette_index = NONE;
		tag_cluster->transitions_to_structure_bsp_index = NONE;
		tag_cluster->first_lens_flare_marker_index = NONE;
		tag_cluster->lens_flare_marker_count = 0;
		tag_cluster->first_runtime_decal_index = NONE;
		tag_cluster->runtime_decal_count = 0;

		tool_tag_block_resize(THIS_FILE, 850, &tag_cluster->portal_indices, cluster->portal_designators.count);
		for (cluster_portal_index = 0; cluster_portal_index < cluster->portal_designators.count; cluster_portal_index++)
		{
			long portal_index = PORTAL_DESIGNATOR_INDEX(cluster->portal_designators.element(cluster_portal_index));

			match_assert(THIS_FILE, 857, portals.is_valid_index(portal_index));
			*TAG_BLOCK_GET_ELEMENT(&tag_cluster->portal_indices, cluster_portal_index, short) = (short)portal_index;
		}
	}

	for (portal_index = 0; portal_index < valid_portal_count; portal_index++)
	{
		structure_builder_portal const *portal = portals.get_element(portal_index);
		cluster_portal *tag_portal = TAG_BLOCK_GET_ELEMENT(&structure->cluster_portals, portal_index, cluster_portal);
		bool reverse_vertices;
		long vertex_index;

		match_assert(THIS_FILE, 877, !portal->discarded && !portal->unconnected);
		match_assert(THIS_FILE, 878, clusters.is_valid_index(portal->cluster_indices[0]));
		match_assert(THIS_FILE, 879, clusters.is_valid_index(portal->cluster_indices[1]));

		if (PORTAL_PLANE_DESIGNATOR_REVERSED(portal->bsp_plane_designator))
		{
			tag_portal->cluster_indices[0] = portal->cluster_indices[1];
			tag_portal->cluster_indices[1] = portal->cluster_indices[0];
			reverse_vertices = true;
		}
		else
		{
			tag_portal->cluster_indices[0] = portal->cluster_indices[0];
			tag_portal->cluster_indices[1] = portal->cluster_indices[1];
			reverse_vertices = false;
		}

		tag_portal->plane_index = PORTAL_PLANE_DESIGNATOR_INDEX(portal->bsp_plane_designator);
		tag_portal->centroid = portal->centroid;
		tag_portal->bounding_radius = portal->bounding_radius;
		tag_portal->flags = portal->flags;

		tool_tag_block_resize(THIS_FILE, 904, &tag_portal->vertices, portal->vertices.count);
		for (vertex_index = 0; vertex_index < portal->vertices.count; vertex_index++)
		{
			long tag_vertex_index = reverse_vertices ? portal->vertices.count - vertex_index - 1 : vertex_index;

			*TAG_BLOCK_GET_ELEMENT(&tag_portal->vertices, tag_vertex_index, real_point3d) = portal->vertices.element(vertex_index);
		}
	}

	for (cluster_index = 0; cluster_index < clusters.count; cluster_index++)
	{
		unsigned long *cluster_pvs = structure_bsp_get_cluster_pvs(structure, (short)cluster_index);

		csmemset(cluster_pvs, NONE, BIT_VECTOR_SIZE_IN_BYTES(clusters.count));
	}

	for (cluster_index = 0; cluster_index < clusters.count; cluster_index++)
	{
		for (other_cluster_index = cluster_index + 1; other_cluster_index < clusters.count; other_cluster_index++)
		{
			*structure_bsp_get_cluster_encoded_sound_data(structure, (short)cluster_index, (short)other_cluster_index) = 0;
		}
	}

	if (TEST_FLAG(parameter_flags, _structure_builder_parameter_write_leaf_map_bit))
	{
		tool_duplicate_recursive_tag_block_elements(THIS_FILE, 946, &leaf_map.leaves, &structure->leaf_map.leaves);
		tool_duplicate_recursive_tag_block_elements(THIS_FILE, 947, &leaf_map.connections, &structure->leaf_map.connections);
	}
}

void structure_builder::write_render_bsp(structure_bsp *structure) const
{
	long leaf_index;

	match_assert(THIS_FILE, 957, structure);

	structure->world_bounds = world_bounds;
	tool_tag_block_resize(THIS_FILE, 965, &structure->leaves, leaves.count);
	for (leaf_index = 0; leaf_index < leaves.count; leaf_index++)
	{
		structure_builder_leaf const *leaf = leaves.get_element(leaf_index);
		structure_leaf *tag_leaf = TAG_BLOCK_GET_ELEMENT(&structure->leaves, leaf_index, structure_leaf);

		tag_leaf->cluster_index = (short)leaf->cluster_index;
	}
}

bool structure_builder::build_structure_markers()
{
	long marker_index;

	markers.resize_fill(connected->markers.count, 0);

	progress_new("building structure markers");
	for (marker_index = 0; marker_index < markers.count; marker_index++)
	{
		structure_marker *marker = markers.get_element(marker_index);
		connected_marker const *source_marker = connected->markers.get_element(marker_index);

		progress_update(marker_index, markers.count);
		csstrnzcpy(marker->name, source_marker->name, sizeof(marker->name));
		marker->rotation = source_marker->orientation.rotation;
		marker->position = source_marker->orientation.translation;
	}
	progress_done();

	return true;
}

bool structure_builder::build_environment_objects()
{
	bool path_errors = false;
	long environment_object_index;
	long palette_index;

	environment_objects.resize_fill(connected->environment_objects.count, 0);

	progress_new("building environment objects");
	for (environment_object_index = 0; environment_object_index < environment_objects.count; environment_object_index++)
	{
		structure_environment_object *object = environment_objects.get_element(environment_object_index);
		connected_environment_object const *source_object = connected->environment_objects.get_element(environment_object_index);

		progress_update(environment_object_index, environment_objects.count);
		csstrnzcpy(object->name, source_object->name, sizeof(object->name));
		object->rotation = source_object->orientation.rotation;
		object->position = source_object->orientation.translation;
		object->palette_index = (short)source_object->xref_path_index;
		object->unique_id = source_object->unique_identifier;
	}
	progress_done();

	environment_object_palette.resize_fill(connected->environment_object_palette.count, 0);

	progress_new("finding environment object models");
	for (palette_index = 0; palette_index < environment_object_palette.count; palette_index++)
	{
		temporary_environment_object_palette_entry *entry = environment_object_palette.get_element(palette_index);
		connected_environment_object_palette_entry const *source_entry = connected->environment_object_palette.get_element(palette_index);
		char const *path = strstr(source_entry->name, data_directory_name);
		bool valid = false;

		progress_update(palette_index, environment_object_palette.count);

		if (path)
		{
			char const *render_directory = NULL;
			char const *next_render_directory;

			path += sizeof(data_directory_name) - 1;
			next_render_directory = strstr(path, render_directory_name);

			while (next_render_directory)
			{
				render_directory = next_render_directory;
				next_render_directory = strstr(render_directory + 1, render_directory_name);
			}

			if (render_directory)
			{
				char const *filename = tag_name_strip_path(path);
				char const *extension = strrchr(filename, '.');

				if (filename && extension)
				{
					long directory_length = render_directory - path;
					long filename_length = extension - filename;

					if (directory_length + filename_length + 1 <= MAXIMUM_FILENAME_LENGTH)
					{
						strncpy(entry->name, path, directory_length);
						entry->name[directory_length] = '\\';
						csstrnzcpy(entry->name + directory_length + 1, filename, filename_length + 1);
						valid = true;
					}
				}
			}
		}

		if (!valid)
		{
			error(_error_silent, "### ERROR cannot generate a path from xref'd filename '%s'", source_entry->name);
			path_errors = true;
		}
	}
	progress_done();

	if (path_errors)
	{
		error(_error_silent, "### some environment objects could not find paths correctly!");
		error(_error_silent, "### make sure all .max files reside in the data\\ directory, and inside a \\render subdirectory for each object");
		error(_error_silent, "### example: c:\\halo2\\data\\scenarios\\objects\\forerunner\\door2\\render\\door2.max");
	}

	return true;
}

void structure_builder::write_structure_markers(structure_bsp *structure) const
{
	long marker_index;
	long marker_count = markers.count;

	tool_tag_block_resize(THIS_FILE, 1182, &structure->markers, markers.count);
	for (marker_index = 0; marker_index < marker_count; marker_index++)
	{
		structure_marker *tag_marker = TAG_BLOCK_GET_ELEMENT(&structure->markers, marker_index, structure_marker);
		structure_marker const *marker = markers.get_element(marker_index);

		*tag_marker = *marker;
	}
}

void structure_builder::write_environment_objects(structure_bsp *structure) const
{
	long palette_index;
	long palette_count = environment_object_palette.count;

	tool_tag_block_resize(THIS_FILE, 1200, &structure->environment_object_palette, environment_object_palette.count);
	for (palette_index = 0; palette_index < palette_count; palette_index++)
	{
		structure_environment_object_palette_entry *tag_entry = TAG_BLOCK_GET_ELEMENT(&structure->environment_object_palette, palette_index, structure_environment_object_palette_entry);
		temporary_environment_object_palette_entry const *entry = environment_object_palette.get_element(palette_index);

		tag_reference_set(&tag_entry->definition, SCENERY_DEFINITION_TAG, entry->name);
		tag_reference_set(&tag_entry->model, RENDER_MODEL_DEFINITION_TAG, entry->name);
	}

	long environment_object_index;
	long environment_object_count = environment_objects.count;

	tool_tag_block_resize(THIS_FILE, 1217, &structure->environment_objects, environment_objects.count);
	for (environment_object_index = 0; environment_object_index < environment_object_count; environment_object_index++)
	{
		structure_environment_object *tag_object = TAG_BLOCK_GET_ELEMENT(&structure->environment_objects, environment_object_index, structure_environment_object);
		structure_environment_object const *object = environment_objects.get_element(environment_object_index);

		*tag_object = *object;
	}
}

void structure_builder::assert_portals_valid() const
{
}

void structure_builder::assert_leaf_portal_connections_valid() const
{
}

void structure_builder::assert_clusters_valid() const
{
}

void structure_builder::assert_render_bsp_valid(bool finished) const
{
}

void structure_builder::assert_subclusters_valid() const
{
}
