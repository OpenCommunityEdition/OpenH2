/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "errors/error_report.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "physics/collision_model_definitions.h"
#include "tag_files/files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tag_files/tag_import_definitions.h"
#include "tool/bulk_import/bulk_import_framework.h"
#include "tool/geometry/collision_geometry/collision_geometry.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"
#include "tool/geometry/intermediate_geometry/intermediate_geometry.h"
#include "tool/skeletons/intermediate_skeleton.h"
#include "tool/tool.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE ".\\geometry\\import_collision_model.cpp"

enum
{
	_import_collision_model_verbose_bit = 0
};

/* ---------- prototypes */

static bool import_single_collision_model(char const *name, long flags);
bool load_collision_model_geometry(s_file_reference const *directory, connected_geometry *geometry, bool verbose, collision_model_definition *collision_model);
static bool import_collision_model_from_directory(long flags, long tag_index, char const *directory_name, s_file_reference const *directory);
void write_collision_model_flags(connected_geometry const *geometry, array_template<collision_geometry> const *section_geometries, collision_model_definition *collision_model);
void write_collision_model_materials(connected_geometry const *geometry, array_template<long> *material_remapping, collision_model_definition *collision_model);
void write_collision_model_regions(connected_geometry const *geometry, collision_model_definition *collision_model);
void write_collision_model_nodes(connected_geometry const *geometry, collision_model_definition *collision_model);
void write_collision_model_geometry(connected_geometry const *geometry, array_template<collision_geometry> const *section_geometries, array_template<bool> const *section_valid, array_template<long> const *material_remapping, collision_model_definition *collision_model);
void write_collision_model_pathfinding_spheres(connected_geometry const *geometry, collision_model_definition *collision_model);

/* ---------- code */

bool load_collision_model_geometry(s_file_reference const *directory, connected_geometry *geometry, bool verbose, collision_model_definition *collision_model)
{
	bool success = true;
	connected_geometry_load_parameters parameters;

	csmemset(&parameters, 0, sizeof(parameters));
	parameters.forced_geometry_classification = 1;
	parameters.flags = FLAG(_connected_geometry_load_sections_bit) |
		FLAG(_connected_geometry_load_sections_by_node_bit) |
		FLAG(_connected_geometry_load_collision_bit);
	intermediate_geometry_load_directory(directory, geometry, verbose, &parameters, &collision_model->import_info);

	if (geometry->intermediate_geometry_failed_count > 0)
	{
		error(_error_silent, "### ERROR failed to load at least one intermediate geometry");
	}

	if (geometry->intermediate_geometry_count == 0)
	{
		char directory_name[256];

		file_reference_get_name(directory, FLAG(_name_directory_bit), directory_name);
		error(_error_silent, "### ERROR couldn't load any intermediate geometries from directory '%s'", directory_name);
		success = false;
	}

	return success;
}

void write_collision_model_flags(connected_geometry const *geometry, array_template<collision_geometry> const *section_geometries, collision_model_definition *collision_model)
{
	match_assert(THIS_FILE, 476, collision_model);

	collision_model->flags = 0;

	for (long section_index = 0; section_index < section_geometries->count; section_index++)
	{
		if (section_geometries->get_element(section_index)->has_open_edges())
		{
			if (!TEST_FLAG(collision_model->flags, _collision_model_contains_open_edges_bit))
			{
				error(_error_silent, "### WARNING there are open edges in this collision model");
				collision_model->flags |= FLAG(_collision_model_contains_open_edges_bit);
			}
		}
	}
}

void write_collision_model_regions(connected_geometry const *geometry, collision_model_definition *collision_model)
{
	match_assert(THIS_FILE, 501, geometry);
	match_assert(THIS_FILE, 502, collision_model);

	tool_tag_block_resize(THIS_FILE, 504, &collision_model->regions, geometry->regions.count);

	for (long region_index = 0; region_index < geometry->regions.count; region_index++)
	{
		connected_region const *region = geometry->regions.get_element(region_index);
		collision_model_region *collision_region = TAG_BLOCK_GET_ELEMENT(&collision_model->regions, region_index, collision_model_region);

		collision_region->name = string_id_new(region->name);

		tool_tag_block_resize(THIS_FILE, 514, &collision_region->permutations, region->permutations.count);

		for (long permutation_index = 0; permutation_index < region->permutations.count; permutation_index++)
		{
			connected_permutation const *permutation = region->permutations.get_element(permutation_index);
			collision_model_permutation *collision_permutation = TAG_BLOCK_GET_ELEMENT(&collision_region->permutations, permutation_index, collision_model_permutation);

			collision_permutation->name = string_id_new(permutation->name);
		}
	}
}

