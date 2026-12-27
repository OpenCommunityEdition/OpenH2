/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "errors/error_geometry_old.h"
#include "errors/error_report.h"
#include "math/real_math.h"
#include "objects/object_types.h"
#include "memory/array.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tag_files/tag_import_definitions.h"
#include "tool/bulk_import/bulk_import.h"
#include "tool/geometry/collision_geometry/build_breakable_surface_mopp.h"
#include "tool/geometry/collision_geometry/collision_geometry.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"
#include "tool/geometry/connected_geometry/connected_geometry_serialize.h"
#include "tool/geometry/import_structure.h"
#include "tool/geometry/intermediate_geometry/intermediate_geometry.h"
#include "tool/geometry/import_collision_model.h"
#include "tool/geometry/import_physics_model.h"
#include "tool/geometry/import_render_model.h"
#include "tool/geometry/intermediate_scene/intermediate_scene.h"
#include "tool/geometry/monitor_geometry_changes.h"
#include "tool/geometry/render_geometry/render_geometry.h"
#include "tool/geometry/structure_geometry/build_fog.h"
#include "tool/geometry/structure_geometry/build_new_audibility.h"
#include "tool/geometry/structure_geometry/build_pvs.h"
#include "tool/geometry/structure_geometry/structure_builder.h"
#include "tool/geometry/structure_geometry/structure_scene.h"
#include "tool/tool.h"

#include <stdio.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE ".\\geometry\\import_structure.cpp"

enum
{
	_import_structure_verbose_bit = 0,
	_import_structure_leaf_map_bit,
	_import_structure_compatible_bit,
	_import_structure_plane_debug_generate_bit,
	_import_structure_plane_debug_bit,
	_import_structure_from_ass_bit,
	_import_structure_without_objects_bit = 7,
	_import_structure_geometry_bit,
	_import_structure_keep_old_structure_bit,
	_import_structure_visibility_bit,
	_import_structure_do_not_save_bit,

	k_import_structure_default_flags = FLAG(_import_structure_geometry_bit) | FLAG(_import_structure_visibility_bit)
};

/* ---------- prototypes */

void import_structure(char **arguments, unsigned long flags);
static void import_structure_from_file_with_command(char **arguments, void (*command)(char **arguments), char const *desired_extension);
bool import_structure_from_file(long tag_index, char const *directory_name, scenario const *scenario, s_file_reference *file, unsigned long flags);
static bool link_structure_bsp_to_scenario(char const *structure_bsp_name, char const *scenario_name);

/* ---------- code */

void import_structure(char **arguments)
{
	import_structure(arguments, k_import_structure_default_flags);
}

void import_structure_verbose(char **arguments)
{
	import_structure(arguments, k_import_structure_default_flags | FLAG(_import_structure_verbose_bit) | FLAG(_import_structure_leaf_map_bit));
}

void import_structure_compatible(char **arguments)
{
	import_structure(arguments, k_import_structure_default_flags | FLAG(_import_structure_compatible_bit));
}

void structure_new(char **arguments)
{
	import_structure(arguments, k_import_structure_default_flags | FLAG(_import_structure_from_ass_bit));
}

void structure_verbose_new(char **arguments)
{
	import_structure(arguments, k_import_structure_default_flags | FLAG(_import_structure_verbose_bit) | FLAG(_import_structure_leaf_map_bit) | FLAG(_import_structure_from_ass_bit));
}

void structure_plane_debug_generate(char **arguments)
{
	import_structure(arguments, FLAG(_import_structure_verbose_bit) | FLAG(_import_structure_plane_debug_generate_bit) | FLAG(_import_structure_from_ass_bit) | FLAG(_import_structure_geometry_bit) | FLAG(_import_structure_do_not_save_bit));
}

void structure_plane_debug(char **arguments)
{
	import_structure(arguments, FLAG(_import_structure_verbose_bit) | FLAG(_import_structure_plane_debug_bit) | FLAG(_import_structure_from_ass_bit) | FLAG(_import_structure_geometry_bit) | FLAG(_import_structure_keep_old_structure_bit));
}

void structure_new_from_ass(char **arguments)
{
	import_structure_from_file_with_command(arguments, structure_new, "ass");
}

