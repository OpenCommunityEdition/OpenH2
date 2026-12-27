/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "errors/error_report.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "physics/collision_model_definitions.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tag_files/tag_import_definitions.h"
#include "tool/bulk_import/bulk_import_framework.h"
#include "tool/geometry/collision_geometry/collision_geometry.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"
#include "tool/geometry/intermediate_geometry/intermediate_geometry.h"
#include "tool/skeletons/intermediate_skeleton.h"
#include "tool/tool.h"
#include "architect/h2alang/h2alang.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE ".\\geometry\\import_collision_model.cpp"

enum
{
	_import_collision_model_verbose_bit = 0
};

/* ---------- prototypes */

static bool import_single_collision_model(unsigned long flags, wchar_t const *name);
bool load_collision_model_geometry(s_file_reference const *directory, connected_geometry *geometry, bool verbose, collision_model_definition *collision_model);
static bool import_collision_model_from_directory(unsigned long flags, long tag_index, wchar_t const *directory_name, s_file_reference const *directory);
void write_collision_model_flags(connected_geometry const *geometry, array_template<collision_geometry> const *section_geometries, collision_model_definition *collision_model);
void write_collision_model_materials(connected_geometry const *geometry, array_template<long> *material_remapping, collision_model_definition *collision_model);
void write_collision_model_regions(connected_geometry const *geometry, collision_model_definition *collision_model);
void write_collision_model_nodes(connected_geometry const *geometry, collision_model_definition *collision_model);
void write_collision_model_geometry(connected_geometry const *geometry, array_template<collision_geometry> const *section_geometries, array_template<bool> const *section_valid, array_template<long> const *material_remapping, collision_model_definition *collision_model);
void write_collision_model_pathfinding_spheres(connected_geometry const *geometry, collision_model_definition *collision_model);

/* ---------- code */

bool load_collision_model_geometry(s_file_reference const *directory, connected_geometry *geometry, bool verbose, collision_model_definition *collision_model)
{
	connected_geometry_load_parameters parameters;
	bool success = true;

	csmemset(&parameters, 0, sizeof(parameters));
	parameters.forced_geometry_classification = 1;
	parameters.flags = FLAG(_connected_geometry_load_sections_bit) |
		FLAG(_connected_geometry_load_sections_by_node_bit) |
		FLAG(_connected_geometry_load_collision_bit);
	intermediate_geometry_load_directory(directory, geometry, verbose, &parameters, &collision_model->import_info);

	if (geometry->intermediate_geometry_failed_count > 0)
	{
		error(_error_silent, c_string_resource(3357).c_str()); // "### ERROR failed to load at least one intermediate geometry"
	}

	if (geometry->intermediate_geometry_count == 0)
	{
		char directory_name[256];

		file_reference_get_directory(directory, directory_name);
		error(_error_silent, c_string_resource(3358).c_str(), c_string_converter(directory_name).get_wide()); // "### ERROR couldn't load any intermediate geometries from directory '%s'"
		success = false;
	}

	return success;
}

void import_collision_model(wchar_t **arguments)
{
	unsigned long flags = 0;

	import_single_collision_model(flags, arguments[0]);
}

static bool import_single_collision_model(unsigned long flags, wchar_t const *name)
{
	bool success = true;
	s_file_reference data_directory;
	wchar_t tag_path[256];
	wchar_t tag_name[256];

	if (tool_build_paths(name, "collision", &data_directory, tag_path, tag_name))
	{
		long tag_index = NONE;

		char tag_path_char[260];

		if (!WideCharToMultiByte(CP_UTF8, 0, tag_path, -1, tag_path_char, sizeof(tag_path_char), NULL, NULL))
		{
			match_assert(THIS_FILE, 356, false);
		}

		tag_index = tag_load(COLLISION_MODEL_DEFINITION_TAG, tag_path_char, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit));
		if (tag_index != NONE)
		{
			collision_model_definition *collision_model = (collision_model_definition *)tag_get(COLLISION_MODEL_DEFINITION_TAG, tag_index);

			if (tag_import_check_previous_version(&collision_model->import_info) &&
				tool_import_files_needed(&collision_model->import_info, intermediate_geometry_import_definitions, k_intermediate_geometry_import_definition_count, &data_directory))
			{
			}
			else
			{
				success = false;
			}

			tag_unload(tag_index);
		}

		if (success)
		{
			tag_index = tag_new(COLLISION_MODEL_DEFINITION_TAG, tag_path_char);
			if (tag_index != NONE)
			{
				if (tool_can_save_tag(tag_index, false))
				{
					success = success && import_collision_model_from_directory(flags, tag_index, tag_path, &data_directory);

					if (success)
					{
						tag_save(tag_index);
					}
					else
					{
						error(_error_silent, c_string_resource(3359).c_str(), c_string_converter(tag_name).get_wide()); // "### ERROR unable to import collision model '%s'"
						success = false;
					}
				}
				else
				{
					error(_error_silent, c_string_resource(3360).c_str(), c_string_converter(tag_name).get_wide()); // "### ERROR collision model '%s' is not writable (is it checked out from sourcesafe?)"
					success = false;
				}

				tag_unload(tag_index);
			}
			else
			{
				error(_error_silent, c_string_resource(3361).c_str(), c_string_converter(tag_name).get_wide()); // "### ERROR unable to create collision model '%s'"
				success = false;
			}
		}
	}
	else
	{
		error(_error_silent, c_string_resource(3362).c_str(), name); // "### ERROR unable to find 'collision' data directory for '%s'"
		success = false;
	}

	return success;
}