void write_collision_model_nodes(connected_geometry const *geometry, collision_model_definition *collision_model)
{
	match_assert(THIS_FILE, 534, geometry);
	match_assert(THIS_FILE, 535, collision_model);

	tool_tag_block_resize(THIS_FILE, 537, &collision_model->nodes, geometry->nodes.count);

	for (long node_index = 0; node_index < geometry->nodes.count; node_index++)
	{
		connected_node const *node = geometry->nodes.get_element(node_index);
		collision_model_node *collision_node = TAG_BLOCK_GET_ELEMENT(&collision_model->nodes, node_index, collision_model_node);

		collision_node->name = string_id_new(node->name);
		collision_node->parent_node_index = (short)node->parent_node_index;
		collision_node->first_child_node_index = (short)node->first_child_node_index;
		collision_node->next_sibling_node_index = (short)node->next_sibling_node_index;
	}
}

void write_collision_model_geometry(connected_geometry const *geometry, array_template<collision_geometry> const *section_geometries, array_template<bool> const *section_valid, array_template<long> const *material_remapping, collision_model_definition *collision_model)
{
	match_assert(THIS_FILE, 562, collision_model);

	for (long section_index = 0; section_index < geometry->sections.count; section_index++)
	{
		if (section_valid->element(section_index))
		{
			connected_section const *section = geometry->sections.get_element(section_index);
			collision_model_region *region = TAG_BLOCK_GET_ELEMENT(&collision_model->regions, section->region_index, collision_model_region);
			collision_model_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, section->permutation_index, collision_model_permutation);
			long bsp_index = tool_tag_block_add_element(THIS_FILE, 575, &permutation->bsps);
			collision_model_bsp *bsp = TAG_BLOCK_GET_ELEMENT(&permutation->bsps, bsp_index, collision_model_bsp);

			match_assert(THIS_FILE, 578, section->node_index>=0 && section->node_index<geometry->nodes.count);

			bsp->node_index = (short)section->node_index;
			section_geometries->element(section_index).write_to_tag(&bsp->bsp, material_remapping);
		}
	}
}

void write_collision_model_pathfinding_spheres(connected_geometry const *geometry, collision_model_definition *collision_model)
{
	bool deleted_old_spheres = false;

	match_assert(THIS_FILE, 597, geometry);
	match_assert(THIS_FILE, 598, collision_model);

	for (long marker_index = 0; marker_index < geometry->markers.count; marker_index++)
	{
		connected_marker const *marker = geometry->markers.get_element(marker_index);

		if (marker->orientation.scale > 0.0f)
		{
			long sphere_index;
			collision_model_pathfinding_sphere *sphere;

			if (!deleted_old_spheres)
			{
				tag_block_delete_all_elements(&collision_model->pathfinding_spheres);
				deleted_old_spheres = true;
			}

			sphere_index = tool_tag_block_add_element(THIS_FILE, 614, &collision_model->pathfinding_spheres);
			sphere = TAG_BLOCK_GET_ELEMENT(&collision_model->pathfinding_spheres, sphere_index, collision_model_pathfinding_sphere);
			sphere->node_index = (short)marker->node_index;
			sphere->center = marker->orientation.translation;
			sphere->radius = marker->orientation.scale;

			if (strstr(marker->name, "vehicle"))
			{
				sphere->flags |= FLAG(_collision_model_pathfinding_sphere_vehicle_only_bit);
			}

			if (strstr(marker->name, "open"))
			{
				sphere->flags |= FLAG(_collision_model_pathfinding_sphere_remains_when_open_bit);
			}

			if (strstr(marker->name, "sectors"))
			{
				sphere->flags |= FLAG(_collision_model_pathfinding_sphere_with_sectors_bit);
			}
		}
	}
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
			long collision_material_index = tool_tag_block_add_element(THIS_FILE, 455, &collision_model->materials);
			collision_model_material *collision_material = TAG_BLOCK_GET_ELEMENT(&collision_model->materials, collision_material_index, collision_model_material);

			collision_material->name = string_id_new(material->name);
			material_remapping->element(material_index) = collision_material_index;
		}
	}
}

