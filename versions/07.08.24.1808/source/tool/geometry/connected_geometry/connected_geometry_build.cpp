/* ---------- headers */

#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/progress.h"
#include "cseries/track_memory.h"
#include "errors/error_report.h"
#include "geometry/geometry_definitions_new.h"
#include "math/real_math.h"
#include "memory/hashtable.h"
#include "models/render_model_definitions.h"
#include "objects/object_types.h"
#include "shaders/shaders.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"
#include "tool/geometry/intermediate_geometry/intermediate_geometry.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <wctype.h>
#include <windows.h>

/* ---------- constants */

#define THIS_FILE ".\\geometry\\connected_geometry\\connected_geometry_build.cpp"

enum
{
	k_tag_string_length = 32
};

/* The characters of a material name that set the flags of the material. */
enum
{
	_parsed_material_two_sided_bit = 0,
	_parsed_material_transparent_one_sided_bit,
	_parsed_material_transparent_two_sided_bit,
	_parsed_material_render_only_bit,
	_parsed_material_collision_only_bit,
	_parsed_material_large_collideable_bit,
	_parsed_material_fog_plane_bit,
	_parsed_material_ladder_bit,
	_parsed_material_breakable_bit,
	_parsed_material_ai_deafening_bit,
	_parsed_material_no_shadow_bit,
	_parsed_material_shadow_only_bit,
	_parsed_material_lightmap_only_bit,
	_parsed_material_precise_bit,
	_parsed_material_conveyor_bit,
	_parsed_material_portal_one_way_bit,
	_parsed_material_portal_door_bit,
	_parsed_material_portal_no_way_bit,
	_parsed_material_dislikes_photons_bit,
	_parsed_material_ignored_by_lightmapper_bit,
	_parsed_material_portal_one_way_reversed_bit,
	_parsed_material_offset_bit,
	NUMBER_OF_PARSED_MATERIAL_FLAGS
};

/* The last two are numbers of nodes: both are skinned. */
enum
{
	NUMBER_OF_PARSED_GEOMETRY_CLASSIFICATIONS = 5
};

enum
{
	/* the last three are guessed from their names */
	_connected_material_property_lightmap_resolution = 0,
	_connected_material_property_lightmap_power,
	_connected_material_property_light_half_life,
	_connected_material_property_diffuse_scale,
	NUMBER_OF_CONNECTED_MATERIAL_PROPERTIES
};

/* ---------- globals */

static wchar_t const *connected_material_type_names[NUMBER_OF_CONNECTED_MATERIAL_TYPES] =
{
	L"UNUSED",
	L"sky",
	L"portal",
	L"weatherpoly",
	L"seamsealer",
	L"media",
	L"unused"
};

static wchar_t const *connected_material_property_names[NUMBER_OF_CONNECTED_MATERIAL_PROPERTIES] =
{
	L"lm",
	L"lp",
	L"hl",
	L"ds"
};

/* objects are exported from a directory with this name */
static char const *render_directory_name = "render";

static char const parsed_material_flag_characters[NUMBER_OF_PARSED_MATERIAL_FLAGS] =
{
	'%', '#', '?', '!', '@', '*', '$', '^', '-', '&', '=', '.',
	';', ')', '>', '<', '|', '~', '(', '{', '}', '['
};

static char const geometry_classification_characters[NUMBER_OF_PARSED_GEOMETRY_CLASSIFICATIONS] =
{
	'X', 'r', 'b', '2', '4'
};

static char const texcoord_usage_characters[NUMBER_OF_CONNECTED_MATERIAL_TEXCOORD_USAGES] =
{
	'X', 'X', 'a'
};

/* ---------- code */

bool connected_geometry::add_intermediate_geometry(intermediate_geometry const *intermediate_geometry, connected_geometry_load_parameters const *parameters)
{
	bool success = true;

	match_assert(THIS_FILE, 106, intermediate_geometry);
	match_assert(THIS_FILE, 107, parameters);
	match_assert(THIS_FILE, 110, !TEST_BIT(status_flags, _connected_geometry_status_built_geometry_bit));

	load_parameter_flags = parameters->flags;

	if (forced_geometry_classification != NONE)
	{
		match_assert(THIS_FILE, 116, forced_geometry_classification == parameters->forced_geometry_classification);
	}
	else
	{
		forced_geometry_classification = parameters->forced_geometry_classification;
	}

	parsed_intermediate_materials.resize(intermediate_geometry->materials.count);

	for (long material_index = 0; material_index < intermediate_geometry->materials.count; material_index++)
	{
		parsed_intermediate_material *material = parsed_intermediate_materials.get_element(material_index);

		material->parse_success = false;
		material->connected_material_index = NONE;
	}

	SET_FLAG(status_flags, _connected_geometry_status_adding_materials_bit, true);
	SET_FLAG(status_flags, _connected_geometry_status_adding_nodes_bit, true);
	SET_FLAG(status_flags, _connected_geometry_status_adding_markers_bit, true);
	SET_FLAG(status_flags, _connected_geometry_status_adding_environment_objects_bit, true);
	SET_FLAG(status_flags, _connected_geometry_status_adding_vertices_and_triangles_bit, true);

	success = success && add_intermediate_materials(intermediate_geometry);
	success = success && add_intermediate_nodes(intermediate_geometry);
	success = success && add_intermediate_markers(intermediate_geometry);
	success = success && add_environment_objects(intermediate_geometry);
	success = success && add_intermediate_vertices_and_triangles(intermediate_geometry);

	parsed_intermediate_materials.clear();

	if (success)
	{
		assert_meta_info_is_valid();
	}

	return success;
}

bool connected_geometry::compare_sections(connected_section const *a, connected_section const *b, void const *data)
{
	if (a->empty && !b->empty)
	{
		return true;
	}

	if (!a->empty && b->empty)
	{
		return false;
	}

	if (a->highest_LOD_index > b->highest_LOD_index)
	{
		return true;
	}

	if (a->highest_LOD_index < b->highest_LOD_index)
	{
		return false;
	}

	if (a->permutation_index > b->permutation_index)
	{
		return true;
	}

	if (a->permutation_index < b->permutation_index)
	{
		return false;
	}

	if (a->region_index > b->region_index)
	{
		return true;
	}

	if (a->region_index < b->region_index)
	{
		return false;
	}

	if (a->node_index > b->node_index)
	{
		return true;
	}

	if (a->node_index < b->node_index)
	{
		return false;
	}

	return false;
}

long connected_geometry::find_triangle_node_index(long const *point_node_indices)
{
	long node_index;

	match_assert(THIS_FILE, 186, point_node_indices);
	match_assert(THIS_FILE, 187, nodes.count > 0);

	if (point_node_indices[0] == point_node_indices[1] && point_node_indices[0] != NONE)
	{
		node_index = point_node_indices[0];
	}
	else if (point_node_indices[0] == point_node_indices[2] && point_node_indices[0] != NONE)
	{
		node_index = point_node_indices[0];
	}
	else if (point_node_indices[1] == point_node_indices[2] && point_node_indices[1] != NONE)
	{
		node_index = point_node_indices[1];
	}
	else if (point_node_indices[0] != NONE)
	{
		node_index = point_node_indices[0];
	}
	else if (point_node_indices[1] != NONE)
	{
		node_index = point_node_indices[1];
	}
	else if (point_node_indices[2] != NONE)
	{
		node_index = point_node_indices[2];
	}
	else
	{
		node_index = 0;
	}

	match_assert(THIS_FILE, 218, nodes.is_valid_index(node_index));

	return node_index;
}

void connected_geometry::section_merge_temporary_geometry(long section_index)
{
	connected_section *section = sections.get_element(section_index);
	wchar_t progress_description[256];
	long first_point_index = points.count;
	long first_vertex_index = vertices.count;
	long first_triangle_index = triangles.count;
	long index;

	section->first_point_index = points.count;
	section->point_count = section->temp_points.count;
	points.resize(points.count + section->temp_points.count);

	csnzprintf(progress_description, NUMBEROF(progress_description), c_string_resource(5139).c_str(), section_index);
	progress_new(progress_description);

	for (index = 0; index < section->temp_points.count; index++)
	{
		connected_point const *temp_point = section->temp_points.get_element(index);
		connected_point *point = points.get_element(section->first_point_index + index);

		progress_update(index, section->temp_points.count);
		copy_point_data(point, temp_point);
		point->section_index = section_index;
	}

	section->temp_points.clear();

	section->first_vertex_index = vertices.count;
	section->vertex_count = section->temp_vertices.count;
	vertices.resize(vertices.count + section->temp_vertices.count);

	csnzprintf(progress_description, NUMBEROF(progress_description), c_string_resource(5140).c_str(), section_index);
	progress_new(progress_description);

	for (index = 0; index < section->temp_vertices.count; index++)
	{
		connected_vertex const *temp_vertex = section->temp_vertices.get_element(index);
		long vertex_index = section->first_vertex_index + index;
		connected_vertex *vertex = vertices.get_element(vertex_index);

		progress_update(index, section->temp_vertices.count);
		copy_vertex_data(vertex, temp_vertex);
		vertex->section_index = section_index;

		/* there is still one point for every vertex */
		long point_index = index + first_point_index;
		connected_point *point = points.get_element(point_index);

		vertex->point_index = point_index;
		point->associated_vertex_indices.new_element() = vertex_index;
	}

	section->temp_vertices.clear();

	section->first_triangle_index = triangles.count;
	section->triangle_count = section->temp_triangles.count;
	triangles.resize(triangles.count + section->temp_triangles.count);

	csnzprintf(progress_description, NUMBEROF(progress_description), c_string_resource(5141).c_str(), section_index);
	progress_new(progress_description);

	for (index = 0; index < section->temp_triangles.count; index++)
	{
		connected_triangle const *temp_triangle = section->temp_triangles.get_element(index);
		long triangle_index = section->first_triangle_index + index;
		connected_triangle *triangle = triangles.get_element(triangle_index);

		progress_update(index, section->temp_triangles.count);
		copy_triangle_data(triangle, temp_triangle);
		triangle->section_index = section_index;

		for (long triangle_vertex_index = 0; triangle_vertex_index < k_vertices_per_triangle_count; triangle_vertex_index++)
		{
			long vertex_index = temp_triangle->vertex_indices[triangle_vertex_index] + first_vertex_index;
			connected_vertex *vertex = vertices.get_element(vertex_index);

			triangle->vertex_indices[triangle_vertex_index] = vertex_index;

			long triangle_designator = VERTEX_TRIANGLE_DESIGNATOR(triangle_index, triangle_vertex_index);

			vertex->associated_triangle_designators.new_element() = triangle_designator;
			vertex->material_index = triangle->material_index;
		}
	}

	section->temp_triangles.clear();
	progress_done();
}