static bool import_collision_model_from_directory(unsigned long flags, long tag_index, wchar_t const *directory_name, s_file_reference const *directory)
{
	bool success = true;
	bool verbose = TEST_FLAG(flags, _import_collision_model_verbose_bit);
	collision_model_definition *collision_model = (collision_model_definition *)tag_get(COLLISION_MODEL_DEFINITION_TAG, tag_index);
	error_report_state error_state(verbose);
	connected_geometry geometry;
	array_template<bool> collision_geometry_success;
	array_template<collision_geometry> collision_geometry_array;
	long unused = 0; // so in the original

	tool_progress_set_persistent(verbose);

	success = success && tag_import_begin(&collision_model->import_info);
	if (success)
	{
		wchar_t name_wide[260];

		if (!MultiByteToWideChar(CP_UTF8, 0, tag_get_name(tag_index), -1, name_wide, NUMBEROF(name_wide)))
		{
			match_assert(THIS_FILE, 82, false);
		}

		geometry.setup(name_wide, directory_name, global_identity_orientation, &error_state, (verbose ? FLAG(_connected_geometry_parameter_verbose_bit) : 0) | FLAG(_connected_geometry_parameter_ignore_LODs_bit));
	}
	if (success)
	{
		success = success && load_collision_model_geometry(directory, &geometry, verbose, collision_model);
	}

	success = success && geometry.build();

	if (success)
	{
		connected_geometry_process_parameters parameters;

		csmemset(&parameters, 0, sizeof(parameters));
		parameters.flags = FLAG(_connected_geometry_process_transform_points_node_relative_bit) |
			FLAG(_connected_geometry_process_weld_points_bit) |
			FLAG(_connected_geometry_process_build_edges_bit) |
			FLAG(_connected_geometry_process_remove_degenerate_triangles_bit) |
			FLAG(_connected_geometry_process_build_planes_bit) |
			FLAG(_connected_geometry_process_compute_world_bounds_bit) |
			FLAG(_connected_geometry_process_remove_duplicate_markers_bit);
		parameters.point_precise_position_tolerance = 1.0f / 4096.0f;
		parameters.point_coarse_position_tolerance = 1.0f / 1024.0f;
		parameters.point_node_weight_tolerance = 1.0f / 256.0f;
		parameters.plane_builder_flags = 3;
		parameters.tiny_geometry_size = 1.0f / 256.0f;
		parameters.tiny_add_point_distance_tolerance = 1.0f / 2048.0f;
		parameters.tiny_move_point_distance_tolerance = 1.0f / 1024.0f;
		parameters.large_geometry_size = 1.0f / 16.0f;
		parameters.large_add_point_distance_tolerance = 1.0f / 512.0f;
		parameters.large_move_point_distance_tolerance = 1.0f / 128.0f;
		parameters.add_triangle_normal_angle_tolerance = 0.5f;
		parameters.merge_plane_normal_angle_tolerance = 1.0f;
		parameters.merge_plane_tolerance_scale = 1.0f;
		parameters.node_weight_epsilon = 1.0f / 64.0f;

		success = success && geometry.process(&parameters);
	}

	if (success)
	{
		collision_geometry_success.resize(geometry.sections.count);
		collision_geometry_array.resize(geometry.sections.count);

		for (long section_index = 0; section_index < geometry.sections.count; section_index++)
		{
			connected_section const *section = geometry.sections.get_element(section_index);
			collision_geometry *section_geometry = collision_geometry_array.get_element(section_index);
			unsigned long parameter_flags = 0;

			if (verbose)
			{
				wprintf(c_string_resource(3346).c_str(), section_index, c_string_converter(section->name).get_wide()); // "--- section #%d (%s)\n"
			}

			section_geometry->setup(&geometry, section_index, &error_state, parameter_flags);
			if (section_geometry->build_bsp3d() &&
				section_geometry->build_collision_geometry() &&
				section_geometry->reduce_collision_geometry() &&
				section_geometry->build_collision_bsp())
			{
				collision_geometry_success.element(section_index) = true;
			}
			else
			{
				error(_error_silent, c_string_resource(3347).c_str(), section_index, c_string_converter(section->name).get_wide()); // "### ERROR unable to construct collision geometry for section #%d (%s)"

				for (long other_section_index = 0; other_section_index < geometry.sections.count; other_section_index++)
				{
					connected_section const *other_section = geometry.sections.get_element(other_section_index);

					if (other_section_index != section_index &&
						other_section->node_index == section->node_index &&
						other_section->region_index != section->region_index)
					{
						connected_node const *node = geometry.nodes.get_element(section->node_index);
						connected_region const *region = geometry.regions.get_element(section->region_index);
						connected_region const *other_region = geometry.regions.get_element(other_section->region_index);

						// "    (this may be because the geometry for this node was split into multiple sections..."
						error(_error_silent, c_string_resource(3348).c_str());
						// "    ... did you mean to split node %s between regions %s and %s?)"
						error(_error_silent, c_string_resource(3349).c_str(), c_string_converter(node->name).get_wide(), c_string_converter(region->name).get_wide(), c_string_converter(other_region->name).get_wide());
					}
				}
			}
		}
	}

	if (success)
	{
		connected_geometry_summary connected_summary;
		collision_geometry_summary collision_summary;
		long valid_section_count = 0;

		geometry.report_summary(&connected_summary);
		csmemset(&collision_summary, 0, sizeof(collision_summary));

		for (long geometry_index = 0; geometry_index < geometry.sections.count; geometry_index++)
		{
			if (collision_geometry_success.element(geometry_index))
			{
				collision_geometry_summary section_summary;

				valid_section_count++;
				collision_geometry_array.element(geometry_index).report_summary(&section_summary);
				collision_summary.plane_count += section_summary.plane_count;
				collision_summary.bsp3d_node_count += section_summary.bsp3d_node_count;
				collision_summary.leaf_count += section_summary.leaf_count;
				collision_summary.surface_count += section_summary.surface_count;
				collision_summary.edge_count += section_summary.edge_count;
				collision_summary.vertex_count += section_summary.vertex_count;
				collision_summary.bsp2d_reference_count += section_summary.bsp2d_reference_count;
				collision_summary.bsp2d_node_count += section_summary.bsp2d_node_count;
				success = success && collision_geometry_array.element(geometry_index).valid_for_tag();
			}
		}

		wprintf(c_string_resource(3350).c_str(), c_string_converter(tag_get_name(tag_index)).get_wide()); // "\n=== writing out collision model '%s':\n"
		wprintf(c_string_resource(3351).c_str(), connected_summary.material_count, connected_summary.node_count, connected_summary.marker_count); // "    %d materials, %d nodes and %d markers,\n"
		wprintf(c_string_resource(3352).c_str(), connected_summary.vertex_count, connected_summary.point_count, connected_summary.triangle_count); // "    %d vertices, %d points and %d triangles.\n"
		wprintf(c_string_resource(3353).c_str(), connected_summary.region_count, connected_summary.permutation_count); // "    %d regions, %d permutations.\n"
		wprintf(c_string_resource(3354).c_str(), valid_section_count); // "    %d collision geometries:\n"
		wprintf(c_string_resource(3355).c_str(), collision_summary.plane_count, collision_summary.bsp3d_node_count, collision_summary.leaf_count); // "        %d planes, %d nodes, %d leaves,\n"
		wprintf(c_string_resource(3356).c_str(), collision_summary.surface_count, collision_summary.edge_count, collision_summary.vertex_count); // "        %d surfaces, %d edges, %d vertices.\n"
	}

	if (success)
	{
		tag_import_end(&collision_model->import_info);
	}

	if (success)
	{
		array_template<long> connected_material_remap_table;

		write_collision_model_flags(&geometry, &collision_geometry_array, collision_model);
		write_collision_model_materials(&geometry, &connected_material_remap_table, collision_model);
		write_collision_model_regions(&geometry, collision_model);
		write_collision_model_nodes(&geometry, collision_model);
		write_collision_model_pathfinding_spheres(&geometry, collision_model);
		write_collision_model_geometry(&geometry, &collision_geometry_array, &collision_geometry_success, &connected_material_remap_table, collision_model);
	}

	char vrml_name[256];
	char tag_path_char[260];

	if (!WideCharToMultiByte(CP_UTF8, 0, directory_name, -1, tag_path_char, sizeof(tag_path_char), NULL, NULL))
	{
		match_assert(THIS_FILE, 291, false);
	}

	csstrnzcpy(vrml_name, tag_name_strip_path(tag_path_char), sizeof(vrml_name));
	csstrnzcat(vrml_name, " collision", sizeof(vrml_name));
	error_state.write_to_vrml_file(vrml_name);
	if (success)
	{
		error_state.write_to_tag(false, &collision_model->errors);
	}

	return success;
}

