/* ---------- headers */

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

static char const *connected_material_type_names[NUMBER_OF_CONNECTED_MATERIAL_TYPES] =
{
	"UNUSED",
	"sky",
	"portal",
	"weatherpoly",
	"seamsealer",
	"media",
	"unused"
};

static char const *connected_material_property_names[NUMBER_OF_CONNECTED_MATERIAL_PROPERTIES] =
{
	"lm",
	"lp",
	"hl",
	"ds"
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
	bool success;
	long material_index;

	match_assert(THIS_FILE, 105, intermediate_geometry);
	match_assert(THIS_FILE, 106, parameters);
	match_assert(THIS_FILE, 109, !TEST_BIT(status_flags, _connected_geometry_status_built_geometry_bit));

	load_parameter_flags = parameters->flags;

	if (forced_geometry_classification != NONE)
	{
		match_assert(THIS_FILE, 115, forced_geometry_classification == parameters->forced_geometry_classification);
	}
	else
	{
		forced_geometry_classification = parameters->forced_geometry_classification;
	}

	parsed_intermediate_materials.resize(intermediate_geometry->materials.count);

	for (material_index = 0; material_index < intermediate_geometry->materials.count; material_index++)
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

	success =
		add_intermediate_materials(intermediate_geometry) &&
		add_intermediate_nodes(intermediate_geometry) &&
		add_intermediate_markers(intermediate_geometry) &&
		add_environment_objects(intermediate_geometry) &&
		add_intermediate_vertices_and_triangles(intermediate_geometry);

	parsed_intermediate_materials.clear();

	if (success)
	{
		assert_meta_info_is_valid();
	}

	return success;
}