bool connected_geometry::build(void)
{
	bool success = true;
	long section_index;

	match_assert(THIS_FILE, 342, !TEST_BIT(status_flags, _connected_geometry_status_built_geometry_bit));

	assert_meta_info_is_valid();
	apply_orientation_to_model_space();

	if (TEST_FLAG(load_parameter_flags, _connected_geometry_load_shaders_bit))
	{
		delete_shader_collections();
		ensure_valid_shaders();
		SET_FLAG(status_flags, _connected_geometry_status_validated_shaders_bit, true);
	}

	for (section_index = 0; section_index < sections.count; section_index++)
	{
		connected_section *section = sections.get_element(section_index);

		if (section->temp_points.count == 0 || section->temp_vertices.count == 0 || section->temp_triangles.count == 0)
		{
			section->empty = true;
		}
	}

	for (section_index = 0; section_index < sections.count; section_index++)
	{
		connected_section *section = sections.get_element(section_index);

		if (!section->empty)
		{
			success = success && section_apply_geometry_classification(section_index);

			if (!success)
			{
				break;
			}
		}
	}

	if (success && forced_geometry_classification == _geometry_classification_world)
	{
		for (long marker_index = 0; marker_index < markers.count; marker_index++)
		{
			connected_marker *marker = markers.get_element(marker_index);
			connected_node *node = nodes.get_element(marker->node_index);
			real_matrix4x3 rotation;

			matrix4x3_rotation_from_quaternion(&rotation, &marker->orientation.rotation);
			matrix4x3_multiply(&node->default_transformation_from_root, &rotation, &rotation);
			matrix4x3_rotation_to_quaternion(&rotation, &marker->orientation.rotation);
			matrix4x3_transform_point(&node->default_transformation_from_root, &marker->orientation.translation, &marker->orientation.translation);
			marker->node_index = NONE;
		}

		nodes.clear();
	}

	if (success)
	{
		array_template<long> inverse_map_table;
		array_template<long> forward_map_table;
		long index;

		inverse_map_table.resize(regions.count);
		forward_map_table.resize(regions.count);
		regions.map_sort(compare_regions, NULL, &inverse_map_table, &forward_map_table);

		for (index = 0; index < markers.count; index++)
		{
			connected_marker *marker = markers.get_element(index);

			if (marker->region_index != NONE)
			{
				marker->region_index = forward_map_table.element(marker->region_index);
			}
		}

		for (index = 0; index < sections.count; index++)
		{
			connected_section *section = sections.get_element(index);

			if (section->region_index != NONE)
			{
				section->region_index = forward_map_table.element(section->region_index);
			}
		}
	}

	if (success)
	{
		array_template<long> map_table;
		array_template<long> remap_table;

		map_table.resize(sections.count);
		remap_table.resize(sections.count);
		sections.map_sort(compare_sections, NULL, &map_table, &remap_table);

		for (long region_index = 0; region_index < regions.count; region_index++)
		{
			connected_region *region = regions.get_element(region_index);

			for (long permutation_index = 0; permutation_index < region->permutations.count; permutation_index++)
			{
				connected_permutation *permutation = region->permutations.get_element(permutation_index);
				long permutation_section_index;
				long new_section_count = 0;

				for (permutation_section_index = 0; permutation_section_index < permutation->section_indices.count; permutation_section_index++)
				{
					long unsorted_section_index = permutation->section_indices.element(permutation_section_index);
					long remapped_section_index = remap_table.element(unsorted_section_index);
					connected_section *remapped_section = sections.get_element(remapped_section_index);

					if (!remapped_section->empty)
					{
						match_assert(THIS_FILE, 483, remapped_section->region_index == region_index);
						match_assert(THIS_FILE, 484, remapped_section->permutation_index == permutation_index);

						permutation->section_indices.element(new_section_count) = remapped_section_index;
						new_section_count++;
					}
				}

				permutation->section_indices.resize(new_section_count);
			}
		}
	}

	if (success)
	{
		for (section_index = 0; section_index < sections.count; section_index++)
		{
			connected_section *section = sections.get_element(section_index);

			if (section->empty)
			{
				if (section_index == 0)
				{
					error(_error_silent, c_string_resource(3475).c_str());
					success = false;
				}
				else
				{
					sections.resize(section_index);
				}

				break;
			}
		}
	}

	if (success && regions.count > 0)
	{
		for (long region_index = 0; region_index < regions.count; region_index++)
		{
			connected_region *region = regions.get_element(region_index);

			for (long permutation_index = 0; permutation_index < region->permutations.count; permutation_index++)
			{
				connected_permutation *permutation = region->permutations.get_element(permutation_index);

				csmemset(permutation->LOD_section_indices, NONE, sizeof(permutation->LOD_section_indices));

				for (long permutation_section_index = 0; permutation_section_index < permutation->section_indices.count; permutation_section_index++)
				{
					section_index = permutation->section_indices.element(permutation_section_index);
					connected_section *section = sections.get_element(section_index);

					match_assert(THIS_FILE, 548, section->region_index==region_index);
					match_assert(THIS_FILE, 549, section->permutation_index==permutation_index);

					if (TEST_FLAG(parameter_flags, _connected_geometry_parameter_ignore_LODs_bit))
					{
						permutation->LOD_section_indices[0] = section_index;
					}
					else
					{
						match_assert(THIS_FILE, 557, section->highest_LOD_index>=0 && section->highest_LOD_index<NUMBER_OF_GEOMETRY_DETAIL_LEVELS);
						permutation->LOD_section_indices[section->highest_LOD_index] = section_index;
					}
				}

				/* a level of detail without a section uses the one of the next higher level */
				long first_section_index = NONE;
				long last_section_index = NONE;
				long LOD_index;

				for (LOD_index = NUMBER_OF_GEOMETRY_DETAIL_LEVELS - 1; LOD_index >= 0; LOD_index--)
				{
					if (permutation->LOD_section_indices[LOD_index] == NONE)
					{
						permutation->LOD_section_indices[LOD_index] = last_section_index;
					}
					else
					{
						last_section_index = permutation->LOD_section_indices[LOD_index];

						if (first_section_index == NONE)
						{
							first_section_index = last_section_index;
						}
					}
				}

				for (LOD_index = NUMBER_OF_GEOMETRY_DETAIL_LEVELS - 1; LOD_index >= 0; LOD_index--)
				{
					if (permutation->LOD_section_indices[LOD_index] == NONE)
					{
						permutation->LOD_section_indices[LOD_index] = first_section_index;
					}
					else
					{
						break;
					}
				}

				if (first_section_index == NONE)
				{
					error(_error_silent, c_string_resource(3476).c_str(), c_string_converter(region->name).get_wide());
					match_vassert(THIS_FILE, 605, false, "you seem to have no geometry in this this region");
				}
			}
		}

		for (section_index = 0; section_index < sections.count; section_index++)
		{
			connected_section *section = sections.get_element(section_index);

			section->valid_LOD_flags = 0;

			if (!TEST_FLAG(parameter_flags, _connected_geometry_parameter_ignore_LODs_bit))
			{
				connected_region const *region = regions.get_element(section->region_index);
				connected_permutation const *permutation = region->permutations.get_element(section->permutation_index);

				for (long LOD_index = 0; LOD_index < NUMBER_OF_GEOMETRY_DETAIL_LEVELS; LOD_index++)
				{
					if (permutation->LOD_section_indices[LOD_index] == section_index)
					{
						SET_FLAG(section->valid_LOD_flags, LOD_index, true);
					}
				}

				match_assert(THIS_FILE, 632, section->valid_LOD_flags!=0);
			}
		}
	}

	if (success)
	{
		assert_meta_info_is_valid();

		SET_FLAG(status_flags, _connected_geometry_status_points_separated_by_section_bit, true);
		SET_FLAG(status_flags, _connected_geometry_status_points_sorted_by_section_bit, true);
		SET_FLAG(status_flags, _connected_geometry_status_vertices_separated_by_section_bit, true);
		SET_FLAG(status_flags, _connected_geometry_status_vertices_sorted_by_section_bit, true);
		SET_FLAG(status_flags, _connected_geometry_status_triangles_separated_by_section_bit, true);
		SET_FLAG(status_flags, _connected_geometry_status_triangles_sorted_by_section_bit, true);

		for (section_index = 0; section_index < sections.count; section_index++)
		{
			section_merge_temporary_geometry(section_index);
		}

		compute_world_bounds();
		mark_precise_geometry();

		if (success)
		{
			SET_FLAG(status_flags, _connected_geometry_status_built_geometry_bit, true);

			assert_meta_info_is_valid();
			assert_geometry_is_valid();

			if (TEST_FLAG(parameter_flags, _connected_geometry_parameter_verbose_bit))
			{
				wprintf(c_string_resource(3477).c_str(), c_string_converter(name).get_wide());
				wprintf(c_string_resource(3351).c_str(), materials.count, nodes.count, markers.count);
				wprintf(c_string_resource(3478).c_str(), triangles.count, vertices.count, sections.count);
			}
		}
	}

	return success;
}

bool connected_geometry::parse_intermediate_material_name(wchar_t const *material_name, wchar_t const *shader_name, bool parse_region_and_permutation, bool use_default_region_and_permutation, parsed_intermediate_material *out_material) const
{
	wchar_t name_buffer[256];
	wchar_t shader_name_buffer[256];

	match_assert(THIS_FILE, 698, material_name);

	csstrnzcpy(name_buffer, material_name, NUMBEROF(name_buffer));
	csstrnzcpy(shader_name_buffer, shader_name ? shader_name : L"", NUMBEROF(shader_name_buffer));

	if (TEST_FLAG(load_parameter_flags, _connected_geometry_load_legacy_shader_names_bit))
	{
		munge_legacy_shader_name(name_buffer, shader_name_buffer);
	}

	match_assert(THIS_FILE, 709, out_material);

	out_material->parse_success = true;
	csstrnzcpy(out_material->original_material_name, name_buffer, NUMBEROF(out_material->original_material_name));
	csstrnzcpy(out_material->original_shader_name, shader_name_buffer, NUMBEROF(out_material->original_shader_name));

	/* 3dsmax gives a material without a name the one of its shader */
	if (wcscmp(name_buffer, shader_name_buffer) == 0)
	{
		csstrnzcpy(name_buffer, L"", NUMBEROF(name_buffer));
	}

	out_material->type = _connected_material_type_normal;
	out_material->texcoord_usage = 0;
	out_material->desired_geometry_classification = NONE;
	out_material->highest_LOD_index = NONE;
	out_material->material_permutation_index = 0;

	out_material->type = parse_intermediate_material_type(material_name, name_buffer, true);

	if (shader_name)
	{
		long shader_material_type = parse_intermediate_material_type(shader_name, shader_name_buffer, false);

		if (out_material->type == _connected_material_type_normal)
		{
			out_material->type = shader_material_type;
		}
		else if (out_material->type != shader_material_type)
		{
			match_assert(THIS_FILE, 741, shader_material_type>=0 && shader_material_type<NUMBER_OF_CONNECTED_MATERIAL_TYPES);
			match_report_warning(THIS_FILE, 743)(error_state, "*material name conflict",
				"material name '%s' contains a material type which overrides type '+%s' found in the shader name '%s'",
				material_name, connected_material_type_names[shader_material_type], shader_name);
		}
	}

	parse_intermediate_material_properties(material_name, name_buffer, true, &out_material->properties);

	if (shader_name)
	{
		parse_intermediate_material_properties(shader_name, shader_name_buffer, false, &out_material->properties);
	}

	out_material->flags |= parse_intermediate_material_flags(name_buffer);

	if (shader_name)
	{
		out_material->flags |= parse_intermediate_material_flags(shader_name_buffer);
	}

	wchar_t *classification_ptr = wcschr(name_buffer, '>');

	if (classification_ptr)
	{
		for (long geometry_classification = 0; geometry_classification < NUMBER_OF_PARSED_GEOMETRY_CLASSIFICATIONS; geometry_classification++)
		{
			if (classification_ptr[1] == geometry_classification_characters[geometry_classification])
			{
				out_material->desired_geometry_classification = geometry_classification;
				classification_ptr[0] = ' ';
				classification_ptr[1] = ' ';
				break;
			}
		}

		if (out_material->desired_geometry_classification == NONE)
		{
			match_report_warning(THIS_FILE, 788)(error_state, "*material has unknown geometry classification",
				"material '%s' has unknown geometry classification type '%c'",
				material_name, classification_ptr[1]);
		}
	}

	wchar_t *texcoord_usage_ptr = wcschr(name_buffer, '/');

	if (texcoord_usage_ptr)
	{
		for (long texcoord_usage = 0; texcoord_usage < NUMBER_OF_CONNECTED_MATERIAL_TEXCOORD_USAGES; texcoord_usage++)
		{
			if (texcoord_usage_ptr[1] == texcoord_usage_characters[texcoord_usage])
			{
				out_material->texcoord_usage = texcoord_usage;
				texcoord_usage_ptr[0] = ' ';
				texcoord_usage_ptr[1] = ' ';
				break;
			}
		}

		if (out_material->texcoord_usage == NONE)
		{
			match_report_warning(THIS_FILE, 819)(error_state, "*material has unknown texcoord usage",
				"material '%s' has unknown texcoord usage type '%c'",
				material_name, texcoord_usage_ptr[1]);
		}
	}

	if (shader_name &&
		(out_material->type == _connected_material_type_sky ||
		out_material->type == _connected_material_type_media ||
		out_material->type == _connected_material_type_portal ||
		(out_material->type == _connected_material_type_normal && TEST_FLAG(out_material->flags, _parsed_material_breakable_bit))))
	{
		wchar_t *ptr = shader_name_buffer + wcslen(shader_name_buffer) - 1;
		wchar_t *digit_ptr = NULL;

		while (ptr >= shader_name_buffer && iswspace(*ptr))
		{
			ptr--;
		}

		while (ptr >= shader_name_buffer && iswdigit(*ptr))
		{
			digit_ptr = ptr;
			ptr--;
		}

		if (digit_ptr)
		{
			out_material->material_permutation_index = _wtoi(digit_ptr);

			while (isdigit(*digit_ptr))
			{
				match_assert(THIS_FILE, 860, digit_ptr < shader_name_buffer + _countof(shader_name_buffer) - 1);
				*digit_ptr = ' ';
				digit_ptr++;
			}
		}
	}

	copy_parsed_name(name_buffer, out_material->parsed_material_name, NUMBEROF(out_material->parsed_material_name));
	copy_parsed_name(shader_name_buffer, out_material->parsed_shader_name, NUMBEROF(out_material->parsed_shader_name));

	if (parse_region_and_permutation)
	{
		wchar_t const *separators = L"\t ";
		wchar_t *token;
		wchar_t *context = NULL;
		bool found_region_name = false;
		bool found_permutation_name = false;

		token = wcstok_s(name_buffer, separators, &context);

		while (token)
		{
			if (!found_region_name && !found_permutation_name && token[0] == 'l' && isdigit(token[1]))
			{
				long LOD_index = _wtoi(token + 1) - 1;

				if (LOD_index >= 0 && LOD_index < NUMBER_OF_GEOMETRY_DETAIL_LEVELS)
				{
					out_material->highest_LOD_index = LOD_index;
				}
				else
				{
					match_report_warning(THIS_FILE, 895)(error_state, "*material has unknown LOD index",
						"material '%s' has unknown LOD index '%s'",
						material_name, token);
				}
			}
			else if (!found_permutation_name)
			{
				csstrnzcpy(out_material->permutation_name, token, NUMBEROF(out_material->permutation_name));
				found_permutation_name = true;
			}
			else if (!found_region_name)
			{
				csstrnzcpy(out_material->region_name, token, NUMBEROF(out_material->region_name));
				found_region_name = true;
			}

			token = wcstok_s(NULL, separators, &context);
		}

		if (found_region_name && found_permutation_name)
		{
			match_assert(THIS_FILE, 921, wcscmp(out_material->region_name, L"") != 0);
			match_assert(THIS_FILE, 922, wcscmp(out_material->permutation_name, L"") != 0);
		}
		else if (use_default_region_and_permutation)
		{
			csstrnzcpy(out_material->region_name, L"default", NUMBEROF(out_material->region_name));
			csstrnzcpy(out_material->permutation_name, L"default", NUMBEROF(out_material->permutation_name));
		}
		else
		{
			out_material->parse_success = false;
		}
	}

	return out_material->parse_success;
}