void import_collision_model_verbose(wchar_t **arguments)
{
	unsigned long flags = FLAG(_import_collision_model_verbose_bit);

	import_single_collision_model(flags, arguments[0]);
}

void write_collision_model_materials(connected_geometry const *geometry, array_template<long> *material_remapping, collision_model_definition *collision_model)
{
	material_remapping->resize_fill(geometry->materials.count, NONE);
	tag_block_delete_all_elements(&collision_model->materials);

	for (long material_index = 0; material_index < geometry->materials.count; material_index++)
	{
		connected_material const *material = geometry->materials.get_element(material_index);

		if (TEST_FLAG(material->flags, _connected_material_collision_bit))
		{
			long collision_material_index = tool_tag_block_add_element(THIS_FILE, 470, &collision_model->materials);
			collision_model_material *collision_material = TAG_BLOCK_GET_ELEMENT(&collision_model->materials, collision_material_index, collision_model_material);

			char name_char[260];

			if (!WideCharToMultiByte(CP_UTF8, 0, material->name, -1, name_char, sizeof(name_char), NULL, NULL))
			{
				match_assert(THIS_FILE, 477, false);
			}

			collision_material->name = string_id_new(name_char);
			material_remapping->element(material_index) = collision_material_index;
		}
	}
}

void write_collision_model_flags(connected_geometry const *geometry, array_template<collision_geometry> const *section_geometries, collision_model_definition *collision_model)
{
	match_assert(THIS_FILE, 496, collision_model);

	collision_model->flags = 0;

	for (long section_index = 0; section_index < section_geometries->count; section_index++)
	{
		if (section_geometries->get_element(section_index)->has_open_edges())
		{
			if (!TEST_FLAG(collision_model->flags, _collision_model_contains_open_edges_bit))
			{
				error(_error_silent, c_string_resource(3364).c_str()); // "### WARNING there are open edges in this collision model"
				SET_FLAG(collision_model->flags, _collision_model_contains_open_edges_bit, true);
			}
		}
	}
}

