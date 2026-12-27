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
#include "architect/h2alang/h2alang.h"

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

	MAXIMUM_ASS_FILE_SIZE = 20 * MEG,

	k_import_structure_default_flags = FLAG(_import_structure_geometry_bit) | FLAG(_import_structure_visibility_bit)
};

/* ---------- prototypes */

void import_structure(wchar_t **arguments, unsigned long flags);
static void import_structure_from_file_with_command(void (*command)(wchar_t **arguments), wchar_t **arguments, char const *desired_extension);
bool import_structure_from_file(long tag_index, wchar_t const *directory_name, scenario const *scenario, s_file_reference *file, unsigned long flags);
static bool link_structure_bsp_to_scenario(long structure_bsp_index, char const *structure_bsp_name, wchar_t const *scenario_name);

/* of architect/tool/scenario_multiplayer_settings.cpp; these two names are ours */
void scenario_set_default_multiplayer_settings(scenario *loaded_scenario);
void scenario_set_type_multiplayer(scenario *loaded_scenario);

/* ---------- code */

bool remap_connected_indices(array_template<structure_builder_cluster> *clusters, array_template<long> *connected_triangle_subcluster_indices, array_template<structure_builder_leaf> *leaves, array_template<long> *original_triangle_indices, connected_geometry const *connected, array_template<long> const *point_remap_table, array_template<long> const *vertex_remap_table, array_template<long> const *edge_remap_table, array_template<long> const *triangle_remap_table, unsigned long status_flags)
{
	bool success = true;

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

							match_assert(THIS_FILE, 600, connected_triangle_subcluster_indices->element(triangle_index) == subcluster_index);

							triangle_index = triangle_remap_table->element(triangle_index);
							subcluster->triangle_designators.element(index) = (triangle_index & 0x7FFFFFFF) | (back ? 0x80000000 : 0);
							new_connected_triangle_subcluster_indices.element(triangle_index) = subcluster_index;

							match_assert(THIS_FILE, 610, connected->triangles.get_element(triangle_index)->section_index == cluster_index);
							match_assert(THIS_FILE, 611, connected->triangles.get_element(triangle_index)->subsection_index == subcluster_index);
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
			long new_triangle_index = !triangle_remap_table ? triangle_index : triangle_remap_table->element(triangle_index);

			original_triangle_indices->element(new_triangle_index) = triangle_index;
		}
	}

	return success;
}