void structure_new_verbose_from_ass(char **arguments)
{
	import_structure_from_file_with_command(arguments, structure_verbose_new, "ass");
}

void import_structure_from_jms(char **arguments)
{
	import_structure_from_file_with_command(arguments, import_structure, "jms");
}

void import_structure_verbose_from_jms(char **arguments)
{
	import_structure_from_file_with_command(arguments, import_structure_verbose, "jms");
}

void import_structure_compatible_from_jms(char **arguments)
{
	import_structure_from_file_with_command(arguments, import_structure_compatible, "jms");
}

static void import_structure_from_file_with_command(char **arguments, void (*command)(char **arguments), char const *desired_extension)
{
	s_file_reference file;
	char extension[256];
	char parent_directory_name[256];

	file_reference_create_from_path(&file, arguments[0], false);
	file_reference_get_name(&file, FLAG(_name_extension_bit), extension);
	file_reference_get_name(&file, FLAG(_name_parent_directory_bit), parent_directory_name);

	if (!csstricmp(parent_directory_name, "structure") && !csstricmp(extension, desired_extension))
	{
		char directory_name[256];
		char name[256];
		char *command_arguments[2];
		char *separator;

		file_reference_get_name(&file, FLAG(_name_directory_bit), directory_name);
		separator = strrchr(directory_name, '\\');
		if (separator)
		{
			*separator = 0;
		}
		else
		{
			directory_name[0] = 0;
		}

		file_reference_get_name(&file, FLAG(_name_filename_bit), name);
		command_arguments[0] = directory_name;
		command_arguments[1] = name;
		command(command_arguments);
	}
}

