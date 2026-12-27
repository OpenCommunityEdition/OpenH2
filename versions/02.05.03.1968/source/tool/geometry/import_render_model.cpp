/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "errors/error_report.h"
#include "math/real_math.h"
#include "models/render_model_definitions.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tag_files/tag_import_definitions.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"
#include "tool/geometry/import_render_model.h"
#include "tool/geometry/intermediate_geometry/intermediate_geometry.h"
#include "tool/geometry/render_geometry/render_geometry.h"
#include "tool/tool.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "geometry\\import_render_model.cpp"

enum
{
	_import_render_model_verbose_bit = 0,
	_import_render_model_accurate_bit
};

/* ---------- prototypes */

static bool import_single_render_model(long flags, char const *name);
static bool import_render_model_from_directory(long flags, long tag_index, char const *directory_name, file_reference const *directory);

/* ---------- code */

void import_render_model(char **arguments)
{
	import_single_render_model(0, arguments[0]);
}

void import_render_model_verbose(char **arguments)
{
	import_single_render_model(FLAG(_import_render_model_verbose_bit), arguments[0]);
}

void import_render_model_accurate(char **arguments)
{
	import_single_render_model(FLAG(_import_render_model_accurate_bit), arguments[0]);
}

static bool import_single_render_model(long flags, char const *name)
{
	bool success = true;
	file_reference data_directory;
	char tag_path[256];
	char tag_name[256];

	if (tool_build_paths(name, "render", &data_directory, tag_path, tag_name))
	{
		long tag_index = tag_load(RENDER_MODEL_DEFINITION_TAG, tag_name, 7);

		if (tag_index != NONE)
		{
			render_model_definition *render_model = render_model_definition_get(tag_index);

			if (!tag_import_check_previous_version(&render_model->import_info))
			{
				success = false;
			}

			tag_unload(tag_index);
		}

		if (success)
		{
			tag_index = tag_new(RENDER_MODEL_DEFINITION_TAG, tag_name);
			if (tag_index != NONE)
			{
				if (tool_can_save_tag(tag_index, false))
				{
					if (import_render_model_from_directory(flags, tag_index, tag_path, &data_directory))
					{
						success = true;
						tag_save(tag_index);
					}
					else
					{
						error(_error_silent, "### ERROR unable to import render model '%s'", tag_name);
						success = false;
					}
				}
				else
				{
					error(_error_silent, "### ERROR render model '%s' is not writable (is it checked out from sourcesafe?)", tag_name);
					success = false;
				}

				tag_unload(tag_index);
			}
			else
			{
				error(_error_silent, "### ERROR unable to create render model '%s'", tag_name);
				success = false;
			}
		}
	}
	else
	{
		error(_error_silent, "### ERROR unable to find 'render' data directory for '%s'", name);
		success = false;
	}

	return success;
}