void import_structure(wchar_t **arguments, unsigned long flags)
{
	s_file_reference data_reference;
	wchar_t tag_path[256];
	wchar_t scenario_tag_name[256];

	if (tool_build_paths(arguments[0], "structure", &data_reference, tag_path, scenario_tag_name))
	{
		wchar_t tag_name[256];
		unsigned long start_time = system_milliseconds();
		long tag_index;
		bool exists = true;
		char scenario_tag_name_char[260];

		if (!WideCharToMultiByte(CP_UTF8, 0, scenario_tag_name, -1, scenario_tag_name_char, sizeof(scenario_tag_name_char), NULL, NULL))
		{
			match_assert(THIS_FILE, 778, false);
		}

		long scenario_index = tag_load(SCENARIO_GROUP_TAG, scenario_tag_name_char, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit));
		scenario const *scenario = scenario_index == NONE ? NULL : (::scenario const *)tag_get(SCENARIO_GROUP_TAG, scenario_index);

		csnzprintf(tag_name, NUMBEROF(tag_name), L"%s\\%s", tag_path, arguments[1]);
		tag_index = tag_load(STRUCTURE_BSP_TAG, c_string_converter(tag_name).get_utf8(), FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit));
		if (tag_index == NONE)
		{
			exists = false;
			tag_index = tag_new(STRUCTURE_BSP_TAG, c_string_converter(tag_name).get_utf8());
		}

		if (tool_can_save_tag(tag_index, false))
		{
			structure_bsp *structure = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, tag_index);
			bool success = true;
			s_file_reference file;
			wchar_t name[256];
			HANDLE file_handle;
			LARGE_INTEGER file_size;
			char ass_path[260];

			csnzprintf(name, NUMBEROF(name), TEST_FLAG(flags, _import_structure_from_ass_bit) ? L"%s.ass" : L"%s.jms", arguments[1]);
			file_reference_copy(&file, &data_reference);
			file_reference_set_name(&file, c_string_converter(name).get_utf8());

			file_reference_get_fullpath(&file, ass_path);
			file_handle = CreateFileW(c_string_converter(ass_path).get_wide(), GENERIC_READ, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
			if (file_handle == INVALID_HANDLE_VALUE)
			{
				success = false;
			}

			if (success && GetFileSizeEx(file_handle, &file_size))
			{
				if (file_size.LowPart > MAXIMUM_ASS_FILE_SIZE && file_size.HighPart == 0)
				{
					success = false;
					error(_error_silent, c_string_resource(5207).c_str(), c_string_converter(tag_name).get_wide());
				}
			}
			else
			{
				success = false;
			}

			if (file_handle != INVALID_HANDLE_VALUE)
			{
				CloseHandle(file_handle);
			}

			if (exists)
			{
				if (tag_import_check_previous_version(&structure->import_info) && tool_import_file_needed(&structure->import_info, &file))
				{
				}
				else
				{
					success = false;
				}
			}

			if (success && (TEST_FLAG(flags, _import_structure_geometry_bit) || !exists))
			{
				char argv_char[260];

				if (!WideCharToMultiByte(CP_UTF8, 0, arguments[1], -1, argv_char, sizeof(argv_char), NULL, NULL))
				{
					match_assert(THIS_FILE, 851, false);
				}

				error_geometry_set_name(argv_char);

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
						tool_tag_data_resize(THIS_FILE, 867, &structure->cluster_pvs_data, 0);
						tag_block_delete_all_elements(&structure->cluster_portals);
						tag_block_delete_all_elements(&structure->clusters);
						tag_block_delete_all_elements(&structure->materials);
						tag_block_delete_all_elements(&structure->conveyor_surfaces);
						tag_block_delete_all_elements(&structure->breakable_surfaces);
						tag_block_delete_all_elements(&structure->fog_planes);
						tag_block_delete_all_elements(&structure->weather_polyhedra);
						tag_block_delete_all_elements(&structure->pathfinding_data);
						tag_block_delete_all_elements(&structure->pathfinding_edges);
						tool_tag_data_resize(THIS_FILE, 878, &structure->sound_cluster_data, 0);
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

				if (import_structure_from_file(tag_index, tag_path, scenario, &file, flags))
				{
					unsigned long elapsed_time = system_milliseconds() - start_time;

					wprintf(c_string_resource(3450).c_str(), c_string_converter(tag_name).get_wide(), elapsed_time / 60000, (elapsed_time / 1000) % 60, elapsed_time % 1000); // "\n=== imported structure '%s' in %dm %02d.%03dsec\n"
				}
				else if (TEST_FLAG(flags, _import_structure_plane_debug_generate_bit) || TEST_FLAG(flags, _import_structure_plane_debug_bit))
				{
				}
				else
				{
					error(_error_silent, c_string_resource(3451).c_str(), c_string_converter(tag_name).get_wide()); // "### ERROR structure import pipeline failed for %s"
					success = false;
				}
			}

			if (success && TEST_FLAG(flags, _import_structure_visibility_bit))
			{
				long sky_index = NONE;

				if (scenario)
				{
					for (long index = 0; index < scenario->structure_bsp_references.count; index++)
					{
						scenario_structure_bsp_reference *reference = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 929, scenario)->structure_bsp_references, index, scenario_structure_bsp_reference);

						if (!strcmp(reference->structure_bsp.name, c_string_converter(tag_name).get_utf8()))
						{
							sky_index = reference->default_sky_index;
							break;
						}
					}
				}

				if (build_pvs(structure) &&
					build_sky_visibility(structure, sky_index) &&
					build_fog_for_clusters(structure, scenario, NULL) &&
					build_new_audibility(structure) &&
					build_breakable_surface_mopps(tag_index))
				{
					wprintf(c_string_resource(3452).c_str(), c_string_converter(tag_name).get_wide()); // "=== built visibility for structure '%s'\n"
				}
				else
				{
					error(_error_silent, c_string_resource(3453).c_str(), c_string_converter(tag_name).get_wide()); // "### ERROR structure visibility building failed for %s"
					success = false;
				}
			}

			if (success && !TEST_FLAG(flags, _import_structure_do_not_save_bit))
			{
				wprintf(c_string_resource(3454).c_str(), c_string_converter(tag_name).get_wide()); // "=== saving imported structure %s\n"
				tag_save(tag_index);
				link_structure_bsp_to_scenario(tag_index, c_string_converter(tag_name).get_utf8(), scenario_tag_name);
			}
		}
		else if (exists)
		{
			error(_error_silent, c_string_resource(3455).c_str(), c_string_converter(tag_name).get_wide()); // "### ERROR unable to save structure %s, maybe you need to check it out"
		}
		else
		{
			error(_error_silent, c_string_resource(3456).c_str(), c_string_converter(tag_name).get_wide()); // "### ERROR unable to create new structure %s"
		}

		if (tag_index != NONE)
		{
			tag_unload(tag_index);
		}
	}
	else
	{
		error(_error_silent, c_string_resource(5017).c_str(), arguments[0]); // "### ERROR unable to find 'structure' data directory for '%s'"
	}
}