void connected_geometry::munge_legacy_shader_name(wchar_t *material_name, wchar_t *shader_name) const
{
	wchar_t *ladder;

	if (wcscmp(shader_name, L"+exactportal") == 0)
	{
		csstrnzcpy(shader_name, L"+portal.", 256);
	}

	if (wcschr(shader_name, '$'))
	{
		csstrnzcpy(shader_name, L"+media", 256);
	}

	ladder = wcsstr(shader_name, L"+ladder");

	if (ladder)
	{
		wmemmove(ladder, ladder + 1, wcslen(ladder));
	}
}

long connected_geometry::parse_intermediate_material_type(wchar_t const *original_name, wchar_t *name, bool name_is_material) const
{
	long material_type = _connected_material_type_normal;
	wchar_t *type_name = wcschr(name, '+');

	if (type_name)
	{
		long type_index;
		bool found_type = false;

		for (type_index = 0; type_index < NUMBER_OF_CONNECTED_MATERIAL_TYPES; type_index++)
		{
			long length = wcslen(connected_material_type_names[type_index]);

			if (wcsncmp(type_name + 1, connected_material_type_names[type_index], length) == 0 && !iswalpha(type_name[length + 1]))
			{
				material_type = type_index;
				found_type = true;

				for (wchar_t *ptr = type_name; ptr <= type_name + length; ptr++)
				{
					*ptr = ' ';
				}

				break;
			}
		}

		if (!found_type)
		{
			wchar_t unknown_name[256];
			wchar_t *end = type_name + 1;

			while (iswalpha(*end))
			{
				end++;
			}

			wcsncpy_s(unknown_name, NUMBEROF(unknown_name), type_name, end - type_name);
			unknown_name[end - type_name] = '\0';

			match_report_warning(THIS_FILE, 1016)(error_state, "*unknown material type",
				"didn't understand material type '%s' parsing %s name '%s'",
				unknown_name, name_is_material ? "material" : "shader", original_name);

			while (type_name < end)
			{
				*type_name = ' ';
				type_name++;
			}
		}
	}

	return material_type;
}

bool connected_geometry::parse_intermediate_material_flag(wchar_t *ptr, unsigned long *flags) const
{
	bool success = false;

	if (isspace(*ptr))
	{
		success = true;
	}
	else
	{
		for (long flag_index = 0; flag_index < NUMBER_OF_PARSED_MATERIAL_FLAGS; flag_index++)
		{
			if (*ptr == parsed_material_flag_characters[flag_index])
			{
				SET_FLAG(*flags, flag_index, true);
				*ptr = ' ';
				success = true;
				break;
			}
		}
	}

	return success;
}

unsigned long connected_geometry::parse_intermediate_material_flags(wchar_t *name) const
{
	unsigned long material_flags = 0;
	wchar_t *ptr;

	/* the flags are at the start or at the end of the name */
	for (ptr = name; *ptr; ptr++)
	{
		if (!parse_intermediate_material_flag(ptr, &material_flags))
		{
			break;
		}
	}

	for (ptr = name + wcslen(name) - 1; ptr >= name; ptr--)
	{
		if (!parse_intermediate_material_flag(ptr, &material_flags))
		{
			break;
		}
	}

	return material_flags;
}

void connected_geometry::parse_intermediate_material_properties(wchar_t const *original_name, wchar_t *name, bool name_is_material, array_template<connected_material_property> *properties) const
{
	wchar_t *separator;

	do
	{
		separator = wcschr(name, ':');

		if (separator)
		{
			wchar_t property_name[256];
			wchar_t property_value[256];
			wchar_t *start;
			wchar_t *end;
			unsigned long name_length;
			unsigned long value_length;
			long property_type = NONE;

			start = separator;

			while (start > name && !iswspace(start[-1]))
			{
				start--;
			}

			csstrnzcpy(property_name, start, NUMBEROF(property_name));

			name_length = separator - start;

			if (name_length < NUMBEROF(property_name))
			{
				property_name[name_length] = '\0';
			}

			end = separator;

			while (*end && !isspace(*end))
			{
				end++;
			}

			csstrnzcpy(property_value, separator + 1, NUMBEROF(property_value));

			value_length = end - (separator + 1);

			if (value_length < NUMBEROF(property_value))
			{
				property_value[value_length] = '\0';
			}

			for (long property_index = 0; property_index < NUMBER_OF_CONNECTED_MATERIAL_PROPERTIES; property_index++)
			{
				if (wcscmp(property_name, connected_material_property_names[property_index]) == 0)
				{
					property_type = property_index;
					break;
				}
			}

			if (property_type == NONE)
			{
				match_report_warning(THIS_FILE, 1164)(error_state, "*unknown material property",
					"unknown material property name '%s' parsing %s name '%s'",
					property_name, name_is_material ? "material" : "shader", original_name);
			}
			else if (!isdigit(property_value[0]))
			{
				match_report_warning(THIS_FILE, 1174)(error_state, "*invalid material property",
					"couldn't find numeric property value in '%s'/'%s' parsing %s name '%s'",
					property_name, property_value, name_is_material ? "material" : "shader", original_name);
			}
			else
			{
				connected_material_property *property = properties->get_new_element();

				property->property_type = (word)property_type;
				property->property_integer_value = (short)_wtoi(property_value);
				property->property_real_value = (real)_wtof(property_value);
			}

			for (wchar_t *ptr = start; ptr < end; ptr++)
			{
				match_assert(THIS_FILE, 1200, *ptr!=L'\0');
				*ptr = ' ';
			}
		}
	} while (separator);
}

void connected_geometry::copy_parsed_name(wchar_t *parsed_name, wchar_t *out_name, long out_name_size) const
{
	wchar_t *start_ptr = parsed_name;
	wchar_t *end_ptr = parsed_name + wcslen(parsed_name) - 1;

	match_assert(THIS_FILE, 1219, start_ptr && end_ptr);

	while (*start_ptr && iswspace(*start_ptr))
	{
		start_ptr++;
	}

	while (end_ptr >= start_ptr && iswspace(*end_ptr))
	{
		end_ptr--;
	}

	end_ptr[1] = '\0';
	csstrnzcpy(out_name, start_ptr, out_name_size);
}

