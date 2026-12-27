/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "errors/error_geometry_old.h"
#include "errors/error_report.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tag_files/tag_import_definitions.h"
#include "tool/geometry/collision_geometry/collision_geometry.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"
#include "tool/geometry/import_structure.h"
#include "tool/geometry/intermediate_geometry/intermediate_geometry.h"
#include "tool/geometry/render_geometry/render_geometry.h"
#include "tool/geometry/structure_geometry/build_audibility.h"
#include "tool/geometry/structure_geometry/build_pvs.h"
#include "tool/geometry/structure_geometry/structure_builder.h"
#include "tool/tool.h"

#include <stdio.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "geometry\\import_structure.cpp"

enum
{
	_import_structure_verbose_bit = 0,
	_import_structure_leaf_map_bit,
	_import_structure_compatible_bit,
	_import_structure_convex_portals_bit,
	_import_structure_geometry_bit,
	_import_structure_visibility_bit,

	k_import_structure_default_flags = FLAG(_import_structure_geometry_bit) | FLAG(_import_structure_visibility_bit)
};

/* ---------- prototypes */

void import_structure(char **arguments, unsigned long flags);
static void import_structure_from_jms_with_command(void (*command)(char **arguments), char **arguments);
static bool import_structure_from_file(long tag_index, char const *directory_name, file_reference *file, unsigned long flags);
static void write_collision_materials(connected_geometry const *geometry, array_template<long> *material_remapping, structure_bsp *structure);
static void write_collision_bsp(collision_geometry const *geometry, array_template<long> const *material_remapping, structure_bsp *structure);
static bool link_structure_bsp_to_scenario(long structure_bsp_index, char const *structure_bsp_name, char const *scenario_name);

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

void import_structure_old_portals(char **arguments)
{
	import_structure(arguments, k_import_structure_default_flags | FLAG(_import_structure_verbose_bit) | FLAG(_import_structure_leaf_map_bit) | FLAG(_import_structure_convex_portals_bit));
}

void import_structure_from_jms(char **arguments)
{
	import_structure_from_jms_with_command(import_structure, arguments);
}

void import_structure_verbose_from_jms(char **arguments)
{
	import_structure_from_jms_with_command(import_structure_verbose, arguments);
}

void import_structure_compatible_from_jms(char **arguments)
{
	import_structure_from_jms_with_command(import_structure_compatible, arguments);
}