void import_structure(char **arguments, unsigned long flags)
{
	s_file_reference data_reference;
	char tag_path[256];
	char scenario_tag_name[256];

	if (tool_build_paths(arguments[0], "structure", &data_reference, tag_path, scenario_tag_name))
	{
		unsigned long start_time = system_milliseconds();
		bool exists = true;
		scenario const *scenario = NULL;
		long scenario_index = tag_load(SCENARIO_GROUP_TAG, scenario_tag_name, 7);
		char tag_name[256];
		long tag_index;

		scenario = scenario_index == NONE ? NULL : (::scenario const *)tag_get(SCENARIO_GROUP_TAG, scenario_index);

		csnzprintf(tag_name, sizeof(tag_name), "%s\\%s", tag_path, arguments[1]);
		tag_index = tag_load(STRUCTURE_BSP_TAG, tag_name, 7);
		if (tag_index == NONE)
		{
			exists = false;
			tag_index = tag_new(STRUCTURE_BSP_TAG, tag_name);
		}

		if (tool_can_save_tag(tag_index, false))
		{
			structure_bsp *structure = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, tag_index);
			s_file_reference file;
			char name[256];

			csnzprintf(name, sizeof(name), TEST_FLAG(flags, _import_structure_from_ass_bit) ? "%s.ass" : "%s.jms", arguments[1]);
			file_reference_copy(&file, &data_reference);
			file_reference_set_name(&file, name);

			if (!exists ||
				(tag_import_check_previous_version(&structure->import_info) && tool_import_file_needed(&structure->import_info, &file)))
			{
				bool success = true;

				if (TEST_FLAG(flags, _import_structure_geometry_bit) || !exists)
				{
					error_geometry_set_name(arguments[1]);

					if (exists)
					{
						if (!TEST_FLAG(flags, _import_structure_keep_old_structure_bit))
						{
							tag_block_delete_all_elements(&structure->import_info);
							tag_block_delete_all_elements(&structure->collision_materials);
							tag_block_delete_all_elements(&structure->collision_bsp);
							tag_block_delete_all_elements(&structure->cluster_portals);
							tag_block_delete_all_elements(&structure->nodes);
							tag_block_delete_all_elements(&structure->leaves);
							tag_block_delete_all_elements(&structure->surface_references);
							tool_tag_data_resize(THIS_FILE, 782, &structure->cluster_pvs_data, 0);
							tag_block_delete_all_elements(&structure->cluster_portals);
							tag_block_delete_all_elements(&structure->clusters);
							tag_block_delete_all_elements(&structure->materials);
							tag_block_delete_all_elements(&structure->conveyor_surfaces);
							tag_block_delete_all_elements(&structure->breakable_surfaces);
							tag_block_delete_all_elements(&structure->fog_planes);
							tag_block_delete_all_elements(&structure->weather_polyhedra);
							tag_block_delete_all_elements(&structure->pathfinding_data);
							tag_block_delete_all_elements(&structure->pathfinding_edges);
							tool_tag_data_resize(THIS_FILE, 793, &structure->sound_cluster_data, 0);
							tag_block_delete_all_elements(&structure->markers);
							tag_block_delete_all_elements(&structure->runtime_decals);
							tag_block_delete_all_elements(&structure->environment_object_palette);
							tag_block_delete_all_elements(&structure->environment_objects);
							tag_block_delete_all_elements(&structure->lightmaps);
							tag_block_delete_all_elements(&structure->leaf_map.leaves);
							tag_block_delete_all_elements(&structure->leaf_map.connections);
							tag_block_delete_all_elements(&structure->precomputed_lighting);
							tag_block_delete_all_elements(&structure->instanced_geometry_definitions);
							tag_block_delete_all_elements(&structure->instanced_geometry_instances);
							tag_block_delete_all_elements(&structure->debug_info);
						}

						tag_block_delete_all_elements(&structure->errors);
					}

					success = import_structure_from_file(tag_index, tag_path, scenario, &file, flags);
					if (success)
					{
						unsigned long elapsed_time = system_milliseconds() - start_time;

						printf("\n=== imported structure '%s' in %dm %02d.%03dsec\n",
							tag_name,
							elapsed_time / 60000,
							(elapsed_time / 1000) % 60,
							elapsed_time % 1000);
					}
					else if (!TEST_FLAG(flags, _import_structure_plane_debug_generate_bit) && !TEST_FLAG(flags, _import_structure_plane_debug_bit))
					{
						error(_error_silent, "### ERROR structure import pipeline failed for %s", tag_name);
					}
					else
					{
						success = true;
					}
				}

				if (success && TEST_FLAG(flags, _import_structure_visibility_bit))
				{
					long sky_index = NONE;

					if (scenario)
					{
						for (long index = 0; index < scenario->structure_bsp_references.count; index++)
						{
							scenario_structure_bsp_reference *reference = TAG_BLOCK_GET_ELEMENT(&scenario->structure_bsp_references, index, scenario_structure_bsp_reference);

							if (!strcmp(reference->structure_bsp.name, tag_name))
							{
								sky_index = reference->default_sky_index;
								break;
							}
						}
					}

					success = build_pvs(structure) &&
						build_sky_visibility(structure, sky_index) &&
						build_fog_for_clusters(structure, scenario, NULL) &&
						build_new_audibility(structure) &&
						build_breakable_surface_mopps(tag_index);
					if (success)
					{
						printf("=== built visibility for structure '%s'\n", tag_name);
					}
					else
					{
						error(_error_silent, "### ERROR structure visibility building failed for %s", tag_name);
					}
				}

				if (success && !TEST_FLAG(flags, _import_structure_do_not_save_bit))
				{
					printf("=== saving imported structure %s\n", tag_name);
					tag_save(tag_index);
					link_structure_bsp_to_scenario(tag_name, scenario_tag_name);
				}
			}
		}
		else if (exists)
		{
			error(_error_silent, "### ERROR unable to save structure %s, maybe you need to check it out", tag_name);
		}
		else
		{
			error(_error_silent, "### ERROR unable to create new structure %s", tag_name);
		}

		if (tag_index != NONE)
		{
			tag_unload(tag_index);
		}
	}
	else
	{
		error(_error_silent, "### ERROR unable to find 'structure' data directory for '%s'", arguments[0]);
	}
}