unsigned long connected_geometry::compute_material_flags(long material_type, long parsed_flags, wchar_t const *material_name, wchar_t const *shader_name, bool silent, bool has_shader, bool shader_is_transparent) const
{
	unsigned long material_flags = 0;

	match_assert(THIS_FILE, 1248, has_shader || !shader_is_transparent);

	switch (material_type)
	{
	case _connected_material_type_normal:
	case _connected_material_type_media:
		if (material_type == _connected_material_type_normal || (material_type == _connected_material_type_media && has_shader))
		{
			SET_FLAG(material_flags, _connected_material_render_bit, true);
			SET_FLAG(material_flags, _connected_material_has_shader_bit, has_shader);
		}

		if (material_type == _connected_material_type_normal && (TEST_FLAG(parsed_flags, _parsed_material_collision_only_bit) || TEST_FLAG(parsed_flags, _parsed_material_large_collideable_bit)))
		{
			if (TEST_FLAG(load_parameter_flags, _connected_geometry_load_collision_bit))
			{
				SET_FLAG(material_flags, _connected_material_render_bit, false);
			}
			else if (!silent)
			{
				match_report_warning(THIS_FILE, 1276)(error_state, "*unexpected material flags",
					"material '%s' has collision flags which are not valid with this kind of model", material_name);
			}
		}
		break;
	}

	if (TEST_FLAG(load_parameter_flags, _connected_geometry_load_collision_bit))
	{
		switch (material_type)
		{
		case _connected_material_type_sky:
		case _connected_material_type_seamsealer:
			SET_FLAG(material_flags, _connected_material_structure_bit, true);
			break;

		case _connected_material_type_media:
			SET_FLAG(material_flags, _connected_material_structure_bit, false);
			break;

		case _connected_material_type_normal:
			if (TEST_FLAG(parsed_flags, _parsed_material_two_sided_bit) ||
				TEST_FLAG(parsed_flags, _parsed_material_transparent_one_sided_bit) ||
				TEST_FLAG(parsed_flags, _parsed_material_transparent_two_sided_bit) ||
				TEST_FLAG(parsed_flags, _parsed_material_render_only_bit) ||
				TEST_FLAG(parsed_flags, _parsed_material_breakable_bit) ||
				TEST_FLAG(parsed_flags, _parsed_material_large_collideable_bit) ||
				TEST_FLAG(parsed_flags, _parsed_material_shadow_only_bit) ||
				TEST_FLAG(parsed_flags, _parsed_material_lightmap_only_bit))
			{
				/* not structure */
			}
			else
			{
				SET_FLAG(material_flags, _connected_material_structure_bit, true);
			}
			break;
		}
	}

	switch (material_type)
	{
	case _connected_material_type_normal:
		if (!TEST_FLAG(parsed_flags, _parsed_material_render_only_bit) &&
			!TEST_FLAG(parsed_flags, _parsed_material_shadow_only_bit) &&
			!TEST_FLAG(parsed_flags, _parsed_material_large_collideable_bit) &&
			!TEST_FLAG(parsed_flags, _parsed_material_lightmap_only_bit))
		{
			SET_FLAG(material_flags, _connected_material_render_decalable_bit, true);
		}
		break;
	}

	if (TEST_FLAG(load_parameter_flags, _connected_geometry_load_collision_bit))
	{
		switch (material_type)
		{
		case _connected_material_type_sky:
		case _connected_material_type_seamsealer:
			SET_FLAG(material_flags, _connected_material_collision_bit, true);
			break;

		case _connected_material_type_media:
			SET_FLAG(material_flags, _connected_material_collision_bit, TEST_FLAG(material_flags, _connected_material_render_bit));
			break;

		case _connected_material_type_normal:
			if (TEST_FLAG(parsed_flags, _parsed_material_render_only_bit) || TEST_FLAG(parsed_flags, _parsed_material_lightmap_only_bit))
			{
				/* no collision */
			}
			else
			{
				SET_FLAG(material_flags, _connected_material_collision_bit, true);
			}
			break;
		}

		switch (material_type)
		{
		case _connected_material_type_portal:
			SET_FLAG(material_flags, _connected_material_collision_bsp_bit, true);
			break;

		default:
			SET_FLAG(material_flags, _connected_material_collision_bsp_bit, TEST_FLAG(material_flags, _connected_material_collision_bit));
			break;
		}
	}

	if (TEST_FLAG(material_flags, _connected_material_render_bit))
	{
		if (TEST_FLAG(parameter_flags, _connected_geometry_parameter_ignore_regions_bit) && TEST_FLAG(parsed_flags, _parsed_material_shadow_only_bit))
		{
			SET_FLAG(parsed_flags, _parsed_material_shadow_only_bit, false);

			if (!silent)
			{
				match_report_warning(THIS_FILE, 1394)(error_state, "*unexpected material flags",
					"material '%s' is marked as shadow-only, which is not valid for structures", material_name);
			}
		}

		if (TEST_FLAG(material_flags, _connected_material_structure_bit))
		{
			SET_FLAG(material_flags, _connected_material_render_visible_bit, true);

			if (!silent && shader_is_transparent)
			{
				match_report_warning(THIS_FILE, 1413)(error_state, "*unexpected material flags",
					"material '%s' has a transparent shader, which only makes sense on two-sided geometry", material_name);
			}
		}
		else
		{
			if (TEST_FLAG(parsed_flags, _parsed_material_shadow_only_bit) || TEST_FLAG(parsed_flags, _parsed_material_lightmap_only_bit))
			{
				/* not visible */
			}
			else
			{
				SET_FLAG(material_flags, _connected_material_render_visible_bit, true);
				SET_FLAG(material_flags, _connected_material_render_transparent_bit, shader_is_transparent);
			}

			if (TEST_FLAG(parsed_flags, _parsed_material_transparent_one_sided_bit) || TEST_FLAG(parsed_flags, _parsed_material_shadow_only_bit))
			{
				if (TEST_FLAG(parsed_flags, _parsed_material_two_sided_bit) || TEST_FLAG(parsed_flags, _parsed_material_transparent_two_sided_bit))
				{
					if (!silent)
					{
						match_report_warning(THIS_FILE, 1446)(error_state, "*unexpected material flags",
							"material '%s' is marked as two-sided, but it can't be", material_name);
					}
				}
			}
			else if (TEST_FLAG(load_parameter_flags, _connected_geometry_load_collision_bit) &&
				!TEST_FLAG(parsed_flags, _parsed_material_render_only_bit) &&
				!TEST_FLAG(parsed_flags, _parsed_material_lightmap_only_bit))
			{
				SET_FLAG(material_flags, _connected_material_render_two_sided_bit, true);
			}
			else if (TEST_FLAG(parsed_flags, _parsed_material_two_sided_bit) || TEST_FLAG(parsed_flags, _parsed_material_transparent_two_sided_bit))
			{
				SET_FLAG(material_flags, _connected_material_render_two_sided_bit, true);
			}
		}

		if (!shader_is_transparent && !TEST_FLAG(parsed_flags, _parsed_material_no_shadow_bit) && !TEST_FLAG(parsed_flags, _parsed_material_breakable_bit) && !TEST_FLAG(parsed_flags, _parsed_material_lightmap_only_bit))
		{
			SET_FLAG(material_flags, _connected_material_render_shadow_casting_bit, true);
		}

		if (!TEST_FLAG(parsed_flags, _parsed_material_lightmap_only_bit) &&
			!TEST_FLAG(material_flags, _connected_material_render_visible_bit) &&
			!TEST_FLAG(material_flags, _connected_material_render_shadow_casting_bit))
		{
			SET_FLAG(material_flags, _connected_material_render_bit, false);

			if (!silent)
			{
				match_report_warning(THIS_FILE, 1487)(error_state, "*unexpected material flags",
					"material '%s' is marked as shadow-only, but it cannot cast shadows so it will never be rendered", material_name);
			}
		}

		if (TEST_FLAG(parsed_flags, _parsed_material_offset_bit))
		{
			SET_FLAG(material_flags, _connected_material_render_offset_bit, true);
		}
	}
	else if ((TEST_FLAG(parsed_flags, _parsed_material_render_only_bit) ||
		TEST_FLAG(parsed_flags, _parsed_material_shadow_only_bit) ||
		TEST_FLAG(parsed_flags, _parsed_material_breakable_bit) ||
		TEST_FLAG(parsed_flags, _parsed_material_transparent_one_sided_bit) ||
		TEST_FLAG(parsed_flags, _parsed_material_transparent_two_sided_bit)) && !silent)
	{
		match_report_warning(THIS_FILE, 1511)(error_state, "*unexpected material flags",
			"material '%s' is not renderable, but has flags that only make sense on render geometry", material_name);
	}

	if (TEST_FLAG(material_flags, _connected_material_collision_bit))
	{
		if (TEST_FLAG(parsed_flags, _parsed_material_ladder_bit))
		{
			SET_FLAG(material_flags, _connected_material_collision_ladder_bit, true);
		}

		SET_FLAG(material_flags, _connected_material_collision_two_sided_bit, !TEST_FLAG(material_flags, _connected_material_structure_bit));

		if (TEST_FLAG(material_flags, _connected_material_collision_two_sided_bit))
		{
			if (TEST_FLAG(parsed_flags, _parsed_material_breakable_bit))
			{
				if (TEST_FLAG(material_flags, _connected_material_render_bit))
				{
					SET_FLAG(material_flags, _connected_material_collision_breakable_bit, true);
				}
				else if (!silent)
				{
					match_report_warning(THIS_FILE, 1543)(error_state, "*unexpected material flags",
						"material '%s' is marked as breakable, but is not renderable", material_name);
				}
			}

			if (TEST_FLAG(parsed_flags, _parsed_material_large_collideable_bit))
			{
				SET_FLAG(material_flags, _connected_material_collision_invisible_bit, true);
				SET_FLAG(material_flags, _connected_material_collision_separate_sides_bit, false);
			}
			else if (TEST_FLAG(parsed_flags, _parsed_material_transparent_two_sided_bit))
			{
				SET_FLAG(material_flags, _connected_material_collision_separate_sides_bit, true);
			}
		}

		SET_FLAG(material_flags, _connected_material_collision_conveyor_bit, TEST_FLAG(parsed_flags, _parsed_material_conveyor_bit));
	}
	else if ((TEST_FLAG(parsed_flags, _parsed_material_ladder_bit) ||
		TEST_FLAG(parsed_flags, _parsed_material_breakable_bit) ||
		TEST_FLAG(parsed_flags, _parsed_material_collision_only_bit) ||
		TEST_FLAG(parsed_flags, _parsed_material_large_collideable_bit) ||
		TEST_FLAG(parsed_flags, _parsed_material_conveyor_bit)) && !silent)
	{
		match_report_warning(THIS_FILE, 1577)(error_state, "*unexpected material flags",
			"material '%s' is not collidable, but has flags that only make sense on collision geometry", material_name);
	}

	if (material_type == _connected_material_type_portal)
	{
		if (TEST_FLAG(parsed_flags, _parsed_material_ai_deafening_bit))
		{
			SET_FLAG(material_flags, _connected_material_portal_deafening_bit, true);
		}

		if (TEST_FLAG(parsed_flags, _parsed_material_portal_one_way_bit))
		{
			SET_FLAG(material_flags, _connected_material_portal_one_way_bit, true);
		}

		if (TEST_FLAG(parsed_flags, _parsed_material_portal_door_bit))
		{
			SET_FLAG(material_flags, _connected_material_portal_door_bit, true);
		}

		if (TEST_FLAG(parsed_flags, _parsed_material_portal_no_way_bit))
		{
			SET_FLAG(material_flags, _connected_material_portal_no_way_bit, true);
		}

		if (TEST_FLAG(parsed_flags, _parsed_material_portal_one_way_reversed_bit))
		{
			SET_FLAG(material_flags, _connected_material_portal_one_way_reversed_bit, true);
		}
	}
	else if ((TEST_FLAG(parsed_flags, _parsed_material_ai_deafening_bit) ||
		TEST_FLAG(parsed_flags, _parsed_material_portal_one_way_bit) ||
		TEST_FLAG(parsed_flags, _parsed_material_portal_door_bit) ||
		TEST_FLAG(parsed_flags, _parsed_material_portal_no_way_bit) ||
		TEST_FLAG(parsed_flags, _parsed_material_portal_one_way_reversed_bit)) && !silent)
	{
		match_report_warning(THIS_FILE, 1625)(error_state, "*unexpected material flags",
			"material '%s' is not a portal, but has flags that only make sense on portals", material_name);
	}

	if (TEST_FLAG(parsed_flags, _parsed_material_precise_bit))
	{
		SET_FLAG(material_flags, _connected_material_precise_bit, true);
	}

	if (TEST_FLAG(parsed_flags, _parsed_material_dislikes_photons_bit))
	{
		SET_FLAG(material_flags, _connected_material_dislikes_photons_bit, true);
	}

	if (TEST_FLAG(parsed_flags, _parsed_material_ignored_by_lightmapper_bit))
	{
		SET_FLAG(material_flags, _connected_material_ignored_by_lightmapper_bit, true);
	}

	return material_flags;
}