static bool import_render_model_from_directory(long flags, long tag_index, char const *directory_name, file_reference const *directory)
{
	bool success = true;
	bool verbose = TEST_FLAG(flags, _import_render_model_verbose_bit);
	render_model_definition *render_model = render_model_definition_get(tag_index);
	error_report_state report_state(verbose);
	connected_geometry geometry;
	render_geometry render_geometry;
	char name[256];

	tool_progress_set_persistent(verbose);

	if (!tag_import_begin(&render_model->import_info))
	{
		success = false;
	}

	if (success)
	{
		geometry.setup(tag_get_name(tag_index), directory_name, &report_state, verbose ? FLAG(_connected_geometry_parameter_verbose_bit) : 0);
		render_geometry.setup(&geometry, NULL, &report_state);

		{
			connected_geometry_load_parameters load_parameters;

			csmemset(&load_parameters, 0, sizeof(load_parameters));
			load_parameters.flags = FLAG(_connected_geometry_load_sections_bit) |
				FLAG(_connected_geometry_load_shaders_bit) |
				FLAG(_connected_geometry_load_shaders_using_collections_bit) |
				FLAG(_connected_geometry_load_shaders_using_directories_bit);
			load_parameters.forced_geometry_classification = NONE;
			intermediate_geometry_load_directory(directory, &geometry, verbose, &load_parameters, &render_model->import_info);
		}

		if (geometry.intermediate_geometry_failed_count > 0)
		{
			error(_error_silent, "### ERROR some JMS files failed to load");
		}

		if (geometry.intermediate_geometry_count == 0)
		{
			file_reference_get_name(directory, FLAG(_name_directory_bit), name);
			error(_error_silent, "### ERROR couldn't load any JMS files from directory '%s'", name);
			success = false;
		}
	}

	if (success)
	{
		if (!geometry.build())
		{
			success = false;
		}
	}

	if (success)
	{
		connected_geometry_process_parameters process_parameters;
		real size = MAX(geometry.world_bounds.x1 - geometry.world_bounds.x0, MAX(geometry.world_bounds.y1 - geometry.world_bounds.y0, geometry.world_bounds.z1 - geometry.world_bounds.z0));
		real tolerance;

		csmemset(&process_parameters, 0, sizeof(process_parameters));
		tolerance = size / 512.0f;
		process_parameters.flags = FLAG(_connected_geometry_process_weld_points_bit) |
			FLAG(_connected_geometry_process_weld_vertices_bit) |
			FLAG(_connected_geometry_process_build_tangent_space_bit) |
			FLAG(_connected_geometry_process_build_edges_bit) |
			FLAG(_connected_geometry_process_remove_degenerate_triangles_bit) |
			FLAG(_connected_geometry_process_build_planes_bit);
		process_parameters.point_position_tolerance = CEILING(tolerance, 1.0f / 1024.0f);
		process_parameters.point_node_weight_tolerance = 1.0f / 64.0f;
		process_parameters.vertex_texcoord_tolerances[0] = 1.0f / 1024.0f;
		process_parameters.vertex_texcoord_tolerances[1] = 1.0f / 1024.0f;
		process_parameters.vertex_normal_tolerance = 1.0f;
		process_parameters.triangle_tangent_space_tolerance = 60.0f;
		process_parameters.vertex_tangent_space_tolerance = 60.0f;

		if (TEST_FLAG(flags, _import_render_model_accurate_bit))
		{
			match_report_warning(THIS_FILE, 138)(&report_state, "plane builder is disabled for debugging purposes", "this model will have unoptimized planes");
			process_parameters.tiny_add_point_distance_tolerance = 1.0f / 131072.0f;
			process_parameters.tiny_move_point_distance_tolerance = 1.0f / 131072.0f;
			process_parameters.large_add_point_distance_tolerance = 1.0f / 65536.0f;
			process_parameters.large_move_point_distance_tolerance = 1.0f / 65536.0f;
			process_parameters.add_triangle_normal_angle_tolerance = 1.0f / 256.0f;
			process_parameters.merge_plane_normal_angle_tolerance = 1.0f / 256.0f;
			process_parameters.node_weight_epsilon = 1.0f / 256.0f;
			process_parameters.plane_builder_flags = 0;
			process_parameters.tiny_geometry_size = 1.0f / 256.0f;
			process_parameters.large_geometry_size = 1.0f / 16.0f;
			process_parameters.merge_plane_tolerance_scale = 1.0f;
		}
		else
		{
			tolerance = CEILING(tolerance, 1.0f / 2048.0f);
			process_parameters.tiny_add_point_distance_tolerance = 0.5f * tolerance;
			process_parameters.tiny_move_point_distance_tolerance = tolerance;
			process_parameters.large_add_point_distance_tolerance = 2.0f * tolerance;
			process_parameters.large_move_point_distance_tolerance = 4.0f * tolerance;
			process_parameters.add_triangle_normal_angle_tolerance = 1.0f / 8.0f;
			process_parameters.merge_plane_normal_angle_tolerance = 1.0f / 4.0f;
			process_parameters.node_weight_epsilon = 1.0f / 64.0f;
			process_parameters.plane_builder_flags = 0;
			process_parameters.tiny_geometry_size = 1.0f / 256.0f;
			process_parameters.large_geometry_size = 1.0f / 16.0f;
			process_parameters.merge_plane_tolerance_scale = 1.0f;
		}

		success = success && geometry.process(&process_parameters);
	}

	if (success && !geometry.organize(FLAG(_connected_geometry_organize_sort_by_section_bit) | FLAG(_connected_geometry_organize_separate_vertices_by_section_bit) | FLAG(_connected_geometry_organize_separate_vertices_by_material_bit), NULL, NULL, NULL, NULL))
	{
		success = false;
	}

	if (success)
	{
		success = success && render_geometry.process(RENDER_MODEL_DEFINITION_TAG);
	}

	if (success)
	{
		connected_geometry_summary summary;
		render_geometry_summary render_summary;

		geometry.report_summary(&summary);
		render_geometry.report_summary(&render_summary);

		printf("\n=== writing out render model '%s':\n", tag_get_name(tag_index));
		printf("    %d materials, %d nodes and %d markers,\n", summary.material_count, summary.node_count, summary.marker_count);
		printf("    %d vertices, %d points and %d triangles.\n", summary.vertex_count, summary.point_count, summary.triangle_count);
		printf("    %d regions, %d permutations at %d LOD levels.\n", summary.region_count, summary.permutation_count, summary.LOD_count);
		printf("    %d sections, %d will cast shadows.\n", render_summary.section_count, render_summary.valid_shadow_manifold_count);
		if (render_summary.invalid_shadow_manifold_count > 0)
		{
			printf("    (%d sections had shadow manifold errors!)\n", render_summary.invalid_shadow_manifold_count);
		}

		tag_import_end(&render_model->import_info);
		render_geometry.write_to_render_model_tag(render_model);
	}

	csstrnzcpy(name, tag_name_strip_path(directory_name), sizeof(name));
	report_state.write_to_vrml_file(name);
	if (success)
	{
		report_state.write_to_tag(false, &render_model->errors);
	}

	return success;
}