bool import_structure_from_file(long tag_index, char const *directory_name, scenario const *scenario, s_file_reference *file, unsigned long flags)
{
	bool success = true;
	bool write_errors = false;
	bool verbose = TEST_FLAG(flags, _import_structure_verbose_bit);
	bool write_leaf_map = TEST_FLAG(flags, _import_structure_leaf_map_bit);
	bool compatible = TEST_FLAG(flags, _import_structure_compatible_bit);
	bool from_ass = TEST_FLAG(flags, _import_structure_from_ass_bit);
	bool plane_debug = TEST_FLAG(flags, _import_structure_plane_debug_bit);
	bool plane_debug_generate = TEST_FLAG(flags, _import_structure_plane_debug_generate_bit);
	structure_bsp *structure = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, tag_index);
	structure_scene structure_scene;
	error_report_state error_state(verbose);
	connected_geometry structure_connected_geometry;
	collision_geometry structure_collision_geometry;
	render_geometry structure_render_geometry;
	structure_builder builder;
	char filename[256];

	tool_progress_set_persistent(verbose);

	file_reference_get_name(file, FLAG(_name_filename_bit) | FLAG(_name_extension_bit), filename);
	printf("--- %s\nprocessing environment geometry...\n", filename);

	structure_connected_geometry.setup(tag_get_name(tag_index), directory_name, global_identity_orientation, &error_state, (verbose ? FLAG(_connected_geometry_parameter_verbose_bit) : 0) |
		FLAG(_connected_geometry_parameter_ignore_regions_bit) |
		FLAG(_connected_geometry_parameter_ignore_LODs_bit) |
		FLAG(_connected_geometry_parameter_separate_transparent_materials_by_plane_bit));
	structure_collision_geometry.setup(&structure_connected_geometry, NONE, &error_state, verbose ? FLAG(_collision_geometry_verbose_bit) : 0);
	structure_render_geometry.setup(&structure_connected_geometry, &builder, NULL, NULL, &error_state);
	builder.setup(&structure_connected_geometry, &structure_collision_geometry, &error_state, (verbose ? FLAG(_structure_builder_parameter_verbose_bit) : 0) |
		(write_leaf_map ? FLAG(_structure_builder_parameter_write_leaf_map_bit) : 0));

	if (plane_debug)
	{
		success = false;
	}

	if (success)
	{
		success = tag_import_begin(&structure->import_info) && tag_import_add_file(&structure->import_info, file);
	}

	if (success)
	{
		intermediate_geometry structure_intermediate_geometry(&error_state, 0);
		connected_geometry_load_parameters parameters;

		csmemset(&parameters, 0, sizeof(parameters));
		parameters.forced_geometry_classification = 0;
		parameters.flags = FLAG(_connected_geometry_load_collision_bit) |
			FLAG(_connected_geometry_load_shaders_bit) |
			FLAG(_connected_geometry_load_environment_shaders_bit) |
			FLAG(_connected_geometry_load_shaders_using_collections_bit) |
			(compatible ? FLAG(_connected_geometry_load_legacy_shader_names_bit) : 0);

		if (from_ass)
		{
			intermediate_scene structure_intermediate_scene;

			success = success && structure_intermediate_scene.parse(file);
			structure_intermediate_scene.remove_scales();
			success = success && structure_scene.build(&structure_intermediate_scene, &structure_intermediate_geometry, &error_state);
		}
		else
		{
			success = success && structure_intermediate_geometry.parse_jms(file);
			if (success && verbose)
			{
				printf("=== successfully loaded JMS file '%s':\n", filename);
				printf("    %d triangles and %d vertices\n\n", structure_intermediate_geometry.triangles.count, structure_intermediate_geometry.vertices.count);
			}
		}

		success = success && structure_connected_geometry.add_intermediate_geometry(&structure_intermediate_geometry, &parameters);
	}

	success = success && structure_connected_geometry.build();

	if (success)
	{
		connected_geometry_process_parameters parameters;

		csmemset(&parameters, 0, sizeof(parameters));
		parameters.flags = FLAG(_connected_geometry_process_weld_points_bit) |
			FLAG(_connected_geometry_process_weld_vertices_bit) |
			FLAG(_connected_geometry_process_build_tangent_space_bit) |
			FLAG(_connected_geometry_process_build_edges_bit) |
			FLAG(_connected_geometry_process_remove_seam_sealers_bit) |
			FLAG(_connected_geometry_process_remove_degenerate_triangles_bit) |
			FLAG(_connected_geometry_process_build_breakable_surfaces_bit) |
			FLAG(_connected_geometry_process_compute_world_bounds_bit) |
			FLAG(_connected_geometry_process_remove_duplicate_markers_bit);
		parameters.point_precise_position_tolerance = 1.0f / 2048.0f;
		parameters.point_coarse_position_tolerance = 1.0f / 256.0f;
		parameters.point_node_weight_tolerance = 0.0f;
		parameters.vertex_texcoord_tolerances[0] = 1.0f / 1024.0f;
		parameters.vertex_texcoord_tolerances[1] = 1.0f / 1024.0f;
		parameters.vertex_normal_tolerance = 1.0f;
		parameters.triangle_tangent_space_tolerance = 60.0f;
		parameters.vertex_tangent_space_tolerance = 60.0f;

		success = success && structure_connected_geometry.process(&parameters);
	}

	if ((plane_debug || success) && (plane_debug || plane_debug_generate))
	{
		s_file_reference geometry_file;

		file_reference_create_from_path(&geometry_file, "plane_debug_geometry.txt", false);

		{
			c_connected_geometry_serializer serializer(&structure_connected_geometry, &geometry_file, plane_debug_generate);

			success = serializer.serialize();
			if (!success)
			{
				error(_error_silent, "### ERROR unable to %s connected geometry %s plane-debug file for %s",
					plane_debug_generate ? "write" : "read",
					plane_debug_generate ? "to" : "from",
					directory_name);
			}
		}

		/* the file is all that is wanted */
		if (plane_debug_generate)
		{
			success = false;
		}
	}

	if (success)
	{
		connected_geometry_process_parameters parameters;

		csmemset(&parameters, 0, sizeof(parameters));
		parameters.flags = FLAG(_connected_geometry_process_build_planes_bit);
		parameters.plane_builder_flags = 3;
		parameters.tiny_geometry_size = 1.0f / 64.0f;
		parameters.tiny_add_point_distance_tolerance = 1.0f / 512.0f;
		parameters.tiny_move_point_distance_tolerance = 1.0f / 256.0f;
		parameters.large_geometry_size = 1.0f / 4.0f;
		parameters.large_add_point_distance_tolerance = 1.0f / 128.0f;
		parameters.large_move_point_distance_tolerance = 1.0f / 32.0f;
		parameters.add_triangle_normal_angle_tolerance = 4.0f;
		parameters.merge_plane_normal_angle_tolerance = 6.0f;
		parameters.merge_plane_tolerance_scale = 1.0f;
		parameters.node_weight_epsilon = 1.0f / 64.0f;

		success = success && structure_connected_geometry.process(&parameters);
	}

	if (success)
	{
		connected_geometry_process_parameters parameters;

		csmemset(&parameters, 0, sizeof(parameters));
		parameters.flags = FLAG(_connected_geometry_process_build_conveyor_surfaces_bit) |
			FLAG(_connected_geometry_process_compute_world_bounds_bit);

		success = success && structure_connected_geometry.process(&parameters);
	}

	if (success && plane_debug)
	{
		write_errors = true;
		success = false;
	}

	success = success &&
		structure_collision_geometry.build_bsp3d() &&
		builder.build_portals_and_clusters() &&
		builder.sort_bsp() &&
		structure_collision_geometry.build_collision_geometry() &&
		structure_collision_geometry.reduce_collision_geometry() &&
		structure_collision_geometry.build_collision_bsp() &&
		structure_collision_geometry.valid_for_tag();

	structure_collision_geometry.surface_to_connected_triangle_designators.clear();

	success = success &&
		builder.divide_geometry_by_clusters() &&
		builder.chop_triangles() &&
		builder.build_render_bsp() &&
		builder.compute_cluster_properties() &&
		builder.build_subclusters() &&
		builder.divide_geometry_by_subclusters();

	{
		array_template<long> point_map;
		array_template<long> vertex_map;
		array_template<long> edge_map;
		array_template<long> triangle_map;

		success = success &&
			structure_connected_geometry.create_rendered_sky_geometry(builder.sky_section_index) &&
			structure_connected_geometry.organize(FLAG(_connected_geometry_organize_sort_by_section_bit) | FLAG(_connected_geometry_organize_separate_vertices_by_section_bit) | FLAG(_connected_geometry_organize_separate_vertices_by_material_bit), &point_map, &vertex_map, &edge_map, &triangle_map) &&
			remap_connected_indices(&builder.clusters, &builder.connected_triangle_subcluster_indices, &builder.leaves, &builder.original_triangle_indices, builder.connected, &point_map, &vertex_map, &edge_map, &triangle_map, builder.status_flags);
	}

	success = success &&
		structure_render_geometry.process(STRUCTURE_BSP_TAG, false, false, true, 1) &&
		builder.build_structure_markers() &&
		(TEST_FLAG(flags, _import_structure_without_objects_bit) ||
			(builder.build_environment_objects() &&
			builder.build_instanced_geometries(tag_index, &structure_scene, &structure_render_geometry, compatible))) &&
		builder.build_weather_polyhedra();

	if (success)
	{
		long index;

		{
			array_template<long> material_remap_table;
			array_template<long> render_triangle_indices;

			builder.write_collision_materials(&structure_connected_geometry, &material_remap_table, structure);
			builder.write_collision_bsp(&structure_collision_geometry, &material_remap_table, structure);
			builder.write_portals_and_clusters(structure);
			builder.write_render_bsp(structure);
			builder.write_structure_sky_owner_clusters(structure);
			builder.write_structure_markers(structure);
			builder.write_environment_objects(structure);
			structure_render_geometry.write_to_structure_tag(structure);
			builder.write_instance_clusters(structure);
			builder.write_weather_polyhedra(structure);
		}

		structure->import_info_checksum = tag_import_build_checksum(TAG_BLOCK_GET_ELEMENT(&structure->import_info, 0, tag_import_info));
		for (index = 0; index < structure->clusters.count; index++)
		{
			structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, index, structure_cluster);

			cluster->checksum_from_structure = structure->import_info_checksum;
		}

		if (!TEST_FLAG(flags, _import_structure_without_objects_bit))
		{
			for (index = 0; index < structure->environment_objects.count; index++)
			{
				structure_environment_object *environment_object = TAG_BLOCK_GET_ELEMENT(&structure->environment_objects, index, structure_environment_object);
				structure_environment_object_palette_entry *palette_entry = TAG_BLOCK_GET_ELEMENT(&structure->environment_object_palette, environment_object->palette_index, structure_environment_object_palette_entry);
				long object_type = object_type_from_group_tag(environment_object->exported_object_type);

				if (object_type == NONE)
				{
					object_type = object_type_search_from_name(palette_entry->definition.name);
				}

				palette_entry->runtime_object_type_flags |= FLAG(object_type);
			}

			for (index = 0; index < structure->environment_object_palette.count; index++)
			{
				structure_environment_object_palette_entry *palette_entry = TAG_BLOCK_GET_ELEMENT(&structure->environment_object_palette, index, structure_environment_object_palette_entry);

				bulk_import_object(palette_entry->definition.name, palette_entry->runtime_object_type_flags);
			}
		}
	}

	success = success && build_fog(structure, scenario, &builder, &structure_connected_geometry, &error_state);

	{
		char vrml_name[256];

		csstrnzcpy(vrml_name, tag_name_strip_path(directory_name), sizeof(vrml_name));
		error_state.write_to_vrml_file(vrml_name);
	}

	if (success || write_errors)
	{
		error_state.write_to_tag(false, &structure->errors);
	}

	if (success)
	{
		connected_geometry_summary connected_summary;
		collision_geometry_summary collision_summary;
		structure_builder_summary builder_summary;

		structure_connected_geometry.report_summary(&connected_summary);
		structure_collision_geometry.report_summary(&collision_summary);
		builder.report_summary(&builder_summary);

		printf("\n=== writing out structure '%s':\n", tag_get_name(tag_index));
		printf("    %d materials and %d markers,\n", connected_summary.material_count, connected_summary.marker_count);
		printf("    %d vertices, %d points and %d triangles.\n", connected_summary.vertex_count, connected_summary.point_count, connected_summary.triangle_count);
		printf("    collision bsp:\n");
		printf("        %d planes, %d nodes and %d leaves,\n", collision_summary.plane_count, collision_summary.bsp3d_node_count, collision_summary.leaf_count);
		printf("        %d surfaces, %d edges and %d vertices.\n", collision_summary.surface_count, collision_summary.edge_count, collision_summary.vertex_count);
		printf("    structure:\n");
		printf("        %d portals, %d clusters and %d subclusters.\n", builder_summary.portal_count, builder_summary.cluster_count, builder_summary.subcluster_count);
		printf("        %d environment objects of %d distinct types.\n", builder_summary.environment_object_count, builder_summary.environment_object_palette_count);

		tag_import_end(&structure->import_info);
	}

	return success;
}