bool connected_geometry::section_apply_geometry_classification(long section_index)
{
	real const k_minimum_node_weight = 1.0f / 128.0f;
	bool success = true;
	connected_section *section = sections.get_element(section_index);
	real maximum_second_weight = 0.0f;
	real maximum_third_weight = 0.0f;
	bool found_skinned_triangle = false;

	match_assert(THIS_FILE, 1673, !TEST_BIT(status_flags, _connected_geometry_status_built_geometry_bit));

	if (forced_geometry_classification != NONE)
	{
		section->desired_geometry_classification = forced_geometry_classification;
	}

	match_assert(THIS_FILE, 1686, section->most_influential_node_index==NONE);

	for (long point_index = 0; point_index < section->temp_points.count; point_index++)
	{
		connected_point *point = section->temp_points.get_element(point_index);

		if (point_index == 0)
		{
			section->most_influential_node_index = point->node_indices[0];
		}
		else if (section->most_influential_node_index != point->node_indices[0])
		{
			section->most_influential_node_index = NONE;
		}

		maximum_second_weight = MAX(point->node_weights[1], maximum_second_weight);
		maximum_third_weight = MAX(point->node_weights[2], maximum_third_weight);
	}

	for (long triangle_index = 0; triangle_index < section->temp_triangles.count; triangle_index++)
	{
		connected_triangle *triangle = section->temp_triangles.get_element(triangle_index);

		match_assert(THIS_FILE, 1715, triangle->most_influential_node_index==NONE);

		for (long triangle_vertex_index = 0; triangle_vertex_index < k_vertices_per_triangle_count; triangle_vertex_index++)
		{
			connected_vertex *vertex = section->temp_vertices.get_element(triangle->vertex_indices[triangle_vertex_index]);
			connected_point *point = section->temp_points.get_element(vertex->point_index);

			if (triangle_vertex_index == 0)
			{
				triangle->most_influential_node_index = point->node_indices[0];
			}
			else if (triangle->most_influential_node_index != point->node_indices[0])
			{
				triangle->most_influential_node_index = NONE;
				break;
			}
		}

		if (triangle->most_influential_node_index == NONE)
		{
			found_skinned_triangle = true;
		}

		if (section->most_influential_node_index != NONE)
		{
			match_assert(THIS_FILE, 1740, triangle->most_influential_node_index==section->most_influential_node_index);
		}
	}

	if (section->desired_geometry_classification == _geometry_classification_rigid)
	{
		if (section->most_influential_node_index == NONE)
		{
			if (forced_geometry_classification == NONE)
			{
				match_report_warning(THIS_FILE, 1752)(error_state, "*couldn't apply desired geometry classification",
					"couldn't apply rigid geometry classification to section '%s'", section->name);
				section->desired_geometry_classification = NONE;
			}
			else
			{
				error(_error_silent, c_string_resource(3479).c_str(), c_string_converter(section->name).get_wide());
				success = false;
			}
		}
	}
	else if (section->desired_geometry_classification == _geometry_classification_rigid_boned)
	{
		if (found_skinned_triangle)
		{
			match_report_warning(THIS_FILE, 1774)(error_state, "*couldn't apply desired geometry classification",
				"couldn't apply rigid-boned geometry classification to section '%s'", section->name);
			match_assert(THIS_FILE, 1780, forced_geometry_classification==NONE);
			section->desired_geometry_classification = NONE;
		}
	}

	if (section->desired_geometry_classification == NONE)
	{
		if (maximum_second_weight <= k_minimum_node_weight)
		{
			if (section->most_influential_node_index != NONE)
			{
				section->geometry_classification = _geometry_classification_rigid;

				if (forced_geometry_classification == _geometry_classification_rigid)
				{
					section->node_index = section->most_influential_node_index;
				}
			}
			else if (!found_skinned_triangle)
			{
				section->geometry_classification = _geometry_classification_rigid_boned;
			}
			else
			{
				section->geometry_classification = _geometry_classification_skinned;
			}
		}
		else if (maximum_third_weight <= k_minimum_node_weight)
		{
			section->geometry_classification = _geometry_classification_skinned;
		}
		else
		{
			section->geometry_classification = _geometry_classification_skinned;
		}
	}
	else
	{
		section->geometry_classification = section->desired_geometry_classification;
	}

	if (section->geometry_classification == _geometry_classification_rigid_boned)
	{
		for (long triangle_index = 0; triangle_index < section->temp_triangles.count; triangle_index++)
		{
			connected_triangle *triangle = section->temp_triangles.get_element(triangle_index);

			match_assert(THIS_FILE, 1837, triangle->most_influential_node_index!=NONE);

			for (long triangle_vertex_index = 0; triangle_vertex_index < k_vertices_per_triangle_count; triangle_vertex_index++)
			{
				connected_vertex *vertex = section->temp_vertices.get_element(triangle->vertex_indices[triangle_vertex_index]);
				connected_point *point = section->temp_points.get_element(vertex->point_index);

				point_mash_node_weighting(point, triangle->most_influential_node_index, 1);
			}
		}
	}
	else
	{
		for (long point_index = 0; point_index < section->temp_points.count; point_index++)
		{
			connected_point *point = section->temp_points.get_element(point_index);

			switch (section->geometry_classification)
			{
			case _geometry_classification_world:
				point_mash_node_weighting(point, NONE, 0);
				break;

			case _geometry_classification_rigid:
				point_mash_node_weighting(point, section->most_influential_node_index, 1);
				break;

			case _geometry_classification_skinned:
				point_mash_node_weighting(point, NONE, MAXIMUM_NODE_INDICES_PER_CONNECTED_POINT);
				break;

			default:
				match_unreachable(THIS_FILE, 1872);
				break;
			}
		}
	}

	return success;
}

bool connected_geometry::add_intermediate_materials(intermediate_geometry const *intermediate_geometry)
{
	bool success = true;

	match_assert(THIS_FILE, 1891, intermediate_geometry);

	success = success && create_materials(intermediate_geometry);
	success = success && create_sections(intermediate_geometry);

	if (success)
	{
		SET_FLAG(status_flags, _connected_geometry_status_adding_materials_bit, false);
		assert_meta_info_is_valid();
	}

	return success;
}

bool connected_geometry::create_materials(intermediate_geometry const *intermediate_geometry)
{
	bool success = false;
	bool legacy_parsing = false;
	long material_index;

	match_assert(THIS_FILE, 1912, intermediate_geometry);

	if (!TEST_FLAG(parameter_flags, _connected_geometry_parameter_ignore_regions_bit))
	{
		bool found_identical_name = false;
		bool found_multipart_name = false;

		for (material_index = 0; material_index < intermediate_geometry->materials.count; material_index++)
		{
			intermediate_material const *material = intermediate_geometry->materials.get_element(material_index);

			if (wcscmp(material->name, material->shader_name) == 0)
			{
				found_identical_name = true;
			}
			else if (wcschr(material->name, ' '))
			{
				found_multipart_name = true;
				break;
			}
		}

		if (intermediate_geometry->materials.count > 0 && (found_identical_name || !found_multipart_name))
		{
			legacy_parsing = true;
			SET_FLAG(status_flags, _connected_geometry_status_legacy_material_names_bit, true);

			if (found_identical_name)
			{
				match_report_comment(THIS_FILE, 1944)(error_state,
					"found a material name exactly the same as its shader name, this is an old JMS file (model will be a single region)",
					"'%s': identical material/shader names found - assuming legacy parsing mode (single default region/permutation)",
					intermediate_geometry->name);
			}
			else
			{
				match_assert(THIS_FILE, 1951, !found_multipart_name);
				match_report_comment(THIS_FILE, 1952)(error_state,
					"no region/permutation found in material names, model will be a single region",
					"'%s': no multi-part materials found - assuming legacy parsing mode (single default region/permutation)",
					intermediate_geometry->name);
			}
		}
	}

	while (!success)
	{
		for (material_index = 0; material_index < intermediate_geometry->materials.count; material_index++)
		{
			intermediate_material const *material = intermediate_geometry->materials.get_element(material_index);
			parsed_intermediate_material *parsed_intermediate_material = parsed_intermediate_materials.get_element(material_index);
			/* not used; the name is a guess */
			long shader_index = NONE;

			if (wcscmp(material->name, L"none") == 0 ||
				(!legacy_parsing && !TEST_FLAG(parameter_flags, _connected_geometry_parameter_ignore_regions_bit) && wcscmp(material->name, L"") == 0))
			{
				parsed_intermediate_material->parse_success = false;
				csstrnzcpy(parsed_intermediate_material->parsed_material_name, material->name, NUMBEROF(parsed_intermediate_material->parsed_material_name));
				csstrnzcpy(parsed_intermediate_material->parsed_shader_name, material->shader_name, NUMBEROF(parsed_intermediate_material->parsed_shader_name));
			}
			else if (parse_intermediate_material_name(material->name, material->shader_name,
				!TEST_FLAG(parameter_flags, _connected_geometry_parameter_ignore_regions_bit),
				legacy_parsing, parsed_intermediate_material))
			{
				wchar_t shader_tag_path[256];
				long shader_group_tag;
				bool has_shader = false;
				bool uses_material_permutation = false;
				bool shader_is_transparent = false;
				bool newly_created;
				unsigned long material_flags;
				long texcoord_usage;

				if (TEST_FLAG(load_parameter_flags, _connected_geometry_load_shaders_bit))
				{
					has_shader = locate_shader(parsed_intermediate_material->parsed_shader_name, &intermediate_geometry->file, &shader_group_tag, shader_tag_path);

					char shader_tag_path_char[256];

					if (!WideCharToMultiByte(CP_UTF8, 0, shader_tag_path, NONE, shader_tag_path_char, NUMBEROF(shader_tag_path_char), NULL, NULL))
					{
						match_assert(THIS_FILE, 2006, false);
					}

					shader_is_transparent = shader_transparency_from_path(shader_tag_path_char);
				}

				if (TEST_FLAG(parameter_flags, _connected_geometry_parameter_ignore_LODs_bit))
				{
					parsed_intermediate_material->highest_LOD_index = NONE;
				}

				material_flags = compute_material_flags(parsed_intermediate_material->type, parsed_intermediate_material->flags,
					parsed_intermediate_material->parsed_material_name, parsed_intermediate_material->parsed_shader_name, false, has_shader, shader_is_transparent);

				if (TEST_FLAG(material_flags, _connected_material_render_bit))
				{
					texcoord_usage = parsed_intermediate_material->texcoord_usage;
				}
				else
				{
					texcoord_usage = 1;
				}

				if (!TEST_FLAG(material_flags, _connected_material_has_shader_bit))
				{
					has_shader = false;
				}

				if (has_shader ||
					parsed_intermediate_material->type == _connected_material_type_portal ||
					parsed_intermediate_material->type == _connected_material_type_sky ||
					parsed_intermediate_material->type == _connected_material_type_media)
				{
					uses_material_permutation = true;
				}
				else if (parsed_intermediate_material->material_permutation_index != 0)
				{
					match_assert(THIS_FILE, 2052, parsed_intermediate_material->type>=0 && parsed_intermediate_material->type<NUMBER_OF_CONNECTED_MATERIAL_TYPES);
					match_report_warning(THIS_FILE, 2055)(error_state, "material permutation discarded",
						"'%s': material '%s' type '%s' doesn't know how to use material permutation indices",
						intermediate_geometry->name, material->name, connected_material_type_names[parsed_intermediate_material->type]);
				}

				parsed_intermediate_material->connected_material_index = get_material(
					parsed_intermediate_material->type,
					material_flags,
					texcoord_usage,
					parsed_intermediate_material->parsed_shader_name,
					has_shader ? shader_group_tag : NONE,
					has_shader ? shader_tag_path : NULL,
					uses_material_permutation ? parsed_intermediate_material->material_permutation_index : 0,
					&parsed_intermediate_material->properties,
					true,
					&newly_created);
				match_assert(THIS_FILE, 2075, materials.is_valid_index(parsed_intermediate_material->connected_material_index));

				if (newly_created)
				{
					connected_material *connected_material = materials.get_element(parsed_intermediate_material->connected_material_index);

					connected_material->original_parsed_intermediate_material_index = material_index;
					csstrnzcpy(connected_material->original_material_name, parsed_intermediate_material->original_material_name, NUMBEROF(connected_material->original_material_name));
					csstrnzcpy(connected_material->original_shader_name, parsed_intermediate_material->original_shader_name, NUMBEROF(connected_material->original_shader_name));
				}

				success = true;
			}
			else
			{
				match_report_error(THIS_FILE, 2092)(error_state, "failed to parse MAX material name",
					"'%s': failed to parse MAX material name '%s'",
					intermediate_geometry->name, material->name);
			}
		}

		if (!success)
		{
			if (!legacy_parsing && intermediate_geometry->materials.count > 0)
			{
				legacy_parsing = true;
				match_report_warning(THIS_FILE, 2107)(error_state, "couldn't parse any MAX materials - trying to parse material names as legacy",
					"'%s': couldn't parse any of the %d MAX materials - ignoring region/permutation names and trying again",
					intermediate_geometry->name, intermediate_geometry->materials.count);
			}
			else
			{
				match_report_error(THIS_FILE, 2118)(error_state, "unable to parse any materials",
					"'%s': failed to successfully parse any of the %d MAX materials",
					intermediate_geometry->name, intermediate_geometry->materials.count);
				break;
			}
		}
	}

	return success;
}