long connected_geometry::find_triangle_node_index(long const *point_node_indices)
{
	long node_index;

	match_assert(THIS_FILE, 185, point_node_indices);
	match_assert(THIS_FILE, 186, nodes.count > 0);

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

	match_assert(THIS_FILE, 217, nodes.is_valid_index(node_index));

	return node_index;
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
		long node_index;
		long marker_index;
		long section_index;

		matrix4x3_from_orientation(&local_default_orientation_as_matrix, &orientation_to_model_space);

		for (node_index = 0; node_index < nodes.count; node_index++)
		{
			connected_node *node = nodes.get_element(node_index);

			matrix4x3_multiply(&node->default_transformation_from_root, &local_default_orientation_as_matrix, &node->default_transformation_from_root);
			orientations_multiply(&orientation_to_model_space, &node->default_orientation, &node->default_orientation);
		}

		for (marker_index = 0; marker_index < markers.count; marker_index++)
		{
			connected_marker *marker = markers.get_element(marker_index);

			orientations_multiply(&orientation_to_model_space, &marker->orientation, &marker->orientation);
		}

		for (section_index = 0; section_index < sections.count; section_index++)
		{
			connected_section *section = sections.get_element(section_index);
			long point_index;
			long vertex_index;

			for (point_index = 0; point_index < section->temp_points.count; point_index++)
			{
				connected_point *point = section->temp_points.get_element(point_index);

				matrix4x3_transform_point(&local_default_orientation_as_matrix, &point->position, &point->position);
			}

			for (vertex_index = 0; vertex_index < section->temp_vertices.count; vertex_index++)
			{
				connected_vertex *vertex = section->temp_vertices.get_element(vertex_index);

				matrix4x3_transform_normal(&local_default_orientation_as_matrix, &vertex->normal, &vertex->normal);
			}
		}
	}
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

	if (success)
	{
		if (forced_geometry_classification == _geometry_classification_world)
		{
			long marker_index;

			for (marker_index = 0; marker_index < markers.count; marker_index++)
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

		{
			array_template<long> inverse_map_table;
			array_template<long> forward_map_table;
			long marker_index;

			inverse_map_table.resize(regions.count);
			forward_map_table.resize(regions.count);
			regions.map_sort(compare_regions, NULL, &inverse_map_table, &forward_map_table);

			for (marker_index = 0; marker_index < markers.count; marker_index++)
			{
				connected_marker *marker = markers.get_element(marker_index);

				if (marker->region_index != NONE)
				{
					marker->region_index = forward_map_table.element(marker->region_index);
				}
			}

			for (section_index = 0; section_index < sections.count; section_index++)
			{
				connected_section *section = sections.get_element(section_index);

				if (section->region_index != NONE)
				{
					section->region_index = forward_map_table.element(section->region_index);
				}
			}
		}

		{
			array_template<long> map_table;
			array_template<long> remap_table;
			long region_index;
			long permutation_index;

			map_table.resize(sections.count);
			remap_table.resize(sections.count);
			sections.map_sort(compare_sections, NULL, &map_table, &remap_table);

			for (region_index = 0; region_index < regions.count; region_index++)
			{
				connected_region *region = regions.get_element(region_index);

				for (permutation_index = 0; permutation_index < region->permutations.count; permutation_index++)
				{
					connected_permutation *permutation = region->permutations.get_element(permutation_index);
					long new_section_count = 0;
					long permutation_section_index;

					for (permutation_section_index = 0; permutation_section_index < permutation->section_indices.count; permutation_section_index++)
					{
						long remapped_section_index = remap_table.element(permutation->section_indices.element(permutation_section_index));
						connected_section *remapped_section = sections.get_element(remapped_section_index);

						if (!remapped_section->empty)
						{
							match_assert(THIS_FILE, 483, remapped_section->region_index == region_index);
							match_assert(THIS_FILE, 484, remapped_section->permutation_index == permutation_index);

							permutation->section_indices.element(new_section_count++) = remapped_section_index;
						}
					}

					permutation->section_indices.resize(new_section_count);
				}
			}
		}

		for (section_index = 0; section_index < sections.count; section_index++)
		{
			if (sections.get_element(section_index)->empty)
			{
				if (section_index == 0)
				{
					error(_error_silent, "### ERROR you seem to have no geometry in your JMS");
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

	if (success)
	{
		if (regions.count > 0)
		{
			long region_index;
			long permutation_index;

			for (region_index = 0; region_index < regions.count; region_index++)
			{
				connected_region *region = regions.get_element(region_index);

				for (permutation_index = 0; permutation_index < region->permutations.count; permutation_index++)
				{
					connected_permutation *permutation = region->permutations.get_element(permutation_index);
					long first_section_index;
					long last_section_index;
					long permutation_section_index;
					long LOD_index;

					csmemset(permutation->LOD_section_indices, NONE, sizeof(permutation->LOD_section_indices));

					for (permutation_section_index = 0; permutation_section_index < permutation->section_indices.count; permutation_section_index++)
					{
						long section_index = permutation->section_indices.element(permutation_section_index);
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
					first_section_index = NONE;
					last_section_index = NONE;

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
						if (permutation->LOD_section_indices[LOD_index] != NONE)
						{
							break;
						}

						permutation->LOD_section_indices[LOD_index] = first_section_index;
					}

					if (first_section_index == NONE)
					{
						error(_error_silent, "### ERROR you seem to have no geometry in region '%s'", region->name);
						match_vassert(THIS_FILE, 605, first_section_index!=NONE, "you seem to have no geometry in this this region");
					}
				}
			}

			for (section_index = 0; section_index < sections.count; section_index++)
			{
				connected_section *section = sections.get_element(section_index);

				section->valid_LOD_flags = 0;

				if (!TEST_FLAG(parameter_flags, _connected_geometry_parameter_ignore_LODs_bit))
				{
					connected_region *region = regions.get_element(section->region_index);
					connected_permutation *permutation = region->permutations.get_element(section->permutation_index);
					long LOD_index;

					for (LOD_index = 0; LOD_index < NUMBER_OF_GEOMETRY_DETAIL_LEVELS; LOD_index++)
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

		SET_FLAG(status_flags, _connected_geometry_status_built_geometry_bit, true);

		assert_meta_info_is_valid();
		assert_geometry_is_valid();

		if (TEST_FLAG(parameter_flags, _connected_geometry_parameter_verbose_bit))
		{
			printf("=== built connected geometry '%s':\n", name);
			printf("    %d materials, %d nodes and %d markers,\n", materials.count, nodes.count, markers.count);
			printf("    %d triangles and %d vertices in %d sections\n\n", triangles.count, vertices.count, sections.count);
		}
	}

	return success;
}

/* ---------- private code */

bool connected_geometry::parse_intermediate_material_name(char const *material_name, char const *shader_name, bool parse_region_and_permutation, bool use_default_region_and_permutation, parsed_intermediate_material *out_material) const
{
	char name_buffer[256];
	char shader_name_buffer[256];
	char *ptr;

	match_assert(THIS_FILE, 698, material_name);

	csstrnzcpy(name_buffer, material_name, sizeof(name_buffer));
	csstrnzcpy(shader_name_buffer, shader_name ? shader_name : "", sizeof(shader_name_buffer));

	if (TEST_FLAG(load_parameter_flags, _connected_geometry_load_legacy_shader_names_bit))
	{
		munge_legacy_shader_name(name_buffer, shader_name_buffer);
	}

	match_assert(THIS_FILE, 709, out_material);

	out_material->parse_success = true;
	csstrnzcpy(out_material->original_material_name, name_buffer, sizeof(out_material->original_material_name));
	csstrnzcpy(out_material->original_shader_name, shader_name_buffer, sizeof(out_material->original_shader_name));

	/* 3dsmax gives a material without a name the one of its shader */
	if (strcmp(name_buffer, shader_name_buffer) == 0)
	{
		csstrnzcpy(name_buffer, "", sizeof(name_buffer));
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

	ptr = strchr(name_buffer, '>');

	if (ptr)
	{
		long geometry_classification;

		for (geometry_classification = 0; geometry_classification < NUMBER_OF_PARSED_GEOMETRY_CLASSIFICATIONS; geometry_classification++)
		{
			if (ptr[1] == geometry_classification_characters[geometry_classification])
			{
				out_material->desired_geometry_classification = geometry_classification;
				ptr[0] = ' ';
				ptr[1] = ' ';
				break;
			}
		}

		if (out_material->desired_geometry_classification == NONE)
		{
			match_report_warning(THIS_FILE, 788)(error_state, "*material has unknown geometry classification",
				"material '%s' has unknown geometry classification type '%c'",
				material_name, ptr[1]);
		}
	}

	ptr = strchr(name_buffer, '/');

	if (ptr)
	{
		long texcoord_usage;

		for (texcoord_usage = 0; texcoord_usage < NUMBER_OF_CONNECTED_MATERIAL_TEXCOORD_USAGES; texcoord_usage++)
		{
			if (ptr[1] == texcoord_usage_characters[texcoord_usage])
			{
				out_material->texcoord_usage = texcoord_usage;
				ptr[0] = ' ';
				ptr[1] = ' ';
				break;
			}
		}

		if (out_material->texcoord_usage == NONE)
		{
			match_report_warning(THIS_FILE, 819)(error_state, "*material has unknown texcoord usage",
				"material '%s' has unknown texcoord usage type '%c'",
				material_name, ptr[1]);
		}
	}

	if (shader_name &&
		(out_material->type == _connected_material_type_sky ||
		out_material->type == _connected_material_type_media ||
		out_material->type == _connected_material_type_portal ||
		(out_material->type == _connected_material_type_normal && TEST_FLAG(out_material->flags, _parsed_material_breakable_bit))))
	{
		char *digit_ptr;

		ptr = shader_name_buffer + strlen(shader_name_buffer) - 1;
		digit_ptr = NULL;

		while (ptr >= shader_name_buffer && isspace(*ptr))
		{
			ptr--;
		}

		while (ptr >= shader_name_buffer && isdigit(*ptr))
		{
			digit_ptr = ptr;
			ptr--;
		}

		if (digit_ptr)
		{
			out_material->material_permutation_index = atoi(digit_ptr);

			while (isdigit(*digit_ptr))
			{
				match_assert(THIS_FILE, 860, digit_ptr < shader_name_buffer + sizeof(shader_name_buffer) - 1);
				*digit_ptr = ' ';
				digit_ptr++;
			}
		}
	}

	copy_parsed_name(name_buffer, out_material->parsed_material_name, sizeof(out_material->parsed_material_name));
	copy_parsed_name(shader_name_buffer, out_material->parsed_shader_name, sizeof(out_material->parsed_shader_name));

	if (parse_region_and_permutation)
	{
		bool found_region_name = false;
		bool found_permutation_name = false;
		char *token;

		for (token = strtok_debug(name_buffer, "\t "); token; token = strtok_debug(NULL, "\t "))
		{
			if (!found_region_name && !found_permutation_name && token[0] == 'l' && isdigit(token[1]))
			{
				long LOD_index = atoi(token + 1) - 1;

				if (LOD_index >= 0 && LOD_index < NUMBER_OF_GEOMETRY_DETAIL_LEVELS)
				{
					out_material->highest_LOD_index = LOD_index;
				}
				else
				{
					match_report_warning(THIS_FILE, 894)(error_state, "*material has unknown LOD index",
						"material '%s' has unknown LOD index '%s'",
						material_name, token);
				}
			}
			else if (!found_permutation_name)
			{
				csstrnzcpy(out_material->permutation_name, token, sizeof(out_material->permutation_name));
				found_permutation_name = true;
			}
			else if (!found_region_name)
			{
				csstrnzcpy(out_material->region_name, token, sizeof(out_material->region_name));
				found_region_name = true;
			}
		}

		if (found_region_name && found_permutation_name)
		{
			match_assert(THIS_FILE, 920, strcmp(out_material->region_name, "") != 0);
			match_assert(THIS_FILE, 921, strcmp(out_material->permutation_name, "") != 0);
		}
		else if (use_default_region_and_permutation)
		{
			csstrnzcpy(out_material->region_name, "default", sizeof(out_material->region_name));
			csstrnzcpy(out_material->permutation_name, "default", sizeof(out_material->permutation_name));
		}
		else
		{
			out_material->parse_success = false;
		}
	}

	return out_material->parse_success;
}

void connected_geometry::munge_legacy_shader_name(char *material_name, char *shader_name) const
{
	char *ladder;

	if (strcmp(shader_name, "+exactportal") == 0)
	{
		csstrnzcpy(shader_name, "+portal.", 256);
	}

	if (strchr(shader_name, '$'))
	{
		csstrnzcpy(shader_name, "+media", 256);
	}

	ladder = strstr(shader_name, "+ladder");

	if (ladder)
	{
		csmemmove(ladder, ladder + 1, strlen(ladder));
	}
}

long connected_geometry::parse_intermediate_material_type(char const *original_name, char *name, bool name_is_material) const
{
	long material_type = _connected_material_type_normal;
	char *type_name = strchr(name, '+');

	if (type_name)
	{
		bool found_type = false;
		char *ptr;

		for (material_type = 0; material_type < NUMBER_OF_CONNECTED_MATERIAL_TYPES; material_type++)
		{
			long length = strlen(connected_material_type_names[material_type]);

			if (strncmp(type_name + 1, connected_material_type_names[material_type], length) == 0 && !isalpha(type_name[length + 1]))
			{
				for (ptr = type_name; ptr <= type_name + length; ptr++)
				{
					*ptr = ' ';
				}

				found_type = true;
				break;
			}
		}

		if (!found_type)
		{
			char unknown_name[256];
			char *end;

			for (end = type_name + 1; isalpha(*end); end++)
			{
			}

			strncpy(unknown_name, type_name, end - type_name);
			unknown_name[end - type_name] = '\0';

			match_report_warning(THIS_FILE, 1015)(error_state, "*unknown material type",
				"didn't understand material type '%s' parsing %s name '%s'",
				unknown_name, name_is_material ? "material" : "shader", original_name);

			for (ptr = type_name; ptr < end; ptr++)
			{
				*ptr = ' ';
			}

			material_type = _connected_material_type_normal;
		}
	}

	return material_type;
}

unsigned long connected_geometry::parse_intermediate_material_flags(char *name) const
{
	unsigned long flags = 0;
	char *ptr;
	long flag_index;

	/* the flags are at the start or at the end of the name */
	for (ptr = name; *ptr; ptr++)
	{
		if (!isspace(*ptr))
		{
			bool found_flag = false;

			for (flag_index = 0; flag_index < NUMBER_OF_PARSED_MATERIAL_FLAGS; flag_index++)
			{
				if (*ptr == parsed_material_flag_characters[flag_index])
				{
					SET_FLAG(flags, flag_index, true);
					*ptr = ' ';
					found_flag = true;
					break;
				}
			}

			if (!found_flag)
			{
				break;
			}
		}
	}

	for (ptr = name + strlen(name) - 1; ptr >= name; ptr--)
	{
		if (!isspace(*ptr))
		{
			bool found_flag = false;

			for (flag_index = 0; flag_index < NUMBER_OF_PARSED_MATERIAL_FLAGS; flag_index++)
			{
				if (*ptr == parsed_material_flag_characters[flag_index])
				{
					SET_FLAG(flags, flag_index, true);
					*ptr = ' ';
					found_flag = true;
					break;
				}
			}

			if (!found_flag)
			{
				break;
			}
		}
	}

	return flags;
}

void connected_geometry::parse_intermediate_material_properties(char const *original_name, char *name, bool name_is_material, array_template<connected_material_property> *properties) const
{
	char *separator;

	do
	{
		separator = strchr(name, ':');

		if (separator)
		{
			char property_name[256];
			char property_value[256];
			char *start;
			char *end;
			char *ptr;
			unsigned long length;
			long property_type;
			long property_index;

			start = separator;

			while (start > name && !isspace(start[-1]))
			{
				start--;
			}

			csstrnzcpy(property_name, start, sizeof(property_name));

			length = separator - start;

			if (length < sizeof(property_name))
			{
				property_name[length] = '\0';
			}

			end = separator;

			while (*end && !isspace(*end))
			{
				end++;
			}

			csstrnzcpy(property_value, separator + 1, sizeof(property_value));

			length = end - (separator + 1);

			if (length < sizeof(property_value))
			{
				property_value[length] = '\0';
			}

			property_type = NONE;

			for (property_index = 0; property_index < NUMBER_OF_CONNECTED_MATERIAL_PROPERTIES; property_index++)
			{
				if (strcmp(property_name, connected_material_property_names[property_index]) == 0)
				{
					property_type = property_index;
					break;
				}
			}

			if (property_type == NONE)
			{
				match_report_warning(THIS_FILE, 1163)(error_state, "*unknown material property",
					"unknown material property name '%s' parsing %s name '%s'",
					property_name, name_is_material ? "material" : "shader", original_name);
			}
			else if (!isdigit(property_value[0]))
			{
				match_report_warning(THIS_FILE, 1173)(error_state, "*invalid material property",
					"couldn't find numeric property value in '%s'/'%s' parsing %s name '%s'",
					property_name, property_value, name_is_material ? "material" : "shader", original_name);
			}
			else
			{
				connected_material_property *property = properties->get_new_element();

				property->property_type = (short)property_type;
				property->property_integer_value = (short)atoi(property_value);
				property->property_real_value = (real)atof(property_value);
			}

			for (ptr = start; ptr < end; ptr++)
			{
				match_assert(THIS_FILE, 1199, *ptr!='\0');
				*ptr = ' ';
			}
		}
	} while (separator);
}

void connected_geometry::copy_parsed_name(char *parsed_name, char *out_name, long out_name_size) const
{
	char *start_ptr = parsed_name;
	char *end_ptr = parsed_name + strlen(parsed_name) - 1;

	while (*start_ptr && isspace(*start_ptr))
	{
		start_ptr++;
	}

	while (end_ptr >= start_ptr && isspace(*end_ptr))
	{
		end_ptr--;
	}

	end_ptr[1] = '\0';
	csstrnzcpy(out_name, start_ptr, out_name_size);
}

unsigned long connected_geometry::compute_material_flags(long material_type, long parsed_flags, char const *material_name, char const *shader_name, bool silent, bool has_shader, bool shader_is_transparent) const
{
	unsigned long material_flags = 0;

	match_assert(THIS_FILE, 1245, has_shader || !shader_is_transparent);

	if (material_type == _connected_material_type_normal || (material_type == _connected_material_type_media && has_shader))
	{
		SET_FLAG(material_flags, _connected_material_render_bit, true);
		SET_FLAG(material_flags, _connected_material_has_shader_bit, has_shader);

		if (material_type == _connected_material_type_normal && (TEST_FLAG(parsed_flags, _parsed_material_collision_only_bit) || TEST_FLAG(parsed_flags, _parsed_material_large_collideable_bit)))
		{
			if (TEST_FLAG(load_parameter_flags, _connected_geometry_load_collision_bit))
			{
				SET_FLAG(material_flags, _connected_material_render_bit, false);
			}
			else if (!silent)
			{
				match_report_warning(THIS_FILE, 1273)(error_state, "*unexpected material flags",
					"material '%s' has collision flags which are not valid with this kind of model", material_name);
			}
		}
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
			if (!TEST_FLAG(parsed_flags, _parsed_material_two_sided_bit) &&
				!TEST_FLAG(parsed_flags, _parsed_material_transparent_one_sided_bit) &&
				!TEST_FLAG(parsed_flags, _parsed_material_transparent_two_sided_bit) &&
				!TEST_FLAG(parsed_flags, _parsed_material_render_only_bit) &&
				!TEST_FLAG(parsed_flags, _parsed_material_large_collideable_bit) &&
				!TEST_FLAG(parsed_flags, _parsed_material_breakable_bit) &&
				!TEST_FLAG(parsed_flags, _parsed_material_shadow_only_bit) &&
				!TEST_FLAG(parsed_flags, _parsed_material_lightmap_only_bit))
			{
				SET_FLAG(material_flags, _connected_material_structure_bit, true);
			}
			break;
		}
	}

	if (material_type == _connected_material_type_normal &&
		!TEST_FLAG(parsed_flags, _parsed_material_render_only_bit) &&
		!TEST_FLAG(parsed_flags, _parsed_material_large_collideable_bit) &&
		!TEST_FLAG(parsed_flags, _parsed_material_shadow_only_bit) &&
		!TEST_FLAG(parsed_flags, _parsed_material_lightmap_only_bit))
	{
		SET_FLAG(material_flags, _connected_material_render_decalable_bit, true);
	}

	if (TEST_FLAG(load_parameter_flags, _connected_geometry_load_collision_bit))
	{
		switch (material_type)
		{
		case _connected_material_type_media:
			SET_FLAG(material_flags, _connected_material_collision_bit, TEST_FLAG(material_flags, _connected_material_render_bit));
			break;

		case _connected_material_type_normal:
			if (!TEST_FLAG(parsed_flags, _parsed_material_render_only_bit) && !TEST_FLAG(parsed_flags, _parsed_material_lightmap_only_bit))
			{
				SET_FLAG(material_flags, _connected_material_collision_bit, true);
			}
			break;

		case _connected_material_type_sky:
		case _connected_material_type_seamsealer:
			SET_FLAG(material_flags, _connected_material_collision_bit, true);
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
				match_report_warning(THIS_FILE, 1391)(error_state, "*unexpected material flags",
					"material '%s' is marked as shadow-only, which is not valid for structures", material_name);
			}
		}

		if (TEST_FLAG(material_flags, _connected_material_structure_bit))
		{
			SET_FLAG(material_flags, _connected_material_render_visible_bit, true);

			if (!silent && shader_is_transparent)
			{
				match_report_warning(THIS_FILE, 1410)(error_state, "*unexpected material flags",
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

			if (!TEST_FLAG(parsed_flags, _parsed_material_transparent_one_sided_bit) && !TEST_FLAG(parsed_flags, _parsed_material_shadow_only_bit))
			{
				if (TEST_FLAG(load_parameter_flags, _connected_geometry_load_collision_bit) &&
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
			else if ((TEST_FLAG(parsed_flags, _parsed_material_two_sided_bit) || TEST_FLAG(parsed_flags, _parsed_material_transparent_two_sided_bit)) && !silent)
			{
				match_report_warning(THIS_FILE, 1443)(error_state, "*unexpected material flags",
					"material '%s' is marked as two-sided, but it can't be", material_name);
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
				match_report_warning(THIS_FILE, 1484)(error_state, "*unexpected material flags",
					"material '%s' is marked as shadow-only, but it cannot cast shadows so it will never be rendered", material_name);
			}
		}

		if (TEST_FLAG(parsed_flags, _parsed_material_offset_bit))
		{
			SET_FLAG(material_flags, _connected_material_render_offset_bit, true);
		}
	}
	else if ((TEST_FLAG(parsed_flags, _parsed_material_transparent_one_sided_bit) ||
		TEST_FLAG(parsed_flags, _parsed_material_transparent_two_sided_bit) ||
		TEST_FLAG(parsed_flags, _parsed_material_render_only_bit) ||
		TEST_FLAG(parsed_flags, _parsed_material_breakable_bit) ||
		TEST_FLAG(parsed_flags, _parsed_material_shadow_only_bit)) && !silent)
	{
		match_report_warning(THIS_FILE, 1508)(error_state, "*unexpected material flags",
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
					match_report_warning(THIS_FILE, 1540)(error_state, "*unexpected material flags",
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
	else if ((TEST_FLAG(parsed_flags, _parsed_material_collision_only_bit) ||
		TEST_FLAG(parsed_flags, _parsed_material_large_collideable_bit) ||
		TEST_FLAG(parsed_flags, _parsed_material_ladder_bit) ||
		TEST_FLAG(parsed_flags, _parsed_material_breakable_bit) ||
		TEST_FLAG(parsed_flags, _parsed_material_conveyor_bit)) && !silent)
	{
		match_report_warning(THIS_FILE, 1574)(error_state, "*unexpected material flags",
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
		match_report_warning(THIS_FILE, 1622)(error_state, "*unexpected material flags",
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
	bool success = true;
	connected_section *section = sections.get_element(section_index);
	real maximum_second_weight = 0.0f;
	real maximum_third_weight = 0.0f;
	bool found_skinned_triangle = false;
	long point_index;
	long triangle_vertex_index;

	match_assert(THIS_FILE, 1670, !TEST_BIT(status_flags, _connected_geometry_status_built_geometry_bit));

	if (forced_geometry_classification != NONE)
	{
		section->desired_geometry_classification = forced_geometry_classification;
	}

	match_assert(THIS_FILE, 1683, section->most_influential_node_index==NONE);

	for (point_index = 0; point_index < section->temp_points.count; point_index++)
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

		match_assert(THIS_FILE, 1712, triangle->most_influential_node_index==NONE);

		for (triangle_vertex_index = 0; triangle_vertex_index < k_vertices_per_triangle_count; triangle_vertex_index++)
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
			match_assert(THIS_FILE, 1737, triangle->most_influential_node_index==section->most_influential_node_index);
		}
	}

	if (section->desired_geometry_classification == _geometry_classification_rigid)
	{
		if (section->most_influential_node_index == NONE)
		{
			if (forced_geometry_classification == NONE)
			{
				match_report_warning(THIS_FILE, 1749)(error_state, "*couldn't apply desired geometry classification",
					"couldn't apply rigid geometry classification to section '%s'", section->name);
				section->desired_geometry_classification = NONE;
			}
			else
			{
				error(_error_silent, "### FATAL ERROR could not force section '%s' to be rigid; it appears to be skinned", section->name);
				success = false;
			}
		}
	}
	else if (section->desired_geometry_classification == _geometry_classification_rigid_boned)
	{
		if (found_skinned_triangle)
		{
			match_report_warning(THIS_FILE, 1771)(error_state, "*couldn't apply desired geometry classification",
				"couldn't apply rigid-boned geometry classification to section '%s'", section->name);
			match_assert(THIS_FILE, 1777, forced_geometry_classification==NONE);
			section->desired_geometry_classification = NONE;
		}
	}

	if (section->desired_geometry_classification == NONE)
	{
		if (maximum_second_weight <= 1.0f / 128.0f)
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
		else if (maximum_third_weight <= 1.0f / 128.0f)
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
		long triangle_index;

		for (triangle_index = 0; triangle_index < section->temp_triangles.count; triangle_index++)
		{
			connected_triangle *triangle = section->temp_triangles.get_element(triangle_index);

			match_assert(THIS_FILE, 1834, triangle->most_influential_node_index!=NONE);

			for (triangle_vertex_index = 0; triangle_vertex_index < k_vertices_per_triangle_count; triangle_vertex_index++)
			{
				connected_vertex *vertex = section->temp_vertices.get_element(triangle->vertex_indices[triangle_vertex_index]);
				connected_point *point = section->temp_points.get_element(vertex->point_index);

				point_mash_node_weighting(point, triangle->most_influential_node_index, 1);
			}
		}
	}
	else
	{
		for (point_index = 0; point_index < section->temp_points.count; point_index++)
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
				match_unreachable(THIS_FILE, 1869);
				break;
			}
		}
	}

	return success;
}

bool connected_geometry::add_intermediate_materials(intermediate_geometry const *intermediate_geometry)
{
	bool success;

	match_assert(THIS_FILE, 1888, intermediate_geometry);

	if (create_materials(intermediate_geometry) && create_sections(intermediate_geometry))
	{
		success = true;
		SET_FLAG(status_flags, _connected_geometry_status_adding_materials_bit, false);
		assert_meta_info_is_valid();
	}
	else
	{
		success = false;
	}

	return success;
}

bool connected_geometry::create_materials(intermediate_geometry const *intermediate_geometry)
{
	bool success = false;
	bool legacy_parsing = false;
	long material_index;

	match_assert(THIS_FILE, 1909, intermediate_geometry);

	if (!TEST_FLAG(parameter_flags, _connected_geometry_parameter_ignore_regions_bit))
	{
		bool found_identical_name = false;
		bool found_multipart_name = false;

		for (material_index = 0; material_index < intermediate_geometry->materials.count; material_index++)
		{
			intermediate_material const *material = intermediate_geometry->materials.get_element(material_index);

			if (strcmp(material->name, material->shader_name) == 0)
			{
				found_identical_name = true;
			}
			else if (strchr(material->name, ' '))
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
				match_report_comment(THIS_FILE, 1941)(error_state,
					"found a material name exactly the same as its shader name, this is an old JMS file (model will be a single region)",
					"'%s': identical material/shader names found - assuming legacy parsing mode (single default region/permutation)",
					intermediate_geometry->name);
			}
			else
			{
				match_assert(THIS_FILE, 1948, !found_multipart_name);
				match_report_comment(THIS_FILE, 1949)(error_state,
					"no region/permutation found in material names, model will be a single region",
					"'%s': no multi-part materials found - assuming legacy parsing mode (single default region/permutation)",
					intermediate_geometry->name);
			}
		}
	}

	while (true)
	{
		for (material_index = 0; material_index < intermediate_geometry->materials.count; material_index++)
		{
			intermediate_material const *material = intermediate_geometry->materials.get_element(material_index);
			parsed_intermediate_material *parsed_intermediate_material = parsed_intermediate_materials.get_element(material_index);

			if (strcmp(material->name, "none") == 0 ||
				(!legacy_parsing && !TEST_FLAG(parameter_flags, _connected_geometry_parameter_ignore_regions_bit) && strcmp(material->name, "") == 0))
			{
				parsed_intermediate_material->parse_success = false;
				csstrnzcpy(parsed_intermediate_material->parsed_material_name, material->name, sizeof(parsed_intermediate_material->parsed_material_name));
				csstrnzcpy(parsed_intermediate_material->parsed_shader_name, material->shader_name, sizeof(parsed_intermediate_material->parsed_shader_name));
			}
			else if (parse_intermediate_material_name(material->name, material->shader_name,
				!TEST_FLAG(parameter_flags, _connected_geometry_parameter_ignore_regions_bit),
				legacy_parsing, parsed_intermediate_material))
			{
				char shader_tag_path[256];
				long shader_group_tag;
				unsigned long material_flags;
				long texcoord_usage;
				long material_permutation_index;
				bool has_shader = false;
				bool shader_is_transparent = false;
				bool newly_created;
				bool uses_material_permutation;

				if (TEST_FLAG(load_parameter_flags, _connected_geometry_load_shaders_bit))
				{
					has_shader = locate_shader(parsed_intermediate_material->parsed_shader_name, &intermediate_geometry->file, &shader_group_tag, shader_tag_path);

					shader_is_transparent = shader_transparency_from_path(shader_tag_path);
				}

				if (TEST_FLAG(parameter_flags, _connected_geometry_parameter_ignore_LODs_bit))
				{
					parsed_intermediate_material->highest_LOD_index = NONE;
				}

				material_flags = compute_material_flags(parsed_intermediate_material->type, parsed_intermediate_material->flags,
					parsed_intermediate_material->parsed_material_name, parsed_intermediate_material->parsed_shader_name, false, has_shader, shader_is_transparent);

				texcoord_usage = TEST_FLAG(material_flags, _connected_material_render_bit) ? parsed_intermediate_material->texcoord_usage : 1;

				if (!TEST_FLAG(material_flags, _connected_material_has_shader_bit))
				{
					has_shader = false;
				}

				uses_material_permutation = has_shader ||
					parsed_intermediate_material->type == _connected_material_type_portal ||
					parsed_intermediate_material->type == _connected_material_type_sky ||
					parsed_intermediate_material->type == _connected_material_type_media;

				if (!uses_material_permutation && parsed_intermediate_material->material_permutation_index != 0)
				{
					match_assert(THIS_FILE, 2044, parsed_intermediate_material->type>=0 && parsed_intermediate_material->type<NUMBER_OF_CONNECTED_MATERIAL_TYPES);
					match_report_warning(THIS_FILE, 2047)(error_state, "material permutation discarded",
						"'%s': material '%s' type '%s' doesn't know how to use material permutation indices",
						intermediate_geometry->name, material->name, connected_material_type_names[parsed_intermediate_material->type]);
				}

				material_permutation_index = uses_material_permutation ? parsed_intermediate_material->material_permutation_index : 0;

				parsed_intermediate_material->connected_material_index = get_material(
					parsed_intermediate_material->type,
					material_flags,
					texcoord_usage,
					parsed_intermediate_material->parsed_shader_name,
					has_shader ? shader_group_tag : NONE,
					has_shader ? shader_tag_path : NULL,
					material_permutation_index,
					&parsed_intermediate_material->properties,
					true,
					&newly_created);
				match_assert(THIS_FILE, 2067, materials.is_valid_index(parsed_intermediate_material->connected_material_index));

				if (newly_created)
				{
					connected_material *connected_material = materials.get_element(parsed_intermediate_material->connected_material_index);

					connected_material->original_parsed_intermediate_material_index = material_index;
					csstrnzcpy(connected_material->original_material_name, parsed_intermediate_material->original_material_name, sizeof(connected_material->original_material_name));
					csstrnzcpy(connected_material->original_shader_name, parsed_intermediate_material->original_shader_name, sizeof(connected_material->original_shader_name));
				}

				success = true;
			}
			else
			{
				match_report_error(THIS_FILE, 2084)(error_state, "failed to parse MAX material name",
					"'%s': failed to parse MAX material name '%s'",
					intermediate_geometry->name, material->name);
			}
		}

		if (success)
		{
			break;
		}

		if (!legacy_parsing && intermediate_geometry->materials.count > 0)
		{
			legacy_parsing = true;
			match_report_warning(THIS_FILE, 2099)(error_state, "couldn't parse any MAX materials - trying to parse material names as legacy",
				"'%s': couldn't parse any of the %d MAX materials - ignoring region/permutation names and trying again",
				intermediate_geometry->name, intermediate_geometry->materials.count);
		}
		else
		{
			match_report_error(THIS_FILE, 2110)(error_state, "unable to parse any materials",
				"'%s': failed to successfully parse any of the %d MAX materials",
				intermediate_geometry->name, intermediate_geometry->materials.count);
			break;
		}
	}

	return success;
}

long connected_geometry::create_section(intermediate_geometry const *intermediate_geometry, long material_index, long region_index, long permutation_index, long node_index)
{
	parsed_intermediate_material *material = parsed_intermediate_materials.get_element(material_index);
	long LOD_index = material->highest_LOD_index;
	connected_section *section;
	long section_index;
	bool created_section;

	if (!TEST_FLAG(parameter_flags, _connected_geometry_parameter_ignore_LODs_bit) && LOD_index == NONE)
	{
		if (TEST_FLAG(parameter_flags, _connected_geometry_parameter_verbose_bit) && !TEST_FLAG(status_flags, _connected_geometry_status_legacy_material_names_bit))
		{
			match_report_comment(THIS_FILE, 2144)(error_state, "material didn't specify an LOD index",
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
		intermediate_material const *intermediate_material;
		connected_region *region;
		connected_permutation *permutation;
		char lod_name[256];
		char node_name[256];

		section->desired_geometry_classification = material->desired_geometry_classification;
		section->geometry_classification = NONE;
		section->most_influential_node_index = NONE;
		intermediate_material = intermediate_geometry->materials.get_element(material_index);
		csstrnzcpy(section->intermediate_material_name, intermediate_material->name, sizeof(section->intermediate_material_name));

		region = regions.get_element(region_index);
		permutation = region->permutations.get_element(permutation_index);

		csstrnzcpy(lod_name, "", sizeof(lod_name));
		csstrnzcpy(node_name, "", sizeof(node_name));

		if (material->highest_LOD_index != NONE)
		{
			csnzprintf(lod_name, sizeof(lod_name), "L%d ", material->highest_LOD_index + 1);
		}

		if (node_index != NONE)
		{
			intermediate_node const *intermediate_node = intermediate_geometry->nodes.get_element(node_index);

			csnzprintf(node_name, sizeof(node_name), " %s", intermediate_node->name);
		}

		csnzprintf(section->name, sizeof(section->name), "%s%s %s%s", lod_name, permutation->name, region->name, node_name);
	}
	else
	{
		if (section->desired_geometry_classification != NONE && section->desired_geometry_classification != material->desired_geometry_classification)
		{
			match_report_error(THIS_FILE, 2212)(error_state, "different geometry classifications specified for section",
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
	long material_index;

	match_assert(THIS_FILE, 2231, intermediate_geometry);

	if (TEST_FLAG(load_parameter_flags, _connected_geometry_load_sections_bit))
	{
		for (material_index = 0; material_index < intermediate_geometry->materials.count; material_index++)
		{
			parsed_intermediate_material *material = parsed_intermediate_materials.get_element(material_index);

			if (material->parse_success)
			{
				long region_index;
				long permutation_index;

				region_index = get_region(material->region_name, true, NULL);
				match_assert(THIS_FILE, 2248, regions.is_valid_index(region_index));

				permutation_index = region_get_permutation(region_index, material->permutation_name, true, NULL);
				match_assert(THIS_FILE, 2252, (regions.get_element(region_index))->permutations.is_valid_index(permutation_index));

				if (TEST_FLAG(load_parameter_flags, _connected_geometry_load_sections_by_node_bit))
				{
					long node_index;

					for (node_index = 0; node_index < intermediate_geometry->nodes.count; node_index++)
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
		if (sections.count == 0)
		{
			long section_index = add_section(NONE, NONE, NONE, NONE);
			connected_section *section = sections.get_element(section_index);

			csstrnzcpy(section->intermediate_material_name, "none", sizeof(section->intermediate_material_name));
			csstrnzcpy(section->name, "global", sizeof(section->name));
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
		match_report_error(THIS_FILE, 2306)(error_state, "failed to parse all material names",
			"'%s'", intermediate_geometry->name);
		success = false;
	}

	return success;
}

bool connected_geometry::add_intermediate_nodes(intermediate_geometry const *intermediate_geometry)
{
	bool success = true;

	match_assert(THIS_FILE, 2322, intermediate_geometry);

	if (intermediate_geometry_count == 0)
	{
		match_assert(THIS_FILE, 2329, nodes.count == 0);

		nodes.resize(intermediate_geometry->nodes.count);

		for (long node_index = 0; node_index < intermediate_geometry->nodes.count; node_index++)
		{
			intermediate_node const *intermediate_node = intermediate_geometry->nodes.get_element(node_index);
			connected_node *node = nodes.get_element(node_index);

			csstrnzcpy(node->name, intermediate_node->name, sizeof(node->name));
			node->parent_node_index = intermediate_node->parent_node_index;
			node->first_child_node_index = intermediate_node->first_child_node_index;
			node->next_sibling_node_index = intermediate_node->next_sibling_node_index;
			node->import_node_index = intermediate_node->original_node_index;
			node->default_orientation = intermediate_node->orientation;

			if (node_index == 0)
			{
				match_assert(THIS_FILE, 2348, node->parent_node_index==NONE);
				matrix4x3_from_orientation(&node->default_transformation_from_root, &node->default_orientation);
			}
			else
			{
				connected_node *parent_node = nodes.get_element(node->parent_node_index);
				real_matrix4x3 child_transformation;

				match_assert(THIS_FILE, 2357, node->parent_node_index<node_index);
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

			if (strncmp(intermediate_node->name, node->name, sizeof(node->name)) == 0)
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
								match_report_error(THIS_FILE, 2393)(error_state, "node graph doesn't match previous files",
									"'%s': node '%s' orientation does not match", intermediate_geometry->name, intermediate_node->name);
								break;
							}
						}
						else
						{
							match_report_error(THIS_FILE, 2402)(error_state, "node graph doesn't match previous files",
								"'%s': node '%s' sibling does not match", intermediate_geometry->name, intermediate_node->name);
							break;
						}
					}
					else
					{
						match_report_error(THIS_FILE, 2411)(error_state, "node graph doesn't match previous files",
							"'%s': node '%s' child does not match", intermediate_geometry->name, intermediate_node->name);
						break;
					}
				}
				else
				{
					match_report_error(THIS_FILE, 2420)(error_state, "node graph doesn't match previous files",
						"'%s': node '%s' parent does not match", intermediate_geometry->name, intermediate_node->name);
					break;
				}
			}
			else
			{
				match_report_error(THIS_FILE, 2429)(error_state, "node graph doesn't match previous files",
					"'%s': node '%s' name does not match (was '%s')", intermediate_geometry->name, intermediate_node->name, node->name);
				break;
			}
		}
	}
	else
	{
		match_report_error(THIS_FILE, 2445)(error_state, "node graph doesn't match previous files",
			"'%s': node count %d does not match (was %d)", intermediate_geometry->name, intermediate_geometry->nodes.count, nodes.count);
		success = false;
	}

	SET_FLAG(status_flags, _connected_geometry_status_adding_nodes_bit, false);
	assert_meta_info_is_valid();

	return success;
}

bool connected_geometry::add_intermediate_markers(intermediate_geometry const *intermediate_geometry)
{
	long first_marker_index = markers.count;
	long marker_index;

	match_assert(THIS_FILE, 2468, intermediate_geometry);

	markers.resize(first_marker_index + intermediate_geometry->markers.count);

	for (marker_index = 0; marker_index < intermediate_geometry->markers.count; marker_index++)
	{
		intermediate_marker const *intermediate_marker = intermediate_geometry->markers.get_element(marker_index);
		connected_marker *marker = markers.get_element(first_marker_index + marker_index);

		marker->region_index = NONE;
		marker->permutation_index = NONE;
		marker->node_index = intermediate_marker->node_index;
		marker->orientation = intermediate_marker->orientation;
		csstrnzcpy(marker->jms_filename, intermediate_marker->jms_name, sizeof(marker->jms_filename));

		if (strcmp(intermediate_marker->name, "") == 0)
		{
			csstrnzcpy(marker->name, "unnamed", sizeof(marker->name));
		}
		else
		{
			char name_buffer[256];
			char *open_parenthesis;
			char *close_parenthesis;
			char *ptr;

			csstrnzcpy(name_buffer, intermediate_marker->name, sizeof(name_buffer));
			open_parenthesis = strchr(name_buffer, '(');
			close_parenthesis = strchr(name_buffer, ')');

			if (open_parenthesis || close_parenthesis)
			{
				if (open_parenthesis && close_parenthesis && close_parenthesis > open_parenthesis)
				{
					char permutation_name[k_tag_string_length];
					char region_name[k_tag_string_length];
					char *perm_ptr;
					char *region_ptr;
					bool found_region = false;
					long region_index;

					ptr = open_parenthesis + 1;

					for (perm_ptr = permutation_name; ptr < close_parenthesis && !isspace(*ptr); )
					{
						match_assert(THIS_FILE, 2522, perm_ptr - permutation_name < (k_tag_string_length-1));
						*perm_ptr = *ptr;
						ptr++;
						perm_ptr++;
					}

					*perm_ptr = '\0';

					while (ptr < close_parenthesis && isspace(*ptr))
					{
						ptr++;
					}

					for (region_ptr = region_name; ptr < close_parenthesis && !isspace(*ptr); )
					{
						match_assert(THIS_FILE, 2535, region_ptr - region_name < (k_tag_string_length-1));
						*region_ptr = *ptr;
						ptr++;
						region_ptr++;
					}

					*region_ptr = '\0';

					for (region_index = 0; region_index < regions.count; region_index++)
					{
						connected_region *region = regions.get_element(region_index);

						if (strcmp(region->name, region_name) == 0)
						{
							bool found_permutation = false;
							long permutation_index;

							for (permutation_index = 0; permutation_index < region->permutations.count; permutation_index++)
							{
								connected_permutation *permutation = region->permutations.get_element(permutation_index);

								if (strcmp(permutation->name, permutation_name) == 0)
								{
									marker->region_index = region_index;
									marker->permutation_index = permutation_index;
									found_permutation = true;
									break;
								}
							}

							if (!found_permutation)
							{
								error(_error_silent, "### ERROR marker '%s' - could not find permutation '%s' in region '%s'", name_buffer, permutation_name, region->name);
							}

							found_region = true;
							break;
						}
					}

					if (!found_region)
					{
						error(_error_silent, "### ERROR marker '%s' - could not find region '%s'", name_buffer, region_name);
					}

					for (ptr = open_parenthesis; ptr <= close_parenthesis; ptr++)
					{
						*ptr = ' ';
					}
				}
				else
				{
					match_report_error(THIS_FILE, 2505)(error_state, "marker name has bad parentheses",
						"'%s': marker '%s' has bad parentheses - format must be '(permutation region) name'",
						intermediate_geometry->name, name_buffer);
				}
			}

			/* remove the spaces around the name */
			for (ptr = name_buffer + strlen(name_buffer) - 1; ptr >= name_buffer && isspace(*ptr); ptr--)
			{
				*ptr = '\0';
			}

			for (ptr = name_buffer; isspace(*ptr); ptr++)
			{
			}

			csstrnzcpy(marker->name, ptr, sizeof(marker->name));
		}
	}

	SET_FLAG(status_flags, _connected_geometry_status_adding_markers_bit, false);
	assert_meta_info_is_valid();

	return true;
}

bool connected_geometry::add_environment_objects(intermediate_geometry const *intermediate_geometry)
{
	bool success = true;
	long first_palette_index = environment_object_palette.count;
	long first_object_index;
	long palette_index;

	environment_object_palette.resize(first_palette_index + intermediate_geometry->instance_paths.count);

	for (palette_index = 0; palette_index < intermediate_geometry->instance_paths.count; palette_index++)
	{
		intermediate_instance_path const *instance_path = intermediate_geometry->instance_paths.get_element(palette_index);
		connected_environment_object_palette_entry *palette_entry = environment_object_palette.get_element(first_palette_index + palette_index);
		s_file_reference source_file;
		char immediate_parent_source_directory[256];
		char source_directory_path[256];
		char *relative_path;

		file_reference_create_from_path(&source_file, instance_path->path, false);
		file_reference_get_name(&source_file, FLAG(_name_parent_directory_bit), immediate_parent_source_directory);
		file_reference_get_name(&source_file, FLAG(_name_directory_bit), source_directory_path);
		relative_path = strstr(source_directory_path, "\\data\\");

		if (relative_path)
		{
			relative_path += sizeof("\\data\\") - 1;

			if (csstricmp(immediate_parent_source_directory, render_directory_name) != 0)
			{
				csstrnzcpy(palette_entry->name, relative_path, sizeof(palette_entry->name));
				csstrnzcat(palette_entry->name, "\\", sizeof(palette_entry->name));
				csstrnzcat(palette_entry->name, instance_path->name, sizeof(palette_entry->name));
				csstrnzcat(palette_entry->name, "\\", sizeof(palette_entry->name));
				csstrnzcat(palette_entry->name, instance_path->name, sizeof(palette_entry->name));
			}
			else
			{
				s_file_reference source_directory;
				char single_xref_name[256];
				char xref_root_path[256];

				/* the tag has the name of the directory that contains the render directory */
				file_reference_create_from_path(&source_directory, relative_path, true);
				file_reference_remove_directory(&source_directory);
				file_reference_get_name(&source_directory, FLAG(_name_parent_directory_bit), single_xref_name);
				file_reference_get_name(&source_directory, FLAG(_name_directory_bit), xref_root_path);
				csstrnzcpy(palette_entry->name, xref_root_path, sizeof(palette_entry->name));
				csstrnzcat(palette_entry->name, "\\", sizeof(palette_entry->name));
				csstrnzcat(palette_entry->name, single_xref_name, sizeof(palette_entry->name));
			}
		}
		else
		{
			error(_error_silent, "### ERROR cannot generate a path from xref'd filename '%s'", instance_path->path);
			success = false;
		}
	}

	{
		long environment_object_index;
		c_hash_table<long, char> structure_object_name_table;
		bool object_names_valid = structure_object_name_table.create("structure object names", 0x8000, 0x4000, string_hash_table_hash_function, string_hash_table_compare_function, THIS_FILE, 2698, g_normal_allocation);

		first_object_index = environment_objects.count;
		environment_objects.resize(first_object_index + intermediate_geometry->instance_markers.count);

		for (environment_object_index = 0; environment_object_index < intermediate_geometry->instance_markers.count; environment_object_index++)
		{
			intermediate_instance_marker const *instance_marker = intermediate_geometry->instance_markers.get_element(environment_object_index);
			connected_environment_object *object = environment_objects.get_element(first_object_index + environment_object_index);
			object->xref_path_index = first_palette_index + instance_marker->path_index;
			char const *object_name;

			object->unique_identifier = instance_marker->unique_identifier;
			object->orientation = instance_marker->orientation;
			object->object_definition_tag = NONE;
			csstrnzcpy(object->name, instance_marker->name, sizeof(object->name));
			csstrnzcpy(object->object_name, "", sizeof(object->object_name));

			/* ?type? */
			char const *type_name = strchr(instance_marker->name, '?');

			if (type_name)
			{
				char const *type_name_end;
				unsigned long type_name_length;
				long object_type;

				type_name++;
				type_name_end = strchr(type_name, '?');
				type_name_length = type_name_end ? type_name_end - type_name : strlen(type_name);

				for (object_type = 0; object_type < NUMBER_OF_OBJECT_TYPES; object_type++)
				{
					object_type_definition const *definition = object_type_definition_get((e_object_type)object_type);

					if (definition->placement_tag_block_offset != NONE &&
						definition->palette_tag_block_offset != NONE &&
						csstrnicmp(type_name, definition->name, type_name_length) == 0)
					{
						object->object_definition_tag = definition->group_tag;
						break;
					}
				}
			}

			/* "name" */
			object_name = strchr(instance_marker->name, '"');

			if (object_name)
			{
				char const *object_name_end;
				unsigned long object_name_length;

				object_name++;
				object_name_end = strchr(object_name, '"');
				object_name_length = object_name_end ? object_name_end - object_name : strlen(object_name);

				if (object_name_length < sizeof(object->object_name))
				{
					csstrnzcpy(object->object_name, object_name, object_name_length + 1);
				}
				else
				{
					error(_error_silent, "structure object name '%.*s' is too long, truncating to '%.*s'",
						object_name_length, object_name, sizeof(object->object_name) - 1, object_name);
					csstrnzcpy(object->object_name, object_name, sizeof(object->object_name));
				}

				if (object_names_valid)
				{
					long other_structure_object_index;

					if (structure_object_name_table.find(object->object_name, &other_structure_object_index))
					{
						intermediate_instance_marker const *other_instance_marker = intermediate_geometry->instance_markers.get_element(other_structure_object_index);

						error(_error_silent, "structure objects '%s' and '%s' are exporting the same object name", other_instance_marker->name, instance_marker->name);
					}
					else
					{
						structure_object_name_table.add(object->object_name, &environment_object_index);
					}
				}
			}
		}

		if (structure_object_name_table.created())
		{
			structure_object_name_table.dispose(THIS_FILE, 2811);
		}
	}

	if (!success)
	{
		error(_error_silent, "### some environment objects could not find paths correctly!");
		error(_error_silent, "### make sure all .max files reside in the data\\ directory, and inside a \\render subdirectory for each object");
		error(_error_silent, "### example: c:\\halo2\\data\\scenarios\\objects\\forerunner\\door2\\render\\door2.max");
	}

	SET_FLAG(status_flags, _connected_geometry_status_adding_environment_objects_bit, false);
	assert_meta_info_is_valid();

	return success;
}

bool connected_geometry::add_intermediate_vertices_and_triangles(intermediate_geometry const *intermediate_geometry)
{
	long failed_triangle_count = 0;
	long unattached_vertex_count = 0;

	match_assert(THIS_FILE, 2847, intermediate_geometry);

	if (intermediate_geometry->vertices.count != 0 && intermediate_geometry->triangles.count != 0)
	{
		long *section_vertex_indices = match_new_array(THIS_FILE, 2859, long, sections.count * intermediate_geometry->vertices.count);
		unsigned long *vertex_section_flags = match_new_array(THIS_FILE, 2860, unsigned long, BIT_VECTOR_SIZE_IN_LONGS(sections.count * intermediate_geometry->vertices.count));
		long *triangle_section_indices = match_new_array(THIS_FILE, 2861, long, intermediate_geometry->triangles.count);
		long *section_triangle_indices = match_new_array(THIS_FILE, 2862, long, intermediate_geometry->triangles.count);
		long *material_failed_triangle_counts = match_new_array(THIS_FILE, 2863, long, parsed_intermediate_materials.count);
		long *section_vertex_counts = match_new_array(THIS_FILE, 2864, long, sections.count);
		long *section_triangle_counts = match_new_array(THIS_FILE, 2865, long, sections.count);
		long section_index;
		long intermediate_vertex_index;
		long intermediate_triangle_index;

		csmemset(material_failed_triangle_counts, 0, parsed_intermediate_materials.count * sizeof(long));
		csmemset(section_vertex_indices, NONE, sections.count * intermediate_geometry->vertices.count * sizeof(long));
		csmemset(vertex_section_flags, 0, BIT_VECTOR_SIZE_IN_LONGS(sections.count * intermediate_geometry->vertices.count) * sizeof(unsigned long));
		csmemset(triangle_section_indices, NONE, intermediate_geometry->triangles.count * sizeof(long));
		csmemset(section_triangle_indices, NONE, intermediate_geometry->triangles.count * sizeof(long));

		for (section_index = 0; section_index < sections.count; section_index++)
		{
			connected_section *section = sections.get_element(section_index);

			section_vertex_counts[section_index] = section->temp_vertices.count;
			section_triangle_counts[section_index] = section->temp_triangles.count;
		}

		progress_new("finding triangle sections");

		for (intermediate_triangle_index = 0; intermediate_triangle_index < intermediate_geometry->triangles.count; intermediate_triangle_index++)
		{
			intermediate_triangle const *intermediate_triangle = intermediate_geometry->triangles.get_element(intermediate_triangle_index);
			parsed_intermediate_material const *material = parsed_intermediate_materials.get_element(intermediate_triangle->material_index);
			long triangle_vertex_index;
			long section_index;

			progress_update(intermediate_triangle_index, intermediate_geometry->triangles.count);

			if (material->section_indices.count == 0)
			{
				section_index = NONE;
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
					maximal_node_indices[triangle_vertex_index] = intermediate_geometry->vertices.get_element(intermediate_triangle->vertex_indices[triangle_vertex_index])->node_indices[0];
				}

				node_index = find_triangle_node_index(maximal_node_indices);
				section_index = NONE;

				if (material->section_indices.count > 0)
				{
					long material_section_index;

					for (material_section_index = 0; material_section_index < material->section_indices.count; material_section_index++)
					{
						long test_section_index = material->section_indices.element(material_section_index);

						if (sections.get_element(test_section_index)->node_index == node_index)
						{
							section_index = test_section_index;
							break;
						}
					}
				}
				else
				{
					long test_section_index;

					for (test_section_index = 0; test_section_index < sections.count; test_section_index++)
					{
						if (sections.get_element(test_section_index)->node_index == node_index)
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
				match_assert(THIS_FILE, 2965, sections.is_valid_index(section_index));

				triangle_section_indices[intermediate_triangle_index] = section_index;
				section_triangle_indices[intermediate_triangle_index] = section_triangle_counts[section_index]++;

				for (triangle_vertex_index = 0; triangle_vertex_index < k_vertices_per_triangle_count; triangle_vertex_index++)
				{
					long intermediate_vertex_index = intermediate_triangle->vertex_indices[triangle_vertex_index];
					long section_vertex_index = intermediate_vertex_index * sections.count + section_index;

					match_assert(THIS_FILE, 2975, intermediate_geometry->vertices.is_valid_index(intermediate_vertex_index));

					if (!BIT_VECTOR_TEST_FLAG(vertex_section_flags, section_vertex_index))
					{
						section_vertex_indices[section_vertex_index] = section_vertex_counts[section_index]++;
						BIT_VECTOR_SET_FLAG(vertex_section_flags, section_vertex_index, true);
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

		progress_new("copying vertices");

		for (intermediate_vertex_index = 0; intermediate_vertex_index < intermediate_geometry->vertices.count; intermediate_vertex_index++)
		{
			intermediate_vertex const *intermediate_vertex = intermediate_geometry->vertices.get_element(intermediate_vertex_index);
			bool attached = false;

			progress_update(intermediate_vertex_index, intermediate_geometry->vertices.count);

			for (section_index = 0; section_index < sections.count; section_index++)
			{
				long section_vertex_index = intermediate_vertex_index * sections.count + section_index;
				long vertex_index = section_vertex_indices[section_vertex_index];

				if (BIT_VECTOR_TEST_FLAG(vertex_section_flags, section_vertex_index))
				{
					connected_section *section = sections.get_element(section_index);
					connected_vertex *vertex;
					connected_point *point;

					match_assert(THIS_FILE, 3015, section->temp_vertices.is_valid_index(vertex_index));

					vertex = section->temp_vertices.get_element(section_vertex_indices[section_vertex_index]);
					vertex->section_index = NONE;
					vertex->material_index = NONE;
					vertex->point_index = section_vertex_indices[section_vertex_index];
					csmemcpy(vertex->texcoords, intermediate_vertex->texcoords, sizeof(vertex->texcoords));
					vertex->normal = intermediate_vertex->normal;

					point = section->temp_points.get_element(section_vertex_indices[section_vertex_index]);
					point->section_index = NONE;
					point->position = intermediate_vertex->position;
					csmemcpy(point->node_indices, intermediate_vertex->node_indices, sizeof(point->node_indices));
					csmemcpy(point->node_weights, intermediate_vertex->node_weights, sizeof(point->node_weights));

					attached = true;
				}
				else
				{
					match_assert(THIS_FILE, 3040, vertex_index == NONE);
				}
			}

			if (!attached)
			{
				unattached_vertex_count++;
			}
		}

		progress_new("copying triangles");

		for (intermediate_triangle_index = 0; intermediate_triangle_index < intermediate_geometry->triangles.count; intermediate_triangle_index++)
		{
			intermediate_triangle const *intermediate_triangle = intermediate_geometry->triangles.get_element(intermediate_triangle_index);
			long section_index;

			progress_update(intermediate_triangle_index, intermediate_geometry->triangles.count);

			section_index = triangle_section_indices[intermediate_triangle_index];

			if (section_index != NONE)
			{
				parsed_intermediate_material const *material = parsed_intermediate_materials.get_element(intermediate_triangle->material_index);
				connected_section *section = sections.get_element(section_index);
				connected_triangle *triangle = section->temp_triangles.get_element(section_triangle_indices[intermediate_triangle_index]);
				long material_index = material->connected_material_index;
				long triangle_vertex_index;

				if (material_index == NONE)
				{
					unsigned long material_flags = 0;

					if (TEST_FLAG(load_parameter_flags, _connected_geometry_load_shaders_bit))
					{
						material_flags |= FLAG(_connected_material_render_bit) | FLAG(_connected_material_render_visible_bit) | FLAG(_connected_material_render_two_sided_bit);
					}

					if (TEST_FLAG(load_parameter_flags, _connected_geometry_load_collision_bit))
					{
						material_flags |= FLAG(_connected_material_collision_bsp_bit) | FLAG(_connected_material_collision_bit) | FLAG(_connected_material_collision_two_sided_bit);
					}

					material_index = get_material(_connected_material_type_normal, material_flags, 0, "unknown", NONE, NULL, 0, NULL, true, NULL);
				}

				match_assert(THIS_FILE, 3106, materials.is_valid_index(material_index));

				triangle->section_index = NONE;
				triangle->subsection_index = NONE;
				triangle->most_influential_node_index = NONE;
				triangle->material_index = material_index;

				for (triangle_vertex_index = 0; triangle_vertex_index < k_vertices_per_triangle_count; triangle_vertex_index++)
				{
					triangle->vertex_indices[triangle_vertex_index] = section_vertex_indices[intermediate_triangle->vertex_indices[triangle_vertex_index] * sections.count + section_index];
					match_assert(THIS_FILE, 3120, section->temp_vertices.is_valid_index(triangle->vertex_indices[triangle_vertex_index]));
				}

				csmemset(triangle->edge_designators, NONE, sizeof(triangle->edge_designators));
				triangle->plane_designator = NONE;
			}
		}

		if (failed_triangle_count > 0)
		{
			long material_index;

			match_report_warning(THIS_FILE, 3130)(error_state, "*couldn't find correct section for some triangles",
				"couldn't find correct section for %d triangles - maybe the material names are invalid?", failed_triangle_count);

			for (material_index = 0; material_index < intermediate_geometry->materials.count; material_index++)
			{
				if (material_failed_triangle_counts[material_index] > 0)
				{
					parsed_intermediate_material const *material = parsed_intermediate_materials.get_element(material_index);

					error(_error_silent, "\t#%d: '%s' (%s): %d triangles", material_index, material->parsed_material_name, material->parsed_shader_name, material_failed_triangle_counts[material_index]);
				}
			}
		}

		if (unattached_vertex_count > 0)
		{
			error(_error_silent, "### WARNING '%s': %d vertices were not attached to any triangle", intermediate_geometry->name, unattached_vertex_count);
		}

		match_delete_array(THIS_FILE, 3157, vertex_section_flags);
		match_delete_array(THIS_FILE, 3158, section_vertex_indices);
		match_delete_array(THIS_FILE, 3159, triangle_section_indices);
		match_delete_array(THIS_FILE, 3160, section_triangle_indices);
		match_delete_array(THIS_FILE, 3161, material_failed_triangle_counts);
		match_delete_array(THIS_FILE, 3162, section_vertex_counts);
		match_delete_array(THIS_FILE, 3163, section_triangle_counts);

		SET_FLAG(status_flags, _connected_geometry_status_adding_vertices_and_triangles_bit, false);
		assert_meta_info_is_valid();
	}
	else
	{
		SET_FLAG(status_flags, _connected_geometry_status_adding_vertices_and_triangles_bit, false);
	}

	return true;
}

void connected_geometry::section_merge_temporary_geometry(long section_index)
{
	connected_section *section = sections.get_element(section_index);
	long first_point_index = points.count;
	long first_vertex_index = vertices.count;
	char progress_description[256];
	long section_point_index;
	long section_vertex_index;
	long section_triangle_index;

	section->first_point_index = points.count;
	section->point_count = section->temp_points.count;
	points.resize(points.count + section->temp_points.count);

	csnzprintf(progress_description, sizeof(progress_description), "section #%d: merging points", section_index);
	progress_new(progress_description);

	for (section_point_index = 0; section_point_index < section->temp_points.count; section_point_index++)
	{
		connected_point const *temp_point = section->temp_points.get_element(section_point_index);
		connected_point *point = points.get_element(section->first_point_index + section_point_index);

		progress_update(section_point_index, section->temp_points.count);
		copy_point_data(point, temp_point);
		point->section_index = section_index;
	}

	section->temp_points.clear();

	section->first_vertex_index = vertices.count;
	section->vertex_count = section->temp_vertices.count;
	vertices.resize(vertices.count + section->temp_vertices.count);

	csnzprintf(progress_description, sizeof(progress_description), "section #%d: merging vertices", section_index);
	progress_new(progress_description);

	for (section_vertex_index = 0; section_vertex_index < section->temp_vertices.count; section_vertex_index++)
	{
		connected_vertex const *temp_vertex = section->temp_vertices.get_element(section_vertex_index);
		long vertex_index = section->first_vertex_index + section_vertex_index;
		connected_vertex *vertex = vertices.get_element(vertex_index);
		connected_point *point;

		progress_update(section_vertex_index, section->temp_vertices.count);
		copy_vertex_data(vertex, temp_vertex);
		vertex->section_index = section_index;

		/* there is still one point for every vertex */
		point = points.get_element(first_point_index + section_vertex_index);
		vertex->point_index = first_point_index + section_vertex_index;
		point->associated_vertex_indices.new_element() = vertex_index;
	}

	section->temp_vertices.clear();

	section->first_triangle_index = triangles.count;
	section->triangle_count = section->temp_triangles.count;
	triangles.resize(triangles.count + section->temp_triangles.count);

	csnzprintf(progress_description, sizeof(progress_description), "section #%d: merging triangles", section_index);
	progress_new(progress_description);

	for (section_triangle_index = 0; section_triangle_index < section->temp_triangles.count; section_triangle_index++)
	{
		connected_triangle const *temp_triangle = section->temp_triangles.get_element(section_triangle_index);
		long triangle_index = section->first_triangle_index + section_triangle_index;
		connected_triangle *triangle = triangles.get_element(triangle_index);
		long triangle_vertex_index;

		progress_update(section_triangle_index, section->temp_triangles.count);
		copy_triangle_data(triangle, temp_triangle);
		triangle->section_index = section_index;

		for (triangle_vertex_index = 0; triangle_vertex_index < k_vertices_per_triangle_count; triangle_vertex_index++)
		{
			long vertex_index = first_vertex_index + temp_triangle->vertex_indices[triangle_vertex_index];
			connected_vertex *vertex = vertices.get_element(vertex_index);

			triangle->vertex_indices[triangle_vertex_index] = vertex_index;
			vertex->associated_triangle_designators.new_element() = VERTEX_TRIANGLE_DESIGNATOR(triangle_index, triangle_vertex_index);
			vertex->material_index = triangle->material_index;
		}
	}

	section->temp_triangles.clear();
	progress_done();
}