bool remap_connected_indices(array_template<structure_builder_cluster> *clusters, array_template<long> *connected_triangle_subcluster_indices, array_template<structure_builder_leaf> *leaves, array_template<long> *original_triangle_indices, connected_geometry *connected, array_template<long> const *point_remap_table, array_template<long> const *vertex_remap_table, array_template<long> const *edge_remap_table, array_template<long> const *triangle_remap_table, unsigned long status_flags)
{
	if (TEST_FLAG(status_flags, _structure_builder_status_built_subclusters_bit) && triangle_remap_table)
	{
		array_template<long> new_connected_triangle_subcluster_indices;

		new_connected_triangle_subcluster_indices.resize_fill(connected->triangles.count, NONE);

		for (long cluster_index = 0; cluster_index < clusters->count; cluster_index++)
		{
			structure_builder_cluster *cluster = clusters->get_element(cluster_index);

			if (!cluster->degenerate)
			{
				for (long subcluster_index = 0; subcluster_index < cluster->subclusters.count; subcluster_index++)
				{
					structure_builder_subcluster *subcluster = cluster->subclusters.get_element(subcluster_index);

					if (!subcluster->discarded)
					{
						for (long index = 0; index < subcluster->triangle_designators.count; index++)
						{
							long designator = subcluster->triangle_designators.element(index);
							long triangle_index = designator & 0x7FFFFFFF;
							bool back = SUBCLUSTER_TRIANGLE_DESIGNATOR_REVERSED(designator);

							match_assert(THIS_FILE, 570, connected_triangle_subcluster_indices->element(triangle_index) == subcluster_index);

							triangle_index = triangle_remap_table->element(triangle_index);
							subcluster->triangle_designators.element(index) = (triangle_index & 0x7FFFFFFF) | (back ? 0x80000000 : 0);
							new_connected_triangle_subcluster_indices.element(triangle_index) = subcluster_index;

							match_assert(THIS_FILE, 580, connected->triangles.get_element(triangle_index)->section_index == cluster_index);
							match_assert(THIS_FILE, 581, connected->triangles.get_element(triangle_index)->subsection_index == subcluster_index);
						}
					}
				}
			}
		}

		connected_triangle_subcluster_indices->swap(&new_connected_triangle_subcluster_indices);
	}

	if (leaves && TEST_FLAG(status_flags, _structure_builder_status_built_render_bsp_bit) && triangle_remap_table)
	{
		for (long leaf_index = 0; leaf_index < leaves->count; leaf_index++)
		{
			structure_builder_leaf *leaf = leaves->get_element(leaf_index);

			for (long index = 0; index < leaf->surface_references.count; index++)
			{
				leaf_surface_reference *reference = leaf->surface_references.get_element(index);

				reference->connected_triangle_index = triangle_remap_table->element(reference->connected_triangle_index);
			}
		}
	}

	if (original_triangle_indices)
	{
		original_triangle_indices->resize_fill(connected->triangles.count, NONE);

		for (long triangle_index = 0; triangle_index < connected->triangles.count; triangle_index++)
		{
			original_triangle_indices->element(!triangle_remap_table ? triangle_index : triangle_remap_table->element(triangle_index)) = triangle_index;
		}
	}

	return true;
}