long connected_geometry::create_section(intermediate_geometry const *intermediate_geometry, long material_index, long region_index, long permutation_index, long node_index)
{
	parsed_intermediate_material *material = parsed_intermediate_materials.get_element(material_index);
	connected_section *section;
	long LOD_index = material->highest_LOD_index;
	long section_index;
	bool created_section;

	if (!TEST_FLAG(parameter_flags, _connected_geometry_parameter_ignore_LODs_bit) && LOD_index == NONE)
	{
		if (TEST_FLAG(parameter_flags, _connected_geometry_parameter_verbose_bit) && !TEST_FLAG(status_flags, _connected_geometry_status_legacy_material_names_bit))
		{
			match_report_comment(THIS_FILE, 2152)(error_state, "material didn't specify an LOD index",
				"'%s': material '%s' needs to have an LOD index 'L*' in its name (e.g. 'L5 grunt torso')",
				intermediate_geometry->name, material->parsed_material_name);
		}

		LOD_index = 4;
	}

	section_index = get_section(region_index, permutation_index, LOD_index, node_index, true, &created_section);
	material->section_indices.new_element() = section_index;
	section = sections.get_element(section_index);
	section_add_jms_file(section_index, &intermediate_geometry->file);

	if (created_section)
	{
		section->desired_geometry_classification = material->desired_geometry_classification;
		section->geometry_classification = NONE;
		section->most_influential_node_index = NONE;

		intermediate_material const *intermediate_material = intermediate_geometry->materials.get_element(material_index);
		csstrnzcpy(section->intermediate_material_name, intermediate_material->name, NUMBEROF(section->intermediate_material_name));

		connected_region const *region = regions.get_element(region_index);
		connected_permutation const *permutation = region->permutations.get_element(permutation_index);

		char lod_name[256];
		char node_name[256];

		csstrnzcpy(lod_name, "", NUMBEROF(lod_name));
		csstrnzcpy(node_name, "", NUMBEROF(node_name));

		if (material->highest_LOD_index != NONE)
		{
			csnzprintf(lod_name, NUMBEROF(lod_name), "L%d ", material->highest_LOD_index + 1);
		}

		if (node_index != NONE)
		{
			intermediate_node const *intermediate_node = intermediate_geometry->nodes.get_element(node_index);

			csnzprintf(node_name, NUMBEROF(node_name), " %s", intermediate_node->name);
		}

		csnzprintf(section->name, NUMBEROF(section->name), L"%s%s %s%s", lod_name, permutation->name, region->name, node_name);
	}
	else
	{
		if (section->desired_geometry_classification != NONE && section->desired_geometry_classification != material->desired_geometry_classification)
		{
			match_report_error(THIS_FILE, 2220)(error_state, "different geometry classifications specified for section",
				"'%s': different geometry classifications specified for section #%d (material '%s')",
				intermediate_geometry->name, section_index, section->intermediate_material_name);
			material->parse_success = false;
		}
	}

	return section_index;
}

bool connected_geometry::create_sections(intermediate_geometry const *intermediate_geometry)
{
	bool success = true;

	match_assert(THIS_FILE, 2239, intermediate_geometry);

	if (TEST_FLAG(load_parameter_flags, _connected_geometry_load_sections_bit))
	{
		for (long material_index = 0; material_index < intermediate_geometry->materials.count; material_index++)
		{
			parsed_intermediate_material *material = parsed_intermediate_materials.get_element(material_index);

			if (material->parse_success)
			{
				long region_index = get_region(material->region_name, true, NULL);
				match_assert(THIS_FILE, 2256, regions.is_valid_index(region_index));

				long permutation_index = region_get_permutation(region_index, material->permutation_name, true, NULL);
				match_assert(THIS_FILE, 2260, (regions.get_element(region_index))->permutations.is_valid_index(permutation_index));

				if (TEST_FLAG(load_parameter_flags, _connected_geometry_load_sections_by_node_bit))
				{
					for (long node_index = 0; node_index < intermediate_geometry->nodes.count; node_index++)
					{
						create_section(intermediate_geometry, material_index, region_index, permutation_index, node_index);
					}
				}
				else
				{
					create_section(intermediate_geometry, material_index, region_index, permutation_index, NONE);
				}
			}
		}
	}
	else
	{
		long material_index;

		if (sections.count == 0)
		{
			connected_section *section;
			long section_index = add_section(NONE, NONE, NONE, NONE);

			section = sections.get_element(section_index);

			csstrnzcpy(section->intermediate_material_name, L"none", NUMBEROF(section->intermediate_material_name));
			csstrnzcpy(section->name, L"global", NUMBEROF(section->name));
			section_add_jms_file(section_index, &intermediate_geometry->file);
		}

		for (material_index = 0; material_index < intermediate_geometry->materials.count; material_index++)
		{
			parsed_intermediate_material *material = parsed_intermediate_materials.get_element(material_index);

			material->section_indices.new_element() = 0;
		}
	}

	if (sections.count == 0)
	{
		match_report_error(THIS_FILE, 2314)(error_state, "failed to parse all material names",
			"'%s'", intermediate_geometry->name);
		success = false;
	}

	return success;
}

bool connected_geometry::add_intermediate_nodes(intermediate_geometry const *intermediate_geometry)
{
	bool success = true;

	match_assert(THIS_FILE, 2330, intermediate_geometry);

	if (intermediate_geometry_count == 0)
	{
		match_assert(THIS_FILE, 2337, nodes.count == 0);

		nodes.resize(intermediate_geometry->nodes.count);

		for (long node_index = 0; node_index < intermediate_geometry->nodes.count; node_index++)
		{
			intermediate_node const *intermediate_node = intermediate_geometry->nodes.get_element(node_index);
			connected_node *node = nodes.get_element(node_index);

			csstrnzcpy(node->name, intermediate_node->name, NUMBEROF(node->name));
			node->parent_node_index = intermediate_node->parent_node_index;
			node->first_child_node_index = intermediate_node->first_child_node_index;
			node->next_sibling_node_index = intermediate_node->next_sibling_node_index;
			node->import_node_index = intermediate_node->original_node_index;
			node->default_orientation = intermediate_node->orientation;

			if (node_index == 0)
			{
				match_assert(THIS_FILE, 2356, node->parent_node_index==NONE);
				matrix4x3_from_orientation(&node->default_transformation_from_root, &node->default_orientation);
			}
			else
			{
				connected_node *parent_node = nodes.get_element(node->parent_node_index);
				real_matrix4x3 child_transformation;

				match_assert(THIS_FILE, 2365, node->parent_node_index<node_index);
				matrix4x3_from_orientation(&child_transformation, &node->default_orientation);
				matrix4x3_multiply(&parent_node->default_transformation_from_root, &child_transformation, &node->default_transformation_from_root);
			}
		}
	}
	else if (nodes.count == intermediate_geometry->nodes.count)
	{
		for (long node_index = 0; success && node_index < intermediate_geometry->nodes.count; node_index++)
		{
			intermediate_node const *intermediate_node = intermediate_geometry->nodes.get_element(node_index);
			connected_node *node = nodes.get_element(node_index);

			success = false;

			if (wcsncmp(intermediate_node->name, node->name, NUMBEROF(node->name)) == 0)
			{
				if (intermediate_node->parent_node_index == node->parent_node_index)
				{
					if (intermediate_node->first_child_node_index == node->first_child_node_index)
					{
						if (intermediate_node->next_sibling_node_index == node->next_sibling_node_index)
						{
							if (realcmp(intermediate_node->orientation.rotation.w, node->default_orientation.rotation.w) &&
								realcmp(intermediate_node->orientation.rotation.v.i, node->default_orientation.rotation.v.i) &&
								realcmp(intermediate_node->orientation.rotation.v.j, node->default_orientation.rotation.v.j) &&
								realcmp(intermediate_node->orientation.rotation.v.k, node->default_orientation.rotation.v.k) &&
								realcmp(intermediate_node->orientation.translation.x, node->default_orientation.translation.x) &&
								realcmp(intermediate_node->orientation.translation.y, node->default_orientation.translation.y) &&
								realcmp(intermediate_node->orientation.translation.z, node->default_orientation.translation.z) &&
								realcmp(intermediate_node->orientation.scale, node->default_orientation.scale))
							{
								success = true;
							}
							else
							{
								match_report_error(THIS_FILE, 2401)(error_state, "node graph doesn't match previous files",
									"'%s': node '%s' orientation does not match", intermediate_geometry->name, intermediate_node->name);
							}
						}
						else
						{
							match_report_error(THIS_FILE, 2410)(error_state, "node graph doesn't match previous files",
								"'%s': node '%s' sibling does not match", intermediate_geometry->name, intermediate_node->name);
						}
					}
					else
					{
						match_report_error(THIS_FILE, 2419)(error_state, "node graph doesn't match previous files",
							"'%s': node '%s' child does not match", intermediate_geometry->name, intermediate_node->name);
					}
				}
				else
				{
					match_report_error(THIS_FILE, 2428)(error_state, "node graph doesn't match previous files",
						"'%s': node '%s' parent does not match", intermediate_geometry->name, intermediate_node->name);
				}
			}
			else
			{
				match_report_error(THIS_FILE, 2437)(error_state, "node graph doesn't match previous files",
					"'%s': node '%s' name does not match (was '%s')", intermediate_geometry->name, intermediate_node->name, node->name);
			}

			if (!success)
			{
				break;
			}
		}
	}
	else
	{
		match_report_error(THIS_FILE, 2453)(error_state, "node graph doesn't match previous files",
			"'%s': node count %d does not match (was %d)", intermediate_geometry->name, intermediate_geometry->nodes.count, nodes.count);
		success = false;
	}

	SET_FLAG(status_flags, _connected_geometry_status_adding_nodes_bit, false);
	assert_meta_info_is_valid();

	return success;
}

bool connected_geometry::add_intermediate_markers(intermediate_geometry const *intermediate_geometry)
{
	bool success = true;
	long marker_index;
	long first_marker_index = markers.count;

	match_assert(THIS_FILE, 2476, intermediate_geometry);

	markers.resize(first_marker_index + intermediate_geometry->markers.count);

	for (marker_index = 0; marker_index < intermediate_geometry->markers.count; marker_index++)
	{
		intermediate_marker const *intermediate_marker = intermediate_geometry->markers.get_element(marker_index);
		connected_marker *marker = markers.get_element(first_marker_index + marker_index);

		marker->region_index = NONE;
		marker->permutation_index = NONE;
		marker->node_index = intermediate_marker->node_index;
		marker->orientation = intermediate_marker->orientation;
		csstrnzcpy(marker->jms_filename, intermediate_marker->jms_name, NUMBEROF(marker->jms_filename));

		if (wcscmp(intermediate_marker->name, L"") == 0)
		{
			csstrnzcpy(marker->name, L"unnamed", NUMBEROF(marker->name));
		}
		else
		{
			wchar_t name_buffer[256];

			csstrnzcpy(name_buffer, intermediate_marker->name, NUMBEROF(name_buffer));

			wchar_t *open_parenthesis = wcschr(name_buffer, '(');
			wchar_t *close_parenthesis = wcschr(name_buffer, ')');

			if (!open_parenthesis && !close_parenthesis)
			{
				/* no region and permutation */
			}
			else if (!open_parenthesis || !close_parenthesis || close_parenthesis <= open_parenthesis)
			{
				match_report_error(THIS_FILE, 2513)(error_state, "marker name has bad parentheses",
					"'%s': marker '%s' has bad parentheses - format must be '(permutation region) name'",
					intermediate_geometry->name, name_buffer);
			}
			else
			{
				wchar_t permutation_name[k_tag_string_length];
				wchar_t region_name[k_tag_string_length];
				wchar_t *ptr;
				wchar_t *perm_ptr;
				wchar_t *region_ptr;
				long region_index;
				bool found_region;

				for (ptr = open_parenthesis + 1, perm_ptr = permutation_name; ptr < close_parenthesis && !isspace(*ptr); ptr++, perm_ptr++)
				{
					match_assert(THIS_FILE, 2530, perm_ptr - permutation_name < (k_tag_string_length-1));
					*perm_ptr = *ptr;
				}

				*perm_ptr = '\0';

				for (; ptr < close_parenthesis && iswspace(*ptr); ptr++)
				{
				}

				for (region_ptr = region_name; ptr < close_parenthesis && !iswspace(*ptr); ptr++, region_ptr++)
				{
					match_assert(THIS_FILE, 2543, region_ptr - region_name < (k_tag_string_length-1));
					*region_ptr = *ptr;
				}

				*region_ptr = '\0';

				found_region = false;

				for (region_index = 0; region_index < regions.count; region_index++)
				{
					connected_region const *region = regions.get_element(region_index);

					if (wcscmp(region->name, region_name) == 0)
					{
						long permutation_index;
						bool found_permutation = false;

						for (permutation_index = 0; permutation_index < region->permutations.count; permutation_index++)
						{
							connected_permutation const *permutation = region->permutations.get_element(permutation_index);

							if (wcscmp(permutation->name, permutation_name) == 0)
							{
								marker->region_index = region_index;
								marker->permutation_index = permutation_index;
								found_permutation = true;
								break;
							}
						}

						if (!found_permutation)
						{
							error(_error_silent, c_string_resource(3480).c_str(), c_string_converter(name_buffer).get_wide(), c_string_converter(permutation_name).get_wide(), c_string_converter(region->name).get_wide());
						}

						found_region = true;
						break;
					}
				}

				if (!found_region)
				{
					error(_error_silent, c_string_resource(3481).c_str(), c_string_converter(name_buffer).get_wide(), c_string_converter(region_name).get_wide());
				}

				for (ptr = open_parenthesis; ptr <= close_parenthesis; ptr++)
				{
					*ptr = ' ';
				}
			}

			name_buffer[NUMBEROF(name_buffer) - 1] = '\0';

			/* remove the spaces around the name */
			wchar_t *ptr;

			for (ptr = name_buffer + wcslen(name_buffer) - 1; ptr >= name_buffer && iswspace(*ptr); ptr--)
			{
				*ptr = '\0';
			}

			for (ptr = name_buffer; iswspace(*ptr); ptr++)
			{
			}

			csstrnzcpy(marker->name, ptr, NUMBEROF(marker->name));
		}
	}

	SET_FLAG(status_flags, _connected_geometry_status_adding_markers_bit, false);
	assert_meta_info_is_valid();

	return success;
}