bool import_structure_from_file(long tag_index, wchar_t const *directory_name, scenario const *scenario, s_file_reference *file, unsigned long flags)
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

	file_reference_get_filename(file, filename);
	wprintf(c_string_resource(3431).c_str(), c_string_converter(filename).get_wide()); // "--- %s\nprocessing environment geometry...\n"

	if (success)
	{
		wchar_t name_wide[260];

		if (!MultiByteToWideChar(CP_UTF8, 0, tag_get_name(tag_index), -1, name_wide, NUMBEROF(name_wide)))
		{
			match_assert(THIS_FILE, 165, false);
		}

		structure_connected_geometry.setup(name_wide, directory_name, global_identity_orientation, &error_state, (verbose ? FLAG(_connected_geometry_parameter_verbose_bit) : 0) |
			FLAG(_connected_geometry_parameter_ignore_regions_bit) |
			FLAG(_connected_geometry_parameter_ignore_LODs_bit) |
			FLAG(_connected_geometry_parameter_separate_transparent_materials_by_plane_bit));
		structure_collision_geometry.setup(&structure_connected_geometry, NONE, &error_state, verbose ? FLAG(_collision_geometry_verbose_bit) : 0);
		structure_render_geometry.setup(&structure_connected_geometry, &builder, NULL, NULL, &error_state);
		builder.setup(&structure_connected_geometry, &structure_collision_geometry, &error_state, (verbose ? FLAG(_structure_builder_parameter_verbose_bit) : 0) |
			(write_leaf_map ? FLAG(_structure_builder_parameter_write_leaf_map_bit) : 0));
	}

	if (plane_debug)
	{
		success = false;
	}

	success = success && tag_import_begin(&structure->import_info);
	success = success && tag_import_add_file(&structure->import_info, file);

	if (success)
	{
		intermediate_geometry structure_intermediate_geometry(&error_state, 0);
		connected_geometry_load_parameters parameters;

		csmemset(&parameters, 0, sizeof(parameters));
		parameters.flags = FLAG(_connected_geometry_load_collision_bit) |
			FLAG(_connected_geometry_load_shaders_bit) |
			FLAG(_connected_geometry_load_environment_shaders_bit) |
			FLAG(_connected_geometry_load_shaders_using_collections_bit) |
			(compatible ? FLAG(_connected_geometry_load_legacy_shader_names_bit) : 0);
		parameters.forced_geometry_classification = 0;

		if (from_ass)
		{
			intermediate_scene structure_intermediate_scene;

			success = success && structure_intermediate_scene.parse(file);
			success = success && structure_intermediate_scene.remove_scales();
			success = success && structure_scene.build(&structure_intermediate_scene, &structure_intermediate_geometry, &error_state);
		}
		else
		{
			success = success && structure_intermediate_geometry.parse_jms(file);
			if (success && verbose)
			{
				wprintf(c_string_resource(3432).c_str(), c_string_converter(filename).get_wide()); // "=== successfully loaded JMS file '%s':\n"
				wprintf(c_string_resource(3433).c_str(), structure_intermediate_geometry.triangles.count, structure_intermediate_geometry.vertices.count); // "    %d triangles and %d vertices\n\n"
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

	if (plane_debug || (success && plane_debug_generate))
	{
		s_file_reference geometry_file;
		bool write_geometry = plane_debug_generate;

		file_reference_create_from_path(&geometry_file, "plane_debug_geometry.txt", false);

		{
			c_connected_geometry_serializer serializer(&structure_connected_geometry, &geometry_file, write_geometry);

			success = serializer.serialize();
			if (!success)
			{
				// "### ERROR unable to %s connected geometry %s plane-debug file for %s", "write", "read", "to", "from"
				error(_error_silent, c_string_resource(3434).c_str(),
					write_geometry ? c_string_resource(3435) : c_string_resource(3436),
					write_geometry ? c_string_resource(3437) : c_string_resource(3438),
					c_string_converter(directory_name).get_wide());
			}
		}

		/* the file is all that is wanted */
		if (write_geometry)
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
		success = false;
		write_errors = true;
	}

	success = success && structure_collision_geometry.build_bsp3d();
	success = success && builder.build_portals_and_clusters();
	success = success && builder.sort_bsp();
	success = success && structure_collision_geometry.build_collision_geometry();
	success = success && structure_collision_geometry.reduce_collision_geometry();
	success = success && structure_collision_geometry.build_collision_bsp();
	success = success && structure_collision_geometry.valid_for_tag();
	structure_collision_geometry.surface_to_connected_triangle_designators.resize(0);
	success = success && builder.divide_geometry_by_clusters();
	success = success && builder.chop_triangles();
	success = success && builder.build_render_bsp();
	success = success && builder.compute_cluster_properties();
	success = success && builder.build_subclusters();
	success = success && builder.divide_geometry_by_subclusters();

	{
		array_template<long> point_map;
		array_template<long> vertex_map;
		array_template<long> edge_map;
		array_template<long> triangle_map;
		unsigned long organize_flags = FLAG(_connected_geometry_organize_sort_by_section_bit) | FLAG(_connected_geometry_organize_separate_vertices_by_section_bit) | FLAG(_connected_geometry_organize_separate_vertices_by_material_bit);

		success = success && structure_connected_geometry.create_rendered_sky_geometry(builder.sky_section_index);
		success = success && structure_connected_geometry.organize(organize_flags, &point_map, &vertex_map, &edge_map, &triangle_map);
		success = success && remap_connected_indices(&builder.clusters, &builder.connected_triangle_subcluster_indices, &builder.leaves, &builder.original_triangle_indices, builder.connected, &point_map, &vertex_map, &edge_map, &triangle_map, builder.status_flags);
	}

	success = success && structure_render_geometry.process(STRUCTURE_BSP_TAG, false, false, true, 1);
	success = success && builder.build_structure_markers();
	if (success && !TEST_FLAG(flags, _import_structure_without_objects_bit))
	{
		success = success && builder.build_environment_objects();
		success = success && builder.build_instanced_geometries(tag_index, &structure_scene, &structure_render_geometry, compatible);
	}
	success = success && builder.build_weather_polyhedra();

	if (success)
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

	if (success)
	{
		structure->import_info_checksum = tag_import_build_checksum(TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 441, structure)->import_info, 0, tag_import_info));

		for (long cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
		{
			structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 449, structure)->clusters, cluster_index, structure_cluster);

			cluster->checksum_from_structure = structure->import_info_checksum;
		}
	}

	if (success && !TEST_FLAG(flags, _import_structure_without_objects_bit))
	{
		for (long object_index = 0; object_index < structure->environment_objects.count; object_index++)
		{
			structure_environment_object *environment_object = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 461, structure)->environment_objects, object_index, structure_environment_object);
			structure_environment_object_palette_entry *palette_entry = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 462, structure)->environment_object_palette, environment_object->palette_index, structure_environment_object_palette_entry);
			long object_type = object_type_from_group_tag(environment_object->exported_object_type);

			if (object_type == NONE)
			{
				object_type = object_type_search_from_name(palette_entry->definition.name);
			}

			SET_FLAG(palette_entry->runtime_object_type_flags, object_type, true);
		}

		for (long palette_index = 0; palette_index < structure->environment_object_palette.count; palette_index++)
		{
			structure_environment_object_palette_entry *palette_entry = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 475, structure)->environment_object_palette, palette_index, structure_environment_object_palette_entry);

			bulk_import_object(palette_entry->definition.name, palette_entry->runtime_object_type_flags);
		}
	}

	success = success && build_fog(structure, scenario, &builder, &structure_connected_geometry, &error_state);

	{
		char vrml_name[256];

		file_reference_info const *info = (file_reference_info const *)file;

		csstrnzcpy(vrml_name, info->path, sizeof(vrml_name));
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

		wprintf(c_string_resource(3439).c_str(), c_string_converter(tag_get_name(tag_index)).get_wide()); // "\n=== writing out structure '%s':\n"
		wprintf(c_string_resource(3440).c_str(), connected_summary.material_count, connected_summary.marker_count); // "    %d materials and %d markers,\n"
		wprintf(c_string_resource(3352).c_str(), connected_summary.vertex_count, connected_summary.point_count, connected_summary.triangle_count); // "    %d vertices, %d points and %d triangles.\n"
		wprintf(c_string_resource(3441).c_str()); // "    collision bsp:\n"
		wprintf(c_string_resource(3442).c_str(), collision_summary.plane_count, collision_summary.bsp3d_node_count, collision_summary.leaf_count); // "        %d planes, %d nodes and %d leaves,\n"
		wprintf(c_string_resource(3443).c_str(), collision_summary.surface_count, collision_summary.edge_count, collision_summary.vertex_count); // "        %d surfaces, %d edges and %d vertices.\n"
		wprintf(c_string_resource(3444).c_str()); // "    structure:\n"
		wprintf(c_string_resource(3445).c_str(), builder_summary.portal_count, builder_summary.cluster_count, builder_summary.subcluster_count); // "        %d portals, %d clusters and %d subclusters.\n"
		wprintf(c_string_resource(3446).c_str(), builder_summary.environment_object_count, builder_summary.environment_object_palette_count); // "        %d environment objects of %d distinct types.\n"
	}

	if (success)
	{
		tag_import_end(&structure->import_info);
	}

	return success;
}