void import_structure_overwrite(char **arguments)
{
	match_vassert(THIS_FILE, 1044, false, "this command is only supported in the symbols build");
}

static bool link_structure_bsp_to_scenario(char const *structure_bsp_name, char const *scenario_name)
{
	bool created = false;
	long reference_index = NONE;
	long scenario_index = tag_load(SCENARIO_GROUP_TAG, scenario_name, 7);

	if (scenario_index == NONE)
	{
		scenario_index = tag_new(SCENARIO_GROUP_TAG, scenario_name);
		if (scenario_index != NONE)
		{
			created = true;
		}
		else
		{
			error(_error_silent, "### ERROR couldn't create new scenario tag '%s'.\n", scenario_name);
		}
	}
	else
	{
		scenario *scenario = (::scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index);
		char const *name = tag_name_strip_path(structure_bsp_name);

		for (long index = 0; index < scenario->structure_bsp_references.count; index++)
		{
			scenario_structure_bsp_reference *reference = TAG_BLOCK_GET_ELEMENT(&scenario->structure_bsp_references, index, scenario_structure_bsp_reference);

			if (strstr(reference->structure_bsp.name, name))
			{
				reference_index = index;
				break;
			}
		}
	}

	if (scenario_index != NONE && reference_index == NONE)
	{
		scenario *scenario = (::scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index);

		reference_index = tag_block_add_element(&scenario->structure_bsp_references);
		if (reference_index != NONE)
		{
			tag_reference_set(&TAG_BLOCK_GET_ELEMENT(&scenario->structure_bsp_references, reference_index, scenario_structure_bsp_reference)->structure_bsp, STRUCTURE_BSP_TAG, structure_bsp_name);
			created = true;
		}
		else
		{
			error(_error_silent, "### ERROR couldn't add structure bsp '%s' to scenario '%s'", structure_bsp_name, scenario_name);
		}

		if (created)
		{
			tag_save(scenario_index);
		}
	}

	return scenario_index != NONE;
}