bool connected_geometry::add_environment_objects(intermediate_geometry const *intermediate_geometry)
{
	bool success = true;
	long first_palette_index = environment_object_palette.count;

	environment_object_palette.resize(first_palette_index + intermediate_geometry->instance_paths.count);

	for (long palette_index = 0; palette_index < intermediate_geometry->instance_paths.count; palette_index++)
	{
		intermediate_instance_path const *instance_path = intermediate_geometry->instance_paths.get_element(palette_index);
		connected_environment_object_palette_entry *palette_entry = environment_object_palette.get_element(palette_index + first_palette_index);
		char immediate_parent_source_directory[256];
		char source_directory_path[256];
		s_file_reference source_file;
		char path_char[260];

		if (!WideCharToMultiByte(CP_UTF8, 0, instance_path->path, NONE, path_char, NUMBEROF(path_char), NULL, NULL))
		{
			match_assert(THIS_FILE, 2652, false);
		}

		file_reference_create_from_path(&source_file, path_char, false);
		file_reference_get_parent_directory(&source_file, immediate_parent_source_directory);
		file_reference_get_directory(&source_file, source_directory_path);

		char const *directory = source_directory_path;
		char const *relative_path = strstr(directory, "\\data\\");

		if (relative_path)
		{
			relative_path += sizeof("\\data\\") - 1;

			if (csstricmp(immediate_parent_source_directory, render_directory_name) != 0)
			{
				if (!MultiByteToWideChar(CP_UTF8, 0, relative_path, NONE, palette_entry->name, NUMBEROF(palette_entry->name)))
				{
					match_assert(THIS_FILE, 2673, false);
				}

				csstrnzcat(palette_entry->name, L"\\", NUMBEROF(palette_entry->name));
				csstrnzcat(palette_entry->name, instance_path->name, NUMBEROF(palette_entry->name));
				csstrnzcat(palette_entry->name, L"\\", NUMBEROF(palette_entry->name));
				csstrnzcat(palette_entry->name, instance_path->name, NUMBEROF(palette_entry->name));
			}
			else
			{
				s_file_reference source_directory;
				char xref_root_path[256];
				char single_xref_name[256];

				/* the tag has the name of the directory that contains the render directory */
				file_reference_create_from_path(&source_directory, relative_path, true);
				file_reference_remove_directory(&source_directory);
				file_reference_get_parent_directory(&source_directory, single_xref_name);
				file_reference_get_directory(&source_directory, xref_root_path);
				csstrnzcpy(path_char, xref_root_path, 256);
				csstrnzcat(path_char, "\\", 256);
				csstrnzcat(path_char, single_xref_name, 256);

				if (!MultiByteToWideChar(CP_UTF8, 0, path_char, NONE, palette_entry->name, NUMBEROF(palette_entry->name)))
				{
					match_assert(THIS_FILE, 2698, false);
				}
			}
		}
		else
		{
			error(_error_silent, c_string_resource(3482).c_str(), c_string_converter(instance_path->path).get_wide());
			success = false;
		}
	}

	{
		c_hash_table<long, char> structure_object_name_table;

		structure_object_name_table.create("structure object names", 0x8000, 0x4000, string_hash_table_hash_function, string_hash_table_compare_function, THIS_FILE, 2722, g_normal_allocation);

		bool object_names_valid = structure_object_name_table.created();
		long first_object_index = environment_objects.count;

		match_assert(THIS_FILE, 2728, intermediate_geometry);
		environment_objects.resize(first_object_index + intermediate_geometry->instance_markers.count);

		for (long environment_object_index = 0; environment_object_index < intermediate_geometry->instance_markers.count; environment_object_index++)
		{
			intermediate_instance_marker const *instance_marker = intermediate_geometry->instance_markers.get_element(environment_object_index);
			connected_environment_object *object = environment_objects.get_element(first_object_index + environment_object_index);
			object->xref_path_index = first_palette_index + instance_marker->path_index;

			object->unique_identifier = instance_marker->unique_identifier;
			object->orientation = instance_marker->orientation;
			object->object_definition_tag = NONE;
			csstrnzcpy(object->name, instance_marker->name, NUMBEROF(object->name));
			csstrnzcpy(object->object_name, L"", NUMBEROF(object->object_name));

			/* ?type? */
			wchar_t const *type_name = wcschr(instance_marker->name, '?');

			if (type_name)
			{
				unsigned long type_name_length;

				type_name++;

				wchar_t const *type_name_end = wcschr(type_name, '?');

				if (type_name_end)
				{
					type_name_length = type_name_end - type_name;
				}
				else
				{
					type_name_length = wcslen(type_name);
				}

				for (e_object_type object_type = (e_object_type)0; object_type < NUMBER_OF_OBJECT_TYPES; ++object_type)
				{
					object_type_definition const *definition = object_type_definition_get(object_type);
					wchar_t name_wide[260];

					if (!MultiByteToWideChar(CP_UTF8, 0, definition->name, NONE, name_wide, NUMBEROF(name_wide)))
					{
						match_assert(THIS_FILE, 2772, false);
					}

					if (definition->placement_tag_block_offset != NONE &&
						definition->palette_tag_block_offset != NONE &&
						_wcsnicmp(type_name, name_wide, type_name_length) == 0)
					{
						object->object_definition_tag = definition->group_tag;
						break;
					}
				}
			}

			/* "name" */
			wchar_t const *object_name = wcschr(instance_marker->name, '"');

			if (object_name)
			{
				unsigned long object_name_length;

				object_name++;

				wchar_t const *object_name_end = wcschr(object_name, '"');

				if (object_name_end)
				{
					object_name_length = object_name_end - object_name;
				}
				else
				{
					object_name_length = wcslen(object_name);
				}

				if (object_name_length < NUMBEROF(object->object_name))
				{
					csstrnzcpy(object->object_name, object_name, object_name_length + 1);
				}
				else
				{
					error(_error_silent, c_string_resource(3483).c_str(),
						object_name_length, object_name, NUMBEROF(object->object_name) - 1, object_name);
					csstrnzcpy(object->object_name, object_name, NUMBEROF(object->object_name));
				}

				if (object_names_valid)
				{
					long other_structure_object_index;
					char object_name_char[260];

					if (!WideCharToMultiByte(CP_UTF8, 0, object->object_name, NONE, object_name_char, NUMBEROF(object_name_char), NULL, NULL))
					{
						match_assert(THIS_FILE, 2822, false);
					}

					if (structure_object_name_table.find(object_name_char, &other_structure_object_index))
					{
						intermediate_instance_marker const *other_instance_marker = intermediate_geometry->instance_markers.get_element(other_structure_object_index);

						error(_error_silent, c_string_resource(3484).c_str(), c_string_converter(other_instance_marker->name).get_wide(), c_string_converter(instance_marker->name).get_wide());
					}
					else
					{
						structure_object_name_table.add(object_name_char, &environment_object_index);
					}
				}
			}
		}

		if (structure_object_name_table.created())
		{
			structure_object_name_table.dispose(THIS_FILE, 2845);
		}
	}

	if (!success)
	{
		error(_error_silent, c_string_resource(3485).c_str());
		error(_error_silent, c_string_resource(3486).c_str());
		error(_error_silent, c_string_resource(3487).c_str());
	}

	SET_FLAG(status_flags, _connected_geometry_status_adding_environment_objects_bit, false);
	assert_meta_info_is_valid();

	return success;
}