static bool link_structure_bsp_to_scenario(long structure_bsp_index, char const *structure_bsp_name, wchar_t const *scenario_name)
{
	long scenario_index;
	long reference_index = NONE;
	bool save = false;
	bool linked = false; // only set, as in the original
	char scenario_tag_name_char[260];

	if (!WideCharToMultiByte(CP_UTF8, 0, scenario_name, -1, scenario_tag_name_char, sizeof(scenario_tag_name_char), NULL, NULL))
	{
		match_assert(THIS_FILE, 679, false);
	}

	scenario_index = tag_load(SCENARIO_GROUP_TAG, scenario_tag_name_char, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit));
	if (scenario_index == NONE)
	{
		scenario_index = tag_new(SCENARIO_GROUP_TAG, scenario_tag_name_char);
		if (scenario_index != NONE)
		{
			scenario *scenario = (::scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index);

			scenario_set_default_multiplayer_settings(scenario);
			save = true;
		}
		else
		{
			error(_error_silent, c_string_resource(3448).c_str(), c_string_converter(scenario_name).get_wide()); // "### ERROR couldn't create new scenario tag '%s'.\n"
		}
	}
	else
	{
		scenario *scenario = (::scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index);
		char const *name = tag_name_strip_path(structure_bsp_name);

		for (long index = 0; index < scenario->structure_bsp_references.count; index++)
		{
			scenario_structure_bsp_reference *reference = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 710, scenario)->structure_bsp_references, index, scenario_structure_bsp_reference);

			if (strstr((char const *)reference->structure_bsp.name, name))
			{
				reference_index = index;
				linked = true;
				break;
			}
		}
	}

	if (scenario_index != NONE)
	{
		scenario *scenario = (::scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index);

		scenario_set_type_multiplayer(scenario);
		save = true;
	}

	if (scenario_index != NONE && reference_index == NONE)
	{
		scenario *scenario = (::scenario *)tag_get(SCENARIO_GROUP_TAG, scenario_index);

		reference_index = tag_block_add_element(&scenario->structure_bsp_references);
		if (reference_index != NONE)
		{
			tag_reference_set(&TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 740, scenario)->structure_bsp_references, reference_index, scenario_structure_bsp_reference)->structure_bsp, STRUCTURE_BSP_TAG, structure_bsp_name);
			save = true;
			linked = true;
		}
		else
		{
			error(_error_silent, c_string_resource(3449).c_str(), c_string_converter(structure_bsp_name).get_wide(), c_string_converter(scenario_name).get_wide()); // "### ERROR couldn't add structure bsp '%s' to scenario '%s'"
		}
	}

	if (save)
	{
		match_assert(THIS_FILE, 753, scenario_index != NONE);
		tag_save(scenario_index);
	}

	return scenario_index != NONE;
}