void write_collision_model_regions(connected_geometry const *geometry, collision_model_definition *collision_model)
{
	match_assert(THIS_FILE, 521, geometry);
	match_assert(THIS_FILE, 522, collision_model);

	tool_tag_block_resize(THIS_FILE, 524, &collision_model->regions, geometry->regions.count);

	for (long region_index = 0; region_index < geometry->regions.count; region_index++)
	{
		connected_region const *region = geometry->regions.get_element(region_index);
		collision_model_region *collision_region = TAG_BLOCK_GET_ELEMENT(&collision_model->regions, region_index, collision_model_region);
		long permutation_index;

		char name_char[260];

		if (!WideCharToMultiByte(CP_UTF8, 0, region->name, -1, name_char, sizeof(name_char), NULL, NULL))
		{
			match_assert(THIS_FILE, 535, false);
		}

		collision_region->name = string_id_new(name_char);

		tool_tag_block_resize(THIS_FILE, 539, &collision_region->permutations, region->permutations.count);

		for (permutation_index = 0; permutation_index < region->permutations.count; permutation_index++)
		{
			connected_permutation const *permutation = region->permutations.get_element(permutation_index);
			collision_model_permutation *collision_permutation = TAG_BLOCK_GET_ELEMENT(&collision_region->permutations, permutation_index, collision_model_permutation);

			char name_char[260];

			if (!WideCharToMultiByte(CP_UTF8, 0, permutation->name, -1, name_char, sizeof(name_char), NULL, NULL))
			{
				match_assert(THIS_FILE, 549, false);
			}

			collision_permutation->name = string_id_new(name_char);
		}
	}
}