static void import_structure_from_jms_with_command(void (*command)(char **arguments), char **arguments)
{
	file_reference file;
	char extension[256];
	char parent_directory_name[256];

	file_reference_create_from_path(&file, arguments[0], false);
	file_reference_get_name(&file, FLAG(_name_extension_bit), extension);
	file_reference_get_name(&file, FLAG(_name_parent_directory_bit), parent_directory_name);

	if (!csstricmp(parent_directory_name, "structure") && !csstricmp(extension, "jms"))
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
	file_reference data_reference;
	char tag_path[256];
	char scenario_tag_name[256];

	if (tool_build_paths(arguments[0], "structure", &data_reference, tag_path, scenario_tag_name))
	{
		unsigned long start_time = system_milliseconds();
		bool exists = true;
		char tag_name[256];
		long tag_index;

		sprintf(tag_name, "%s\\%s", tag_path, arguments[1]);
		tag_index = tag_load(STRUCTURE_BSP_TAG, tag_name, 7);
		if (tag_index == NONE)
		{
			exists = false;
			tag_index = tag_new(STRUCTURE_BSP_TAG, tag_name);
		}

		if (tool_can_save_tag(tag_index, false))
		{
			structure_bsp *structure = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, tag_index);

			if (!exists || tag_import_check_previous_version(&structure->import_info))
			{
				bool success = true;

				if (TEST_FLAG(flags, _import_structure_geometry_bit) || !exists)
				{
					file_reference file;
					char name[256];

					error_geometry_set_name(arguments[1]);
					sprintf(name, "%s.jms", arguments[1]);
					file_reference_copy(&file, &data_reference);
					file_reference_set_name(&file, name);

					if (exists)
					{
						tag_block_delete_all_elements(&structure->import_info);
						tag_block_delete_all_elements(&structure->collision_materials);
						tag_block_delete_all_elements(&structure->collision_bsp);
						tag_block_delete_all_elements(&structure->cluster_portals);
						tag_block_delete_all_elements(&structure->nodes);
						tag_block_delete_all_elements(&structure->leaves);
						tag_block_delete_all_elements(&structure->surface_references);
						tool_tag_data_resize(THIS_FILE, 497, &structure->cluster_data, 0);
						tag_block_delete_all_elements(&structure->cluster_portals);
						tag_block_delete_all_elements(&structure->clusters);
						tag_block_delete_all_elements(&structure->materials);
						tag_block_delete_all_elements(&structure->lens_flares);
						tag_block_delete_all_elements(&structure->lens_flare_markers);
						tag_block_delete_all_elements(&structure->breakable_surfaces);
						tag_block_delete_all_elements(&structure->fog_planes);
						tag_block_delete_all_elements(&structure->fog_regions);
						tag_block_delete_all_elements(&structure->weather_polyhedra);
						tag_block_delete_all_elements(&structure->pathfinding_data);
						tag_block_delete_all_elements(&structure->pathfinding_edges);
						tool_tag_data_resize(THIS_FILE, 509, &structure->sound_cluster_data, 0);
						tag_block_delete_all_elements(&structure->markers);
						tag_block_delete_all_elements(&structure->runtime_decals);
						tag_block_delete_all_elements(&structure->environment_object_palette);
						tag_block_delete_all_elements(&structure->environment_objects);
						tag_block_delete_all_elements(&structure->lightmaps);
						tag_block_delete_all_elements(&structure->leaf_map.leaves);
						tag_block_delete_all_elements(&structure->leaf_map.connections);
						tag_block_delete_all_elements(&structure->errors);
					}

					success = import_structure_from_file(tag_index, tag_path, &file, flags);
					if (success)
					{
						unsigned long elapsed_time = system_milliseconds() - start_time;

						printf("\n=== imported structure '%s' in %dm %02d.%03dsec.\n",
							tag_name,
							elapsed_time / 60000,
							(elapsed_time / 1000) % 60,
							elapsed_time % 1000);
					}
					else
					{
						error(_error_silent, "### ERROR structure import pipeline failed for %s", tag_name);
					}
				}

				if (success && TEST_FLAG(flags, _import_structure_visibility_bit))
				{
					success = build_pvs(structure) && build_sky_visibility(structure) && build_sound_passability(structure);
					if (success)
					{
						printf("\n=== built visibility for structure '%s'.\n", tag_name);
					}
					else
					{
						error(_error_silent, "### ERROR structure visibility building failed for %s", tag_name);
					}
				}

				if (success)
				{
					printf("=== Saving imported structure %s\n", tag_name);
					tag_save(tag_index);
					link_structure_bsp_to_scenario(tag_index, tag_name, scenario_tag_name);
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

static bool import_structure_from_file(long tag_index, char const *directory_name, file_reference *file, unsigned long flags)
{
	bool success = true;
	bool verbose = TEST_FLAG(flags, _import_structure_verbose_bit);
	bool write_leaf_map = TEST_FLAG(flags, _import_structure_leaf_map_bit);
	bool compatible = TEST_FLAG(flags, _import_structure_compatible_bit);
	bool convex_portals_only = TEST_FLAG(flags, _import_structure_convex_portals_bit);
	structure_bsp *structure = (structure_bsp *)tag_get(STRUCTURE_BSP_TAG, tag_index);
	error_report_state error_state(verbose);
	connected_geometry structure_connected_geometry;
	collision_geometry structure_collision_geometry;
	render_geometry structure_render_geometry;
	structure_builder builder;
	char filename[256];
	char vrml_name[256];

	tool_progress_set_persistent(verbose);

	file_reference_get_name(file, FLAG(_name_filename_bit) | FLAG(_name_extension_bit), filename);
	printf("--- %s\n", filename);

	if (!tag_import_begin(&structure->import_info) || !tag_import_add_file(&structure->import_info, file))
	{
		success = false;
	}

	if (success)
	{
		structure_connected_geometry.setup(tag_get_name(tag_index), directory_name, &error_state, (verbose ? FLAG(_connected_geometry_parameter_verbose_bit) : 0) | FLAG(_connected_geometry_parameter_ignore_regions_bit) | FLAG(_connected_geometry_parameter_ignore_LODs_bit));
		structure_collision_geometry.setup(&structure_connected_geometry, NONE, &error_state, verbose ? FLAG(_collision_geometry_verbose_bit) : 0);
		structure_render_geometry.setup(&structure_connected_geometry, &builder, &error_state);
		builder.setup(&structure_connected_geometry, &structure_collision_geometry, &error_state, (verbose ? FLAG(_structure_builder_parameter_verbose_bit) : 0) | (write_leaf_map ? FLAG(_structure_builder_parameter_write_leaf_map_bit) : 0) | (convex_portals_only ? FLAG(_structure_builder_parameter_convex_portals_only_bit) : 0));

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

			success = structure_intermediate_geometry.parse_jms(file);
			if (success && verbose)
			{
				printf("=== successfully loaded JMS file '%s':\n", filename);
				printf("    %d triangles and %d vertices\n\n", structure_intermediate_geometry.triangles.count, structure_intermediate_geometry.vertices.count);
			}

			success = success && structure_connected_geometry.add_intermediate_geometry(&structure_intermediate_geometry, &parameters);
		}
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
			FLAG(_connected_geometry_process_build_planes_bit);
		parameters.point_position_tolerance = 1.0f / 256.0f;
		parameters.point_node_weight_tolerance = 0.0f;
		parameters.vertex_texcoord_tolerances[0] = 1.0f / 1024.0f;
		parameters.vertex_texcoord_tolerances[1] = 1.0f / 1024.0f;
		parameters.vertex_normal_tolerance = 1.0f;
		parameters.triangle_tangent_space_tolerance = 60.0f;
		parameters.vertex_tangent_space_tolerance = 60.0f;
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

		success = structure_connected_geometry.process(&parameters) &&
			structure_collision_geometry.build_bsp3d() &&
			builder.build_portals_and_clusters() &&
			builder.sort_bsp() &&
			structure_collision_geometry.build_collision_geometry() &&
			structure_collision_geometry.reduce_collision_geometry() &&
			structure_collision_geometry.build_collision_bsp();
	}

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
			builder.remap_connected_indices(&point_map, &vertex_map, &edge_map, &triangle_map);
	}

	success = success &&
		structure_render_geometry.process(STRUCTURE_BSP_TAG) &&
		builder.build_structure_markers() &&
		builder.build_environment_objects();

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
	}

	if (success)
	{
		{
			array_template<long> material_remap_table;
			array_template<long> render_triangle_indices;

			write_collision_materials(&structure_connected_geometry, &material_remap_table, structure);
			write_collision_bsp(&structure_collision_geometry, &material_remap_table, structure);
			builder.write_portals_and_clusters(structure);
			builder.write_render_bsp(structure);
			builder.write_structure_markers(structure);
			builder.write_environment_objects(structure);
			structure_render_geometry.write_to_structure_tag(structure);
		}

		tag_import_end(&structure->import_info);

		structure->import_info_checksum = tag_import_build_checksum(TAG_BLOCK_GET_ELEMENT(&structure->import_info, 0, tag_import_info));
		for (long cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
		{
			structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);

			cluster->checksum_from_structure = structure->import_info_checksum;
		}
	}

	csstrnzcpy(vrml_name, tag_name_strip_path(directory_name), sizeof(vrml_name));
	error_state.write_to_vrml_file(vrml_name);
	if (success)
	{
		error_state.write_to_tag(false, &structure->errors);
	}

	return success;
}

void import_structure_overwrite(char **arguments)
{
	match_vassert(THIS_FILE, 740, false, "this command is only supported in the symbols build");
}

static void write_collision_materials(connected_geometry const *geometry, array_template<long> *material_remapping, structure_bsp *structure)
{
	long collision_material_count = 0;
	long written_collision_material_count;
	long material_index;

	for (material_index = 0; material_index < geometry->materials.count; material_index++)
	{
		connected_material const *material = geometry->materials.get_element(material_index);

		if (material->type == _connected_material_type_normal && TEST_FLAG(material->flags, _connected_material_collision_bit))
		{
			collision_material_count++;
		}
	}

	material_remapping->resize_fill(geometry->materials.count, NONE);
	tool_tag_block_resize(THIS_FILE, 770, &structure->collision_materials, collision_material_count);

	written_collision_material_count = 0;
	for (material_index = 0; material_index < geometry->materials.count; material_index++)
	{
		connected_material const *material = geometry->materials.get_element(material_index);

		if (material->type == _connected_material_type_normal && TEST_FLAG(material->flags, _connected_material_collision_bit))
		{
			long collision_material_index = written_collision_material_count++;
			structure_collision_material *collision_material = TAG_BLOCK_GET_ELEMENT(&structure->collision_materials, collision_material_index, structure_collision_material);

			if (TEST_FLAG(material->flags, _connected_material_has_shader_bit))
			{
				match_assert(THIS_FILE, 788, material->shader_group_tag!=NONE);

				if (material->shader_group_tag == SHADER_DEFINITION_TAG)
				{
					tag_reference_set(&collision_material->shader, SHADER_DEFINITION_TAG, material->shader_tag_path);
				}
				else
				{
					tag_reference_set(&collision_material->old_shader, material->shader_group_tag, material->shader_tag_path);
				}
			}

			material_remapping->element(material_index) = collision_material_index;
		}
	}

	match_assert(THIS_FILE, 809, written_collision_material_count == collision_material_count);
}

static void write_collision_bsp(collision_geometry const *geometry, array_template<long> const *material_remapping, structure_bsp *structure)
{
	collision_bsp *bsp;

	tool_tag_block_resize(THIS_FILE, 822, &structure->collision_bsp, 1);
	bsp = TAG_BLOCK_GET_ELEMENT(&structure->collision_bsp, 0, collision_bsp);
	geometry->write_to_tag(bsp, material_remapping);
}

static bool link_structure_bsp_to_scenario(long structure_bsp_index, char const *structure_bsp_name, char const *scenario_name)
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