static bool extract_model_argument(char const *path, char *argument, long maximum_argument_length)
{
	s_file_reference file;
	char directory_name[k_maximum_filename_length];

	file_reference_create_from_path(&file, path, false);
	file_reference_remove_name(&file);
	file_reference_remove_directory(&file);
	file_reference_get_fullpath(&file, directory_name);

	char *name = strchr(directory_name, '\\');
	if (name)
	{
		name++;
	}
	else
	{
		name = directory_name;
	}

	csnzprintf(argument, maximum_argument_length, "%s", name);
	return true;
}

static bool extract_structure_argument(char const *path, char *argument, long maximum_argument_length)
{
	char *name = strchr(path, '\\');
	if (name)
	{
		name++;
	}
	else
	{
		name = (char *)path;
	}

	csnzprintf(argument, maximum_argument_length, "%s", name);
	return true;
}

static file_importer monitor_models_importers[] =
{
	{ "render", import_render_model, extract_model_argument },
	{ "collision", import_collision_model, extract_model_argument },
	{ "physics", import_physics_model, extract_model_argument }
};

static file_importer_table monitor_models_importer_table =
{
	monitor_models_importers,
	NUMBEROF(monitor_models_importers)
};

static import_definition monitor_models_definitions[] =
{
	{ "jms", (import_file_proc)import_changed_file, NULL, NULL }
};

static file_importer monitor_structures_importers[] =
{
	{ "structure", structure_new_from_ass, extract_structure_argument }
};

static file_importer_table monitor_structures_importer_table =
{
	monitor_structures_importers,
	NUMBEROF(monitor_structures_importers)
};

static import_definition monitor_structures_definitions[] =
{
	{ "ass", (import_file_proc)import_changed_file, NULL, NULL }
};

void monitor_models(char **arguments)
{
	s_file_reference directory;

	file_reference_create_from_path(&directory, "data", true);
	data_change_watch_with_import_definitions(monitor_models_definitions, NUMBEROF(monitor_models_definitions), &directory, &monitor_models_importer_table);
}

void monitor_structures(char **arguments)
{
	s_file_reference directory;

	file_reference_create_from_path(&directory, "data", true);
	data_change_watch_with_import_definitions(monitor_structures_definitions, NUMBEROF(monitor_structures_definitions), &directory, &monitor_structures_importer_table);
}