void write_collision_model_nodes(connected_geometry const *geometry, collision_model_definition *collision_model)
{
	match_assert(THIS_FILE, 564, geometry);
	match_assert(THIS_FILE, 565, collision_model);

	tool_tag_block_resize(THIS_FILE, 567, &collision_model->nodes, geometry->nodes.count);

	for (long node_index = 0; node_index < geometry->nodes.count; node_index++)
	{
		connected_node const *node = geometry->nodes.get_element(node_index);
		collision_model_node *collision_node = TAG_BLOCK_GET_ELEMENT(&collision_model->nodes, node_index, collision_model_node);

		char name_char[260];

		if (!WideCharToMultiByte(CP_UTF8, 0, node->name, -1, name_char, sizeof(name_char), NULL, NULL))
		{
			match_assert(THIS_FILE, 578, false);
		}

		collision_node->name = string_id_new(name_char);
		collision_node->parent_node_index = (short)node->parent_node_index;
		collision_node->first_child_node_index = (short)node->first_child_node_index;
		collision_node->next_sibling_node_index = (short)node->next_sibling_node_index;
	}
}

void write_collision_model_geometry(connected_geometry const *geometry, array_template<collision_geometry> const *section_geometries, array_template<bool> const *section_valid, array_template<long> const *material_remapping, collision_model_definition *collision_model)
{
	match_assert(THIS_FILE, 597, collision_model);

	for (long section_index = 0; section_index < geometry->sections.count; section_index++)
	{
		if (section_valid->element(section_index))
		{
			connected_section const *section = geometry->sections.get_element(section_index);
			collision_model_region *region = TAG_BLOCK_GET_ELEMENT(&collision_model->regions, section->region_index, collision_model_region);
			collision_model_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, section->permutation_index, collision_model_permutation);
			long bsp_index = tool_tag_block_add_element(THIS_FILE, 610, &permutation->bsps);
			collision_model_bsp *bsp = TAG_BLOCK_GET_ELEMENT(&permutation->bsps, bsp_index, collision_model_bsp);

			match_assert(THIS_FILE, 613, section->node_index>=0 && section->node_index<geometry->nodes.count);

			bsp->node_index = (short)section->node_index;
			section_geometries->get_element(section_index)->write_to_tag(&bsp->bsp, material_remapping);
		}
	}
}

void write_collision_model_pathfinding_spheres(connected_geometry const *geometry, collision_model_definition *collision_model)
{
	bool deleted_old_spheres = false;

	match_assert(THIS_FILE, 632, geometry);
	match_assert(THIS_FILE, 633, collision_model);

	for (long marker_index = 0; marker_index < geometry->markers.count; marker_index++)
	{
		connected_marker const *marker = geometry->markers.get_element(marker_index);

		if (marker->orientation.scale > 0.0f)
		{
			if (!deleted_old_spheres)
			{
				tag_block_delete_all_elements(&collision_model->pathfinding_spheres);
				deleted_old_spheres = true;
			}

			long sphere_index = tool_tag_block_add_element(THIS_FILE, 649, &collision_model->pathfinding_spheres);
			collision_model_pathfinding_sphere *sphere = TAG_BLOCK_GET_ELEMENT(&collision_model->pathfinding_spheres, sphere_index, collision_model_pathfinding_sphere);

			sphere->node_index = (short)marker->node_index;
			sphere->center = marker->orientation.translation;
			sphere->radius = marker->orientation.scale;

			if (wcsstr(marker->name, L"vehicle"))
			{
				SET_FLAG(sphere->flags, _collision_model_pathfinding_sphere_vehicle_only_bit, true);
			}

			if (wcsstr(marker->name, L"open"))
			{
				SET_FLAG(sphere->flags, _collision_model_pathfinding_sphere_remains_when_open_bit, true);
			}

			if (wcsstr(marker->name, L"sectors"))
			{
				SET_FLAG(sphere->flags, _collision_model_pathfinding_sphere_with_sectors_bit, true);
			}
		}
	}
}

bool import_collision_model_from_path(wchar_t const *directory_name, wchar_t const *name, wchar_t const *message)
{
	wchar_t input_path[512];
	wchar_t *input_ptr[1];

	input_ptr[0] = input_path;
	csnzprintf(input_path, NUMBEROF(input_path), L"%s\\%s", directory_name, name);
	import_collision_model(input_ptr);

	return true;
}

void bulk_collision(wchar_t **arguments)
{
	bulk_import(arguments[0], import_collision_model_from_path);
}
