/* ---------- headers */

#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "cseries/progress.h"
#include "math/real_math.h"
#include "models/render_model_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"
#include "tool/geometry/render_geometry/render_geometry.h"
#include "tool/tool.h"

#include <string.h>
#include <wchar.h>

/* ---------- constants */

#define THIS_FILE ".\\geometry\\render_geometry\\render_geometry_import_model.cpp"

/* ---------- code */

void render_geometry::write_to_render_model_tag(render_model_definition *render_model) const
{
	long compression_mask = 0;

	match_assert(THIS_FILE, 22, render_model);
	match_assert(THIS_FILE, 23, status_flags==(FLAG(NUMBER_OF_RENDER_GEOMETRY_STATUS_FLAGS) - 1));

	tag_block_delete_all_elements(&render_model->regions);
	tag_block_delete_all_elements(&render_model->sections);
	tag_block_delete_all_elements(&render_model->nodes);
	tag_block_delete_all_elements(&render_model->old_node_map);
	tag_block_delete_all_elements(&render_model->marker_groups);
	tag_block_delete_all_elements(&render_model->materials);
	tag_block_delete_all_elements(&render_model->errors);

	wchar_t const *name = wcsrchr(geometry->tag_path, L'\\');

	if (name)
	{
		name = name + 1;
	}
	else
	{
		name = geometry->tag_path;
	}

	char name_char[260];

	if (!WideCharToMultiByte(CP_UTF8, 0, name, NONE, name_char, sizeof(name_char), NULL, NULL))
	{
		match_assert(THIS_FILE, 49, false);
	}
	render_model->name.set_string(name_char);

	{
		bool has_shadow_only_parts = false;

		for (long section_index = 0; section_index < sections.count; section_index++)
		{
			render_section const *r_section = sections.get_element(section_index);

			for (long part_index = 0; part_index < r_section->parts.count; part_index++)
			{
				render_part const *r_part = r_section->parts.get_element(part_index);

				if (geometry_part_type_is_shadow_only(r_part->geometry_part_type))
				{
					has_shadow_only_parts = true;
				}
			}
		}

		SET_FLAG(render_model->flags, _render_model_force_carmack_reverse_bit, has_shadow_only_parts);
	}

	SET_FLAG(render_model->flags, _render_model_force_node_maps_bit, force_node_maps);

	if (has_shadow_manifolds)
	{
		geometry_compression_info *compression_info = NULL;

		tool_tag_block_resize(THIS_FILE, 86, &render_model->compression_info, 1);
		compression_info = TAG_BLOCK_GET_ELEMENT(&render_model->compression_info, 0, geometry_compression_info);

		write_to_geometry_compression_info(compression_info, &compression_mask);
	}

	progress_new(c_string_resource(0x1345).c_str());
	tool_tag_block_resize(THIS_FILE, 98, &render_model->regions, regions.count);

	for (long region_index = 0; region_index < regions.count; region_index++)
	{
		connected_region const *c_region = geometry->regions.get_element(region_index);
		render_model_region *m_region = TAG_BLOCK_GET_ELEMENT(&render_model->regions, region_index, render_model_region);

		progress_update(region_index, regions.count);

		m_region->old_node_map_bounds[0] = NONE;
		m_region->old_node_map_bounds[1] = 0;
		char name_char[260];

		if (!WideCharToMultiByte(CP_UTF8, 0, c_region->name, NONE, name_char, sizeof(name_char), NULL, NULL))
		{
			match_assert(THIS_FILE, 115, false);
		}
		m_region->name.set_string(name_char);

		tool_tag_block_resize(THIS_FILE, 123, &m_region->permutations, c_region->permutations.count);

		for (long permutation_index = 0; permutation_index < c_region->permutations.count; permutation_index++)
		{
			connected_permutation const *c_permutation = c_region->permutations.get_element(permutation_index);
			render_model_permutation *m_permutation = TAG_BLOCK_GET_ELEMENT(&m_region->permutations, permutation_index, render_model_permutation);

			char name_char[260];

			if (!WideCharToMultiByte(CP_UTF8, 0, c_permutation->name, NONE, name_char, sizeof(name_char), NULL, NULL))
			{
				match_assert(THIS_FILE, 134, false);
			}
			m_permutation->name.set_string(name_char);

			for (long LOD_index = 0; LOD_index < MAXIMUM_LOD_SECTIONS_PER_CONNECTED_PERMUTATION; LOD_index++)
			{
				long section_index = c_permutation->LOD_section_indices[LOD_index];

				tag_set_short(&m_permutation->section_indices[LOD_index], c_permutation->LOD_section_indices[LOD_index], sections.count);
			}
		}
	}

	progress_done();

	progress_new(c_string_resource(0x1346).c_str());
	tool_tag_block_resize(THIS_FILE, 162, &render_model->sections, sections.count);

	for (long section_index = 0; section_index < sections.count; section_index++)
	{
		render_section const *r_section = sections.get_element(section_index);
		render_model_section *m_section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);
		connected_section const *c_section = geometry->sections.get_element(section_index);
		render_region const *r_region = regions.get_element(c_section->region_index);
		render_model_section_data *m_section_data = NULL;

		progress_update(section_index, sections.count);

		m_section->geometry_classification = (short)r_section->geometry_classification;

		tool_tag_block_resize(THIS_FILE, 179, &m_section->section_data, 1);

		m_section_data = TAG_BLOCK_GET_ELEMENT(&m_section->section_data, 0, render_model_section_data);

		tag_set_short(&m_section->rigid_node_index, r_section->vertex_info.rigid_node_index, geometry->nodes.count);
		write_to_geometry_section(section_index, &m_section->section_info, &m_section_data->section, compression_mask, visibility_type);
		write_to_geometry_point_data(section_index, &m_section_data->point_data);

		if (r_section->inverse_node_map.count > 0)
		{
			byte *m_node_map = NULL;

			tool_tag_block_resize(THIS_FILE, 193, &m_section_data->node_map, r_section->inverse_node_map.count);
			m_node_map = TAG_BLOCK_GET_ELEMENT(&m_section_data->node_map, 0, byte);

			for (long index = 0; index < r_section->inverse_node_map.count; index++)
			{
				long node_index = r_section->inverse_node_map.element(index);

				tag_set_byte(&m_node_map[index], node_index, r_section->node_map.count);
			}
		}
	}

	progress_done();

	if (sections.count > 1)
	{
		tool_tag_block_resize(THIS_FILE, 434, &render_model->invalid_section_pair_bits, invalid_section_pairs.count);
		csmemcpy(tag_block_get_address(&render_model->invalid_section_pair_bits), invalid_section_pairs.get_elements(), invalid_section_pairs.count * invalid_section_pairs.element_size);
	}

	progress_new(c_string_resource(0x1347).c_str());
	tool_tag_block_resize(THIS_FILE, 445, &render_model->section_groups, section_groups.count);

	for (long section_group_index = 0; section_group_index < section_groups.count; section_group_index++)
	{
		render_section_group const *r_section_group = section_groups.get_element(section_group_index);
		render_model_section_group *m_section_group = TAG_BLOCK_GET_ELEMENT(&render_model->section_groups, section_group_index, render_model_section_group);

		progress_update(section_group_index, section_groups.count);

		tag_set_word(&m_section_group->detail_level_flags, r_section_group->LOD_flags, FLAG(NUMBER_OF_GEOMETRY_DETAIL_LEVELS));

		tool_tag_block_resize(THIS_FILE, 463, &m_section_group->compound_nodes, r_section_group->compound_nodes.count);

		for (long compound_node_index = 0; compound_node_index < r_section_group->compound_nodes.count; compound_node_index++)
		{
			render_compound_node const *r_compound_node = r_section_group->compound_nodes.get_element(compound_node_index);
			render_model_compound_node *m_compound_node = TAG_BLOCK_GET_ELEMENT(&m_section_group->compound_nodes, compound_node_index, render_model_compound_node);

			match_assert(THIS_FILE, 472, r_compound_node->influences.count<=NUMBEROF(m_compound_node->node_indices));

			csmemset(m_compound_node->node_indices, NONE, sizeof(m_compound_node->node_indices));

			for (long influence_index = 0; influence_index < r_compound_node->influences.count; influence_index++)
			{
				render_compound_node_influence const *r_influence = r_compound_node->influences.get_element(influence_index);

				tag_set_byte(&m_compound_node->node_indices[influence_index], r_influence->node_index, geometry->nodes.count);

				if (influence_index < NUMBEROF(m_compound_node->node_weights))
				{
					m_compound_node->node_weights[influence_index] = r_influence->node_weight;
				}
			}
		}

		for (long LOD_index = 0; LOD_index < NUMBER_OF_GEOMETRY_DETAIL_LEVELS; LOD_index++)
		{
			if (TEST_FLAG(r_section_group->LOD_flags, LOD_index))
			{
				tag_set_char(&render_model->section_group_indices[LOD_index], section_group_index, section_groups.count);
			}
		}
	}

	progress_done();

	progress_new(c_string_resource(0x1348).c_str());
	tool_tag_block_resize(THIS_FILE, 513, &render_model->nodes, geometry->nodes.count);

	for (long node_index = 0; node_index < geometry->nodes.count; node_index++)
	{
		connected_node const *c_node = geometry->nodes.get_element(node_index);
		render_model_node *m_node = TAG_BLOCK_GET_ELEMENT(&render_model->nodes, node_index, render_model_node);

		progress_update(node_index, geometry->nodes.count);

		char name_char[260];

		if (!WideCharToMultiByte(CP_UTF8, 0, c_node->name, NONE, name_char, sizeof(name_char), NULL, NULL))
		{
			match_assert(THIS_FILE, 526, false);
		}
		m_node->name.set_string(name_char);
		tag_set_short(&m_node->parent_node_index, c_node->parent_node_index, geometry->nodes.count);
		tag_set_short(&m_node->first_child_node_index, c_node->first_child_node_index, geometry->nodes.count);
		tag_set_short(&m_node->next_sibling_node_index, c_node->next_sibling_node_index, geometry->nodes.count);
		tag_set_word((word *)&m_node->import_node_index, c_node->import_node_index, geometry->nodes.count);
		m_node->default_translation = c_node->default_orientation.translation;
		m_node->default_rotation = c_node->default_orientation.rotation;
		match_assert(THIS_FILE, 537, c_node->default_orientation.scale==1.0f);
		matrix4x3_inverse(&c_node->default_transformation_from_root, &m_node->default_inverse_matrix);

		if (node_index == 0)
		{
			m_node->distance_from_parent = 0.0f;
		}
		else
		{
			m_node->distance_from_parent = magnitude3d((real_vector3d const *)&c_node->default_orientation.translation);
		}
	}

	progress_done();

	progress_new(c_string_resource(0x1349).c_str());
	tool_tag_block_resize(THIS_FILE, 560, &render_model->marker_groups, marker_groups.count);

	for (long marker_group_index = 0; marker_group_index < marker_groups.count; marker_group_index++)
	{
		render_marker_group const *r_marker_group = marker_groups.get_element(marker_group_index);
		render_model_marker_group *m_marker_group = TAG_BLOCK_GET_ELEMENT(&render_model->marker_groups, marker_group_index, render_model_marker_group);

		progress_update(marker_group_index, marker_groups.count);

		tool_tag_block_resize(THIS_FILE, 570, &m_marker_group->markers, r_marker_group->markers.count);
		long marker_index;
		char name_char[260];

		if (!WideCharToMultiByte(CP_UTF8, 0, r_marker_group->name, NONE, name_char, sizeof(name_char), NULL, NULL))
		{
			match_assert(THIS_FILE, 576, false);
		}
		m_marker_group->name.set_string(name_char);

		for (marker_index = 0; marker_index < r_marker_group->markers.count; marker_index++)
		{
			render_marker const *r_marker = r_marker_group->markers.get_element(marker_index);
			render_model_marker *m_marker = TAG_BLOCK_GET_ELEMENT(&m_marker_group->markers, marker_index, render_model_marker);

			if (r_marker->region_index != NONE)
			{
				connected_region const *c_region = geometry->regions.get_element(r_marker->region_index);

				tag_set_char(&m_marker->region_index, r_marker->region_index, regions.count);
				tag_set_char(&m_marker->permutation_index, r_marker->permutation_index, c_region->permutations.count);
			}
			else
			{
				match_assert(THIS_FILE, 597, r_marker->permutation_index==NONE);

				m_marker->region_index = NONE;
				m_marker->permutation_index = NONE;
			}

			tag_set_byte(&m_marker->node_index, r_marker->node_index, geometry->nodes.count);
			m_marker->translation = r_marker->orientation.translation;
			m_marker->rotation = r_marker->orientation.rotation;
			m_marker->scale = r_marker->orientation.scale;
		}
	}

	progress_done();

	progress_new(c_string_resource(0x134a).c_str());
	tool_tag_block_resize(THIS_FILE, 619, &render_model->materials, materials.count);

	for (long material_index = 0; material_index < materials.count; material_index++)
	{
		render_material const *r_material = materials.get_element(material_index);
		geometry_material *m_material = TAG_BLOCK_GET_ELEMENT(&render_model->materials, material_index, geometry_material);

		progress_update(material_index, materials.count);

		char shader_tag_path_char[260];

		if (!WideCharToMultiByte(CP_UTF8, 0, r_material->shader_name, NONE, shader_tag_path_char, sizeof(shader_tag_path_char), NULL, NULL))
		{
			match_assert(THIS_FILE, 631, false);
		}

		if (r_material->shader_group_tag == SHADER_DEFINITION_TAG)
		{
			tag_reference_set(&m_material->shader, r_material->shader_group_tag, shader_tag_path_char);
		}
		else
		{
			tag_reference_set(&m_material->old_shader, r_material->shader_group_tag, shader_tag_path_char);
		}

		tool_tag_block_resize(THIS_FILE, 646, &m_material->properties, r_material->properties.count);

		for (long property_index = 0; property_index < r_material->properties.count; property_index++)
		{
			render_material_property const *r_property = r_material->properties.get_element(property_index);
			geometry_material_property *m_property = TAG_BLOCK_GET_ELEMENT(&m_material->properties, property_index, geometry_material_property);

			m_property->type = r_property->type;
			m_property->integer_value = r_property->int_value;
			m_property->real_value = r_property->real_value;
		}
	}

	progress_done();
}