void import_structure_compatible(wchar_t **arguments)
{
	unsigned long flags = k_import_structure_default_flags;

	flags |= FLAG(_import_structure_compatible_bit);

	import_structure(arguments, flags);
}

void import_structure_from_jms(wchar_t **arguments)
{
	import_structure_from_file_with_command(import_structure, arguments, "jms");
}

void import_structure_verbose_from_jms(wchar_t **arguments)
{
	import_structure_from_file_with_command(import_structure_verbose, arguments, "jms");
}

void import_structure_compatible_from_jms(wchar_t **arguments)
{
	import_structure_from_file_with_command(import_structure_compatible, arguments, "jms");
}

static void import_structure_from_file_with_command(void (*command)(wchar_t **arguments), wchar_t **arguments, char const *desired_extension)
{
	wchar_t const *file_path = arguments[0];
	wchar_t *old_argument_list[2];
	s_file_reference file;
	char file_path_char[260];
	char extension[256];
	char immediate_parent_directory[256];

	if (!WideCharToMultiByte(CP_UTF8, 0, file_path, -1, file_path_char, sizeof(file_path_char), NULL, NULL))
	{
		match_assert(THIS_FILE, 1034, false);
	}

	file_reference_create_from_path(&file, file_path_char, false);
	file_reference_get_name(&file, FLAG(_name_extension_bit), extension);
	file_reference_get_parent_directory(&file, immediate_parent_directory);

	if (csstricmp(immediate_parent_directory, "structure") == 0 && csstricmp(extension, desired_extension) == 0)
	{
		wchar_t path_directory[256];
		char path_directory_char[256];
		char bsp_name[256];
		wchar_t *separator;
		wchar_t bsp_name_wide[256];

		file_reference_get_directory(&file, path_directory_char);

		if (!MultiByteToWideChar(CP_UTF8, 0, path_directory_char, -1, path_directory, NUMBEROF(path_directory)))
		{
			match_assert(THIS_FILE, 1054, false);
		}

		separator = wcsrchr(path_directory, '\\');
		if (separator)
		{
			*separator = 0;
		}
		else
		{
			path_directory[0] = 0;
		}

		file_reference_get_name(&file, FLAG(_name_filename_bit), bsp_name);
		old_argument_list[0] = path_directory;

		if (!MultiByteToWideChar(CP_UTF8, 0, bsp_name, -1, bsp_name_wide, NUMBEROF(bsp_name_wide)))
		{
			match_assert(THIS_FILE, 1077, false);
		}

		old_argument_list[1] = bsp_name_wide;
		command(old_argument_list);
	}
	else
	{
		error(_error_category_generic, _error_silent, L"The .ass file does not reside in a valid directory hierarchy.\nPlease place the file inside a folder labeled 'structure'.");
	}
}