static bool import_collision_model_from_directory(long flags, long tag_index, char const *directory_name, s_file_reference const *directory)
{
	bool success;
	bool verbose = TEST_FLAG(flags, _import_collision_model_verbose_bit);
	collision_model_definition *collision_model = (collision_model_definition *)tag_get(COLLISION_MODEL_DEFINITION_TAG, tag_index);
	error_report_state error_state(verbose);
	connected_geometry geometry;
	array_template<bool> collision_geometry_success;
	array_template<collision_geometry> collision_geometry_array;
	char vrml_name[256];

	tool_progress_set_persistent(verbose);

	success = tag_import_begin(&collision_model->import_info);
	if (success)
	{
		geometry.setup(tag_get_name(tag_index), directory_name, global_identity_orientation, &error_state, (verbose ? FLAG(_connected_geometry_parameter_verbose_bit) : 0) | FLAG(_connected_geometry_parameter_ignore_LODs_bit));

		success = load_collision_model_geometry(directory, &geometry, verbose, collision_model);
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

		if (success)
		{
			long valid_section_count;
			connected_geometry_summary connected_summary;
			collision_geometry_summary collision_summary;

			collision_geometry_success.resize_fill(geometry.sections.count, 0);
			collision_geometry_array.resize_fill(geometry.sections.count, 0);

			for (long section_index = 0; section_index < geometry.sections.count; section_index++)
			{
				connected_section const *section = geometry.sections.get_element(section_index);
				collision_geometry *section_geometry = collision_geometry_array.get_element(section_index);

				if (verbose)
				{
					printf("--- section #%d (%s)\n", section_index, section->name);
				}

				section_geometry->setup(&geometry, section_index, &error_state, 0);
				if (section_geometry->build_bsp3d() &&
					section_geometry->build_collision_geometry() &&
					section_geometry->reduce_collision_geometry() &&
					section_geometry->build_collision_bsp())
				{
					collision_geometry_success.element(section_index) = true;
				}
				else
				{
					error(_error_silent, "### ERROR unable to construct collision geometry for section #%d (%s)", section_index, section->name);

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

							error(_error_silent, "    (this may be because the geometry for this node was split into multiple sections...");
							error(_error_silent, "    ... did you mean to split node %s between regions %s and %s?)", node->name, region->name, other_region->name);
						}
					}
				}
			}

			valid_section_count = 0;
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

			printf("\n=== writing out collision model '%s':\n", tag_get_name(tag_index));
			printf("    %d materials, %d nodes and %d markers,\n", connected_summary.material_count, connected_summary.node_count, connected_summary.marker_count);
			printf("    %d vertices, %d points and %d triangles.\n", connected_summary.vertex_count, connected_summary.point_count, connected_summary.triangle_count);
			printf("    %d regions, %d permutations.\n", connected_summary.region_count, connected_summary.permutation_count);
			printf("    %d collision geometries:\n", valid_section_count);
			printf("        %d planes, %d nodes, %d leaves,\n", collision_summary.plane_count, collision_summary.bsp3d_node_count, collision_summary.leaf_count);
			printf("        %d surfaces, %d edges, %d vertices.\n", collision_summary.surface_count, collision_summary.edge_count, collision_summary.vertex_count);

			if (success)
			{
				tag_import_end(&collision_model->import_info);

				array_template<long> connected_material_remap_table;

				write_collision_model_flags(&geometry, &collision_geometry_array, collision_model);
				write_collision_model_materials(&geometry, &connected_material_remap_table, collision_model);
				write_collision_model_regions(&geometry, collision_model);
				write_collision_model_nodes(&geometry, collision_model);
				write_collision_model_pathfinding_spheres(&geometry, collision_model);
				write_collision_model_geometry(&geometry, &collision_geometry_array, &collision_geometry_success, &connected_material_remap_table, collision_model);
			}
		}
	}

	csstrnzcpy(vrml_name, tag_name_strip_path(directory_name), sizeof(vrml_name));
	csstrnzcat(vrml_name, " collision", sizeof(vrml_name));
	error_state.write_to_vrml_file(vrml_name);
	if (success)
	{
		error_state.write_to_tag(false, &collision_model->errors);
	}

	return success;
}

static bool import_single_collision_model(char const *name, long flags)
{
	bool success = true;
	s_file_reference data_directory;
	char tag_path[256];
	char tag_name[256];

	if (tool_build_paths(name, "collision", &data_directory, tag_path, tag_name))
	{
		long tag_index = tag_load(COLLISION_MODEL_DEFINITION_TAG, tag_name, 7);

		if (tag_index != NONE)
		{
			collision_model_definition *collision_model = (collision_model_definition *)tag_get(COLLISION_MODEL_DEFINITION_TAG, tag_index);

			if (!tag_import_check_previous_version(&collision_model->import_info) ||
				!tool_import_files_needed(&collision_model->import_info, intermediate_geometry_import_definitions, k_intermediate_geometry_import_definition_count, &data_directory))
			{
				success = false;
			}

			tag_unload(tag_index);
		}

		if (success)
		{
			tag_index = tag_new(COLLISION_MODEL_DEFINITION_TAG, tag_name);
			if (tag_index != NONE)
			{
				if (tool_can_save_tag(tag_index, false))
				{
					if (import_collision_model_from_directory(flags, tag_index, tag_path, &data_directory))
					{
						success = true;
						tag_save(tag_index);
					}
					else
					{
						error(_error_silent, "### ERROR unable to import collision model '%s'", tag_name);
						success = false;
					}
				}
				else
				{
					error(_error_silent, "### ERROR collision model '%s' is not writable (is it checked out from sourcesafe?)", tag_name);
					success = false;
				}

				tag_unload(tag_index);
			}
			else
			{
				error(_error_silent, "### ERROR unable to create collision model '%s'", tag_name);
				success = false;
			}
		}
	}
	else
	{
		error(_error_silent, "### ERROR unable to find 'collision' data directory for '%s'", name);
		success = false;
	}

	return success;
}

void import_collision_model(char **arguments)
{
	import_single_collision_model(arguments[0], 0);
}

bool import_collision_model_from_path(char const *directory_name, char const *name, char const *object_directory)
{
	char input_path[512];

	csnzprintf(input_path, sizeof(input_path), "%s\\%s", directory_name, name);
	import_single_collision_model(input_path, 0);

	return true;
}

void bulk_collision(char **arguments)
{
	bulk_import(arguments[0], import_collision_model_from_path);
}