bool connected_geometry::add_intermediate_vertices_and_triangles(intermediate_geometry const *intermediate_geometry)
{
	bool success = true;
	long material_index;
	long intermediate_triangle_index;
	long intermediate_vertex_index;
	long section_index;
	long failed_triangle_count = 0;
	long unattached_vertex_count = 0;
	long *material_failed_triangle_counts;
	unsigned long *vertex_section_flags;
	long *section_vertex_indices;
	long *triangle_section_indices;
	long *section_triangle_indices;
	long *section_vertex_counts;
	long *section_triangle_counts;

	match_assert(THIS_FILE, 2881, intermediate_geometry);

	if (intermediate_geometry->vertices.count == 0 || intermediate_geometry->triangles.count == 0)
	{
		SET_FLAG(status_flags, _connected_geometry_status_adding_vertices_and_triangles_bit, false);
		return true;
	}

	section_vertex_indices = match_new_array(THIS_FILE, 2893, long, intermediate_geometry->vertices.count * sections.count);
	vertex_section_flags = match_new_array(THIS_FILE, 2894, unsigned long, BIT_VECTOR_SIZE_IN_LONGS(intermediate_geometry->vertices.count * sections.count));
	triangle_section_indices = match_new_array(THIS_FILE, 2895, long, intermediate_geometry->triangles.count);
	section_triangle_indices = match_new_array(THIS_FILE, 2896, long, intermediate_geometry->triangles.count);
	material_failed_triangle_counts = match_new_array(THIS_FILE, 2897, long, parsed_intermediate_materials.count);
	section_vertex_counts = match_new_array(THIS_FILE, 2898, long, sections.count);
	section_triangle_counts = match_new_array(THIS_FILE, 2899, long, sections.count);

	csmemset(material_failed_triangle_counts, 0, parsed_intermediate_materials.count * sizeof(long));
	csmemset(section_vertex_indices, NONE, intermediate_geometry->vertices.count * sections.count * sizeof(long));
	csmemset(vertex_section_flags, 0, BIT_VECTOR_SIZE_IN_LONGS(intermediate_geometry->vertices.count * sections.count) * sizeof(unsigned long));
	csmemset(triangle_section_indices, NONE, intermediate_geometry->triangles.count * sizeof(long));
	csmemset(section_triangle_indices, NONE, intermediate_geometry->triangles.count * sizeof(long));

	for (section_index = 0; section_index < sections.count; section_index++)
	{
		connected_section *section = sections.get_element(section_index);

		section_vertex_counts[section_index] = section->temp_vertices.count;
		section_triangle_counts[section_index] = section->temp_triangles.count;
	}

	progress_new(c_string_resource(5081).c_str());

	for (intermediate_triangle_index = 0; intermediate_triangle_index < intermediate_geometry->triangles.count; intermediate_triangle_index++)
	{
		intermediate_triangle const *intermediate_triangle = intermediate_geometry->triangles.get_element(intermediate_triangle_index);
		parsed_intermediate_material *material = parsed_intermediate_materials.get_element(intermediate_triangle->material_index);
		long triangle_vertex_index;

		progress_update(intermediate_triangle_index, intermediate_geometry->triangles.count);

		section_index = NONE;

		if (material->section_indices.count == 0)
		{
			/* no section */
		}
		else if (material->section_indices.count == 1)
		{
			section_index = material->section_indices.element(0);
		}
		else
		{
			long maximal_node_indices[k_vertices_per_triangle_count];
			long node_index;

			for (triangle_vertex_index = 0; triangle_vertex_index < k_vertices_per_triangle_count; triangle_vertex_index++)
			{
				long local_intermediate_vertex_index = intermediate_triangle->vertex_indices[triangle_vertex_index];
				intermediate_vertex const *intermediate_vertex = intermediate_geometry->vertices.get_element(local_intermediate_vertex_index);

				maximal_node_indices[triangle_vertex_index] = intermediate_vertex->node_indices[0];
			}

			node_index = find_triangle_node_index(maximal_node_indices);

			if (material->section_indices.count > 0)
			{
				for (long material_section_index = 0; material_section_index < material->section_indices.count; material_section_index++)
				{
					long test_section_index = material->section_indices.element(material_section_index);
					connected_section *section = sections.get_element(test_section_index);

					if (section->node_index == node_index)
					{
						section_index = test_section_index;
						break;
					}
				}
			}
			else
			{
				for (long test_section_index = 0; test_section_index < sections.count; test_section_index++)
				{
					connected_section *section = sections.get_element(test_section_index);

					if (section->node_index == node_index)
					{
						section_index = test_section_index;
						break;
					}
				}
			}
		}

		if (section_index == NONE)
		{
			material_failed_triangle_counts[intermediate_triangle->material_index]++;
			failed_triangle_count++;
		}
		else
		{
			match_assert(THIS_FILE, 2999, sections.is_valid_index(section_index));

			triangle_section_indices[intermediate_triangle_index] = section_index;
			section_triangle_indices[intermediate_triangle_index] = section_triangle_counts[section_index]++;

			for (triangle_vertex_index = 0; triangle_vertex_index < k_vertices_per_triangle_count; triangle_vertex_index++)
			{
				long local_intermediate_vertex_index = intermediate_triangle->vertex_indices[triangle_vertex_index];
				long section_vertex_index = local_intermediate_vertex_index * sections.count + section_index;

				match_assert(THIS_FILE, 3009, intermediate_geometry->vertices.is_valid_index(local_intermediate_vertex_index));

				if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 3012, vertex_section_flags), section_vertex_index))
				{
					section_vertex_indices[section_vertex_index] = section_vertex_counts[section_index]++;
					BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 3015, vertex_section_flags), section_vertex_index, true);
				}
			}
		}
	}

	for (section_index = 0; section_index < sections.count; section_index++)
	{
		connected_section *section = sections.get_element(section_index);

		section->temp_points.resize(section_vertex_counts[section_index]);
		section->temp_vertices.resize(section_vertex_counts[section_index]);
		section->temp_triangles.resize(section_triangle_counts[section_index]);
	}

	progress_new(c_string_resource(5082).c_str());

	for (intermediate_vertex_index = 0; intermediate_vertex_index < intermediate_geometry->vertices.count; intermediate_vertex_index++)
	{
		intermediate_vertex const *intermediate_vertex = intermediate_geometry->vertices.get_element(intermediate_vertex_index);
		bool attached = false;

		progress_update(intermediate_vertex_index, intermediate_geometry->vertices.count);

		for (section_index = 0; section_index < sections.count; section_index++)
		{
			long section_vertex_index = intermediate_vertex_index * sections.count + section_index;
			long vertex_index = section_vertex_indices[section_vertex_index];

			if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 3045, vertex_section_flags), section_vertex_index))
			{
				connected_section *section = sections.get_element(section_index);

				match_assert(THIS_FILE, 3049, section->temp_vertices.is_valid_index(vertex_index));

				connected_vertex *vertex = section->temp_vertices.get_element(section_vertex_indices[section_vertex_index]);
				vertex->section_index = NONE;
				vertex->material_index = NONE;
				vertex->point_index = section_vertex_indices[section_vertex_index];
				csmemcpy(vertex->texcoords, intermediate_vertex->texcoords, sizeof(vertex->texcoords));
				vertex->normal = intermediate_vertex->normal;

				connected_point *point = section->temp_points.get_element(section_vertex_indices[section_vertex_index]);
				point->section_index = NONE;
				point->position = intermediate_vertex->position;
				csmemcpy(point->node_indices, intermediate_vertex->node_indices, sizeof(point->node_indices));
				csmemcpy(point->node_weights, intermediate_vertex->node_weights, sizeof(point->node_weights));

				attached = true;
			}
			else
			{
				match_assert(THIS_FILE, 3074, vertex_index == NONE);
			}
		}

		if (!attached)
		{
			unattached_vertex_count++;
		}
	}

	progress_new(c_string_resource(5083).c_str());

	for (intermediate_triangle_index = 0; intermediate_triangle_index < intermediate_geometry->triangles.count; intermediate_triangle_index++)
	{
		intermediate_triangle const *intermediate_triangle = intermediate_geometry->triangles.get_element(intermediate_triangle_index);

		progress_update(intermediate_triangle_index, intermediate_geometry->triangles.count);

		long section_index = triangle_section_indices[intermediate_triangle_index];

		if (section_index != NONE)
		{
			parsed_intermediate_material const *material = parsed_intermediate_materials.get_element(intermediate_triangle->material_index);
			connected_section *section = sections.get_element(section_index);
			connected_triangle *triangle;
			long triangle_vertex_index;
			long section_triangle_index = section_triangle_indices[intermediate_triangle_index];

			triangle = section->temp_triangles.get_element(section_triangle_index);

			long material_index = material->connected_material_index;

			if (material_index == NONE)
			{
				unsigned long material_flags = 0;
				/* not used; the name is a guess */
				long texcoord_usage = 0;

				if (TEST_FLAG(load_parameter_flags, _connected_geometry_load_shaders_bit))
				{
					material_flags |= FLAG(_connected_material_render_bit) | FLAG(_connected_material_render_visible_bit) | FLAG(_connected_material_render_two_sided_bit);
				}

				if (TEST_FLAG(load_parameter_flags, _connected_geometry_load_collision_bit))
				{
					material_flags |= FLAG(_connected_material_collision_bsp_bit) | FLAG(_connected_material_collision_bit) | FLAG(_connected_material_collision_two_sided_bit);
				}

				material_index = get_material(_connected_material_type_normal, material_flags, 0, L"unknown", NONE, NULL, 0, NULL, true, NULL);
			}

			match_assert(THIS_FILE, 3140, materials.is_valid_index(material_index));

			triangle->section_index = NONE;
			triangle->subsection_index = NONE;
			triangle->most_influential_node_index = NONE;
			triangle->material_index = material_index;

			for (triangle_vertex_index = 0; triangle_vertex_index < k_vertices_per_triangle_count; triangle_vertex_index++)
			{
				long section_vertex_index = intermediate_triangle->vertex_indices[triangle_vertex_index] * sections.count + section_index;

				triangle->vertex_indices[triangle_vertex_index] = section_vertex_indices[section_vertex_index];
				match_assert(THIS_FILE, 3154, section->temp_vertices.is_valid_index(triangle->vertex_indices[triangle_vertex_index]));
			}

			csmemset(triangle->edge_designators, NONE, sizeof(triangle->edge_designators));
			triangle->plane_designator = NONE;
		}
	}

	if (failed_triangle_count > 0)
	{
		match_report_warning(THIS_FILE, 3164)(error_state, "*couldn't find correct section for some triangles",
			"couldn't find correct section for %d triangles - maybe the material names are invalid?", failed_triangle_count);

		for (material_index = 0; material_index < intermediate_geometry->materials.count; material_index++)
		{
			if (material_failed_triangle_counts[material_index] > 0)
			{
				parsed_intermediate_material const *material = parsed_intermediate_materials.get_element(material_index);

				error(_error_silent, c_string_resource(3488).c_str(), material_index, c_string_converter(material->parsed_material_name).get_wide(), c_string_converter(material->parsed_shader_name).get_wide(), material_failed_triangle_counts[material_index]);
			}
		}
	}

	if (unattached_vertex_count > 0)
	{
		error(_error_silent, c_string_resource(3489).c_str(), c_string_converter(intermediate_geometry->name).get_wide(), unattached_vertex_count);
	}

	match_delete_array(THIS_FILE, 3191, vertex_section_flags);
	match_delete_array(THIS_FILE, 3192, section_vertex_indices);
	match_delete_array(THIS_FILE, 3193, triangle_section_indices);
	match_delete_array(THIS_FILE, 3194, section_triangle_indices);
	match_delete_array(THIS_FILE, 3195, material_failed_triangle_counts);
	match_delete_array(THIS_FILE, 3196, section_vertex_counts);
	match_delete_array(THIS_FILE, 3197, section_triangle_counts);

	SET_FLAG(status_flags, _connected_geometry_status_adding_vertices_and_triangles_bit, false);
	assert_meta_info_is_valid();

	return success;
}

void connected_geometry::apply_orientation_to_model_space(void)
{
	if (!realcmp(orientation_to_model_space.rotation.w, global_identity_orientation->rotation.w) ||
		!realcmp(orientation_to_model_space.rotation.v.i, global_identity_orientation->rotation.v.i) ||
		!realcmp(orientation_to_model_space.rotation.v.j, global_identity_orientation->rotation.v.j) ||
		!realcmp(orientation_to_model_space.rotation.v.k, global_identity_orientation->rotation.v.k) ||
		!realcmp(orientation_to_model_space.translation.x, global_identity_orientation->translation.x) ||
		!realcmp(orientation_to_model_space.translation.y, global_identity_orientation->translation.y) ||
		!realcmp(orientation_to_model_space.translation.z, global_identity_orientation->translation.z) ||
		!realcmp(orientation_to_model_space.scale, global_identity_orientation->scale))
	{
		real_matrix4x3 local_default_orientation_as_matrix;

		matrix4x3_from_orientation(&local_default_orientation_as_matrix, &orientation_to_model_space);

		for (long node_index = 0; node_index < nodes.count; node_index++)
		{
			connected_node *node = nodes.get_element(node_index);

			matrix4x3_multiply(&node->default_transformation_from_root, &local_default_orientation_as_matrix, &node->default_transformation_from_root);
			orientations_multiply(&orientation_to_model_space, &node->default_orientation, &node->default_orientation);
		}

		for (long marker_index = 0; marker_index < markers.count; marker_index++)
		{
			connected_marker *marker = markers.get_element(marker_index);

			orientations_multiply(&orientation_to_model_space, &marker->orientation, &marker->orientation);
		}

		for (long section_index = 0; section_index < sections.count; section_index++)
		{
			connected_section *section = sections.get_element(section_index);

			for (long point_index = 0; point_index < section->temp_points.count; point_index++)
			{
				connected_point *point = section->temp_points.get_element(point_index);

				matrix4x3_transform_point(&local_default_orientation_as_matrix, &point->position, &point->position);
			}

			for (long vertex_index = 0; vertex_index < section->temp_vertices.count; vertex_index++)
			{
				connected_vertex *vertex = section->temp_vertices.get_element(vertex_index);

				matrix4x3_transform_normal(&local_default_orientation_as_matrix, &vertex->normal, &vertex->normal);
			}
		}
	}
}