void import_structure(wchar_t **arguments)
{
	unsigned long flags = k_import_structure_default_flags;

	import_structure(arguments, flags);
}

void import_structure_verbose(wchar_t **arguments)
{
	unsigned long flags = k_import_structure_default_flags;

	flags |= FLAG(_import_structure_verbose_bit);
	flags |= FLAG(_import_structure_leaf_map_bit);

	import_structure(arguments, flags);
}

void import_structure_overwrite(wchar_t **arguments)
{
	match_vassert(THIS_FILE, 1148, false, "this command is only supported in the symbols build");
}

void structure_new(wchar_t **arguments)
{
	unsigned long flags = k_import_structure_default_flags;

	flags |= FLAG(_import_structure_from_ass_bit);

	import_structure(arguments, flags);
}

void structure_verbose_new(wchar_t **arguments)
{
	unsigned long flags = k_import_structure_default_flags;

	flags |= FLAG(_import_structure_verbose_bit);
	flags |= FLAG(_import_structure_leaf_map_bit);
	flags |= FLAG(_import_structure_from_ass_bit);

	import_structure(arguments, flags);
}

void structure_plane_debug_generate(wchar_t **arguments)
{
	unsigned long flags = FLAG(_import_structure_geometry_bit) | FLAG(_import_structure_do_not_save_bit);

	flags |= FLAG(_import_structure_verbose_bit);
	flags |= FLAG(_import_structure_plane_debug_generate_bit);
	flags |= FLAG(_import_structure_from_ass_bit);

	import_structure(arguments, flags);
}

void structure_plane_debug(wchar_t **arguments)
{
	unsigned long flags = FLAG(_import_structure_geometry_bit) | FLAG(_import_structure_keep_old_structure_bit);

	flags |= FLAG(_import_structure_verbose_bit);
	flags |= FLAG(_import_structure_plane_debug_bit);
	flags |= FLAG(_import_structure_from_ass_bit);

	import_structure(arguments, flags);
}

void structure_new_from_ass(wchar_t **arguments)
{
	import_structure_from_file_with_command(structure_new, arguments, "ass");
}

void structure_new_verbose_from_ass(wchar_t **arguments)
{
	import_structure_from_file_with_command(structure_verbose_new, arguments, "ass");
}