void import_render_model_overwrite(char **arguments)
{
	match_vassert(THIS_FILE, 402, false, "this command is only supported in the symbols build");
}

void extract_render_model_data(char **arguments)
{
	long tag_index = tag_load(RENDER_MODEL_DEFINITION_TAG, arguments[0], 3);

	if (tag_index != NONE)
	{
		render_model_definition *render_model = render_model_definition_get(tag_index);
		tag_import_info *import_info = TAG_BLOCK_GET_ELEMENT(&render_model->import_info, 0, tag_import_info);

		printf("name.......... \"%s\"\n", render_model->name);
		printf("build number.. %d\n", import_info->build);
		printf("version....... %s\n", import_info->version);
		printf("date.......... %s\n", import_info->import_date);
		printf("user.......... %s\n", import_info->culprit);
		printf("time.......... %s\n", import_info->import_time);
		printf("files......... %d\n", import_info->files.count);

		for (long file_index = 0; file_index < import_info->files.count; file_index++)
		{
			tag_import_file *import_file = TAG_BLOCK_GET_ELEMENT(&import_info->files, file_index, tag_import_file);
			char path[256];
			file_reference file;
			unsigned long error_code;

			printf("\n");
			printf("extracting \"%s\"\n", import_file->path);
			printf("    modification date.. %s\n", import_file->modification_date);
			printf("    checksum (CRC32)... %d\n", import_file->checksum);
			printf("    size............... %d bytes\n", import_file->size);
			printf("    compressed size.... %d bytes\n", import_file->zipped_data.size);

			_snprintf(path, sizeof(path), "temp\\%s", tag_name_strip_path(import_file->path));
			file_reference_create_from_path(&file, path, false);
			if (file_create(&file) &&
				file_open(&file, FLAG(_permission_write_bit), &error_code) &&
				tag_import_extract_to_file(&render_model->import_info, file_index, &file))
			{
				printf("    done.\n");
			}
			else
			{
				printf("    FAILED!!\n");
			}
			file_close(&file);
		}
	}
	else
	{
		printf("can't find \"%s\"\n", arguments[0]);
	}
}
