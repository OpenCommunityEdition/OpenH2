/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/progress.h"
#include "math/real_math.h"
#include "models/render_model_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"
#include "tool/geometry/render_geometry/render_geometry.h"
#include "tool/tool.h"

#include <string.h>

/* ---------- constants */

#define THIS_FILE "geometry\\render_geometry\\render_geometry_import_model.cpp"

/* ---------- code */

void render_geometry::write_to_render_model_tag(render_model_definition *render_model) const
{
	long compression_mask = 0;
	char const *name;

	match_assert(THIS_FILE, 22, render_model);
	match_assert(THIS_FILE, 23, status_flags==(FLAG(NUMBER_OF_RENDER_GEOMETRY_STATUS_FLAGS) - 1));

	tag_block_delete_all_elements(&render_model->regions);
	tag_block_delete_all_elements(&render_model->sections);
	tag_block_delete_all_elements(&render_model->nodes);
	tag_block_delete_all_elements(&render_model->node_map);
	tag_block_delete_all_elements(&render_model->marker_groups);
	tag_block_delete_all_elements(&render_model->materials);
	tag_block_delete_all_elements(&render_model->errors);

	name = strrchr(geometry->tag_path, '\\');
	render_model->name.set_string(name ? name + 1 : geometry->tag_path);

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

	if (has_shadow_manifolds)
	{
		tool_tag_block_resize(THIS_FILE, 79, &render_model->compression_info, 1);

		geometry_compression_info *compression_info = TAG_BLOCK_GET_ELEMENT(&render_model->compression_info, 0, geometry_compression_info);

		write_to_geometry_compression_info(compression_info, &compression_mask);
	}

	progress_new("writing regions");
	tool_tag_block_resize(THIS_FILE, 91, &render_model->regions, regions.count);

	for (long region_index = 0; region_index < regions.count; region_index++)
	{
		connected_region const *c_region = geometry->regions.get_element(region_index);
		render_model_region *m_region = TAG_BLOCK_GET_ELEMENT(&render_model->regions, region_index, render_model_region);

		progress_update(region_index, regions.count);

		m_region->node_map_offset_OLD = NONE;
		m_region->node_map_size_OLD = 0;
		m_region->name.set_string(c_region->name);

		tool_tag_block_resize(THIS_FILE, 111, &m_region->permutations, c_region->permutations.count);

		for (long permutation_index = 0; permutation_index < c_region->permutations.count; permutation_index++)
		{
			connected_permutation const *c_permutation = c_region->permutations.get_element(permutation_index);
			render_model_permutation *m_permutation = TAG_BLOCK_GET_ELEMENT(&m_region->permutations, permutation_index, render_model_permutation);

			m_permutation->name.set_string(c_permutation->name);

			for (long LOD_index = 0; LOD_index < MAXIMUM_LOD_SECTIONS_PER_CONNECTED_PERMUTATION; LOD_index++)
			{
				tag_set_short(&m_permutation->section_indices[LOD_index], c_permutation->LOD_section_indices[LOD_index], sections.count);
			}
		}
	}

	progress_done();

	progress_new("writing sections");
	tool_tag_block_resize(THIS_FILE, 145, &render_model->sections, sections.count);

	for (long section_index = 0; section_index < sections.count; section_index++)
	{
		render_section const *r_section = sections.get_element(section_index);
		render_model_section *m_section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section);
		connected_section const *c_section = geometry->sections.get_element(section_index);
		render_region const *r_region = regions.get_element(c_section->region_index);
		render_dsq_info const *r_dsq_info = &r_section->dsq_info;

		progress_update(section_index, sections.count);

		m_section->geometry_classification = (short)r_section->geometry_classification;

		tool_tag_block_resize(THIS_FILE, 162, &m_section->section_data, 1);

		render_model_section_data *m_section_data = TAG_BLOCK_GET_ELEMENT(&m_section->section_data, 0, render_model_section_data);

		tag_set_short(&m_section->rigid_node_index, r_section->vertex_info.rigid_node_index, geometry->nodes.count);
		write_to_geometry_section(section_index, &m_section->section_info, &m_section_data->geometry, compression_mask);
		write_to_geometry_point_data(section_index, &m_section_data->point_data);

		if (r_section->inverse_node_map.count > 0)
		{
			tool_tag_block_resize(THIS_FILE, 176, &m_section_data->node_map, r_section->inverse_node_map.count);

			byte *m_node_map = TAG_BLOCK_GET_ELEMENT(&m_section_data->node_map, 0, byte);

			for (long index = 0; index < r_section->inverse_node_map.count; index++)
			{
				long node_index = r_section->inverse_node_map.element(index);

				tag_set_byte(&m_node_map[index], node_index, r_section->node_map.count);
			}
		}

		if (r_section->shadow_casting_part_count > 0)
		{
			render_model_shadow_info *m_shadow_info = &m_section_data->shadow_info;

			write_to_geometry_isq_info(section_index, m_shadow_info);

			if (r_section->forward_shared_edge_count != NONE)
			{
				long forward_shared_edge_index = 0;

				tool_tag_block_resize(THIS_FILE, 200, &m_shadow_info->forward_shared_edge_groups, r_section->forward_shared_edge_groups.count);
				tool_tag_block_resize(THIS_FILE, 201, &m_shadow_info->forward_shared_edges, r_section->forward_shared_edge_count);

				for (long group_index = 0; group_index < r_section->forward_shared_edge_groups.count; group_index++)
				{
					render_model_shared_edge_group *m_group = TAG_BLOCK_GET_ELEMENT(&m_shadow_info->forward_shared_edge_groups, group_index, render_model_shared_edge_group);
					render_shared_edge_group const *r_group = r_section->forward_shared_edge_groups.get_element(group_index);
					render_region_adjacency const *r_region_adjacency = region_adjacencies.get_element(r_group->region_adjacency_index);
					render_shared_edge_section_set const *r_section_set = r_region_adjacency->shared_edge_section_sets.get_element(r_group->shared_edge_section_set_index);
					render_shared_edge_section_reference const *r_section_reference = r_section_set->lower_section_references.get_element(r_group->section_reference_index);

					match_assert(THIS_FILE, 212, r_region_adjacency->lower_region_index==c_section->region_index);

					tag_set_word(&m_group->first_shared_edge_index, forward_shared_edge_index, r_section->forward_shared_edge_count);
					tag_set_word(&m_group->shared_edge_count, r_section_set->shared_edge_indices.count, r_section->forward_shared_edge_count + 1);
					tag_set_byte(&m_group->adjacent_region_index, r_region_adjacency->upper_region_index, regions.count);
					tag_set_byte(&m_group->section_set_index, r_group->shared_edge_section_set_index, r_region_adjacency->shared_edge_section_sets.count);

					for (long index = 0; index < r_section_set->shared_edge_indices.count; index++)
					{
						render_model_forward_shared_edge *m_shared_edge = TAG_BLOCK_GET_ELEMENT(&m_shadow_info->forward_shared_edges, forward_shared_edge_index, render_model_forward_shared_edge);
						long triangle_reference_index = r_section_reference->triangle_reference_indices.element(index);
						render_shared_edge const *r_shared_edge = r_region_adjacency->shared_edges.get_element(r_section_set->shared_edge_indices.element(index));
						render_triangle_reference const *r_triangle_reference = r_shared_edge->adjacent_triangle_references.get_element(triangle_reference_index);

						tag_set_word(&m_shared_edge->triangle_index, EDGE_TRIANGLE_DESIGNATOR_INDEX(r_triangle_reference->triangle_designator), r_section->shadow_casting_triangle_count);
						forward_shared_edge_index++;
					}
				}

				match_assert(THIS_FILE, 234, forward_shared_edge_index==r_section->forward_shared_edge_count);
			}

			if (r_section->backward_shared_edge_count != NONE)
			{
				long backward_shared_edge_index = 0;

				tool_tag_block_resize(THIS_FILE, 243, &m_shadow_info->backward_shared_edge_groups, r_section->backward_shared_edge_groups.count);
				tool_tag_block_resize(THIS_FILE, 244, &m_shadow_info->backward_shared_edges, r_section->backward_shared_edge_count);

				for (long group_index = 0; group_index < r_section->backward_shared_edge_groups.count; group_index++)
				{
					render_model_shared_edge_group *m_group = TAG_BLOCK_GET_ELEMENT(&m_shadow_info->backward_shared_edge_groups, group_index, render_model_shared_edge_group);
					render_shared_edge_group const *r_group = r_section->backward_shared_edge_groups.get_element(group_index);
					render_region_adjacency const *r_region_adjacency = region_adjacencies.get_element(r_group->region_adjacency_index);
					render_shared_edge_section_set const *r_section_set = r_region_adjacency->shared_edge_section_sets.get_element(r_group->shared_edge_section_set_index);
					render_shared_edge_section_reference const *r_section_reference = r_section_set->upper_section_references.get_element(r_group->section_reference_index);

					match_assert(THIS_FILE, 255, r_region_adjacency->upper_region_index==c_section->region_index);

					tag_set_word(&m_group->first_shared_edge_index, backward_shared_edge_index, r_section->backward_shared_edge_count);
					tag_set_word(&m_group->shared_edge_count, r_section_set->shared_edge_indices.count, r_section->backward_shared_edge_count + 1);
					tag_set_byte(&m_group->adjacent_region_index, r_region_adjacency->lower_region_index, regions.count);
					tag_set_byte(&m_group->section_set_index, r_group->shared_edge_section_set_index, r_region_adjacency->shared_edge_section_sets.count);

					for (long index = 0; index < r_section_set->shared_edge_indices.count; index++)
					{
						render_model_backward_shared_edge *m_shared_edge = TAG_BLOCK_GET_ELEMENT(&m_shadow_info->backward_shared_edges, backward_shared_edge_index, render_model_backward_shared_edge);
						long triangle_reference_index = r_section_reference->triangle_reference_indices.element(index);
						render_shared_edge const *r_shared_edge = r_region_adjacency->shared_edges.get_element(r_section_set->shared_edge_indices.element(index));
						render_triangle_reference const *r_triangle_reference = r_shared_edge->adjacent_triangle_references.get_element(triangle_reference_index);
						long triangle_index = EDGE_TRIANGLE_DESIGNATOR_INDEX(r_triangle_reference->triangle_designator);
						long triangle_edge = EDGE_TRIANGLE_DESIGNATOR_EDGE(r_triangle_reference->triangle_designator);

						match_assert(THIS_FILE, 273, triangle_edge>=0 && triangle_edge<k_edges_per_triangle_count);

						tag_set_word(&m_shared_edge->triangle_index, triangle_index, r_section->shadow_casting_triangle_count);

						render_triangle const *r_triangle = r_section->triangles.get_element(triangle_index);
						long connected_triangle_index = r_triangle->connected_triangle_designator & CONNECTED_TRIANGLE_DESIGNATOR_INDEX_MASK;
						bool backfacing = CONNECTED_TRIANGLE_DESIGNATOR_BACKFACING(r_triangle->connected_triangle_designator);
						connected_triangle const *c_triangle = geometry->triangles.get_element(connected_triangle_index);
						long triangle_vertex1 = render_triangle_vertex_table[backfacing][triangle_edge];
						long triangle_vertex2 = (triangle_vertex1 + 1) % k_vertices_per_triangle_count;
						long connected_vertex_index1 = c_triangle->vertex_indices[triangle_vertex1];
						long connected_vertex_index2 = c_triangle->vertex_indices[triangle_vertex2];
						connected_vertex_render_mapping const *vertex_mapping1 = connected_vertex_mappings.get_element(connected_vertex_index1);
						connected_vertex_render_mapping const *vertex_mapping2 = connected_vertex_mappings.get_element(connected_vertex_index2);
						long vertex_index1 = vertex_mapping1->vertex_indices[backfacing];
						long vertex_index2 = vertex_mapping2->vertex_indices[backfacing];

						match_assert(THIS_FILE, 291, connected_triangle_index==r_triangle_reference->connected_triangle_index);
						match_assert(THIS_FILE, 292, vertex_mapping1->part_index==r_triangle_reference->part_index);
						match_assert(THIS_FILE, 293, vertex_mapping2->part_index==r_triangle_reference->part_index);

						tag_set_word(&m_shared_edge->vertex_indices[0], vertex_index1, r_section->vertices.count);
						tag_set_word(&m_shared_edge->vertex_indices[1], vertex_index2, r_section->vertices.count);
						backward_shared_edge_index++;
					}
				}

				match_assert(THIS_FILE, 303, backward_shared_edge_index==r_section->backward_shared_edge_count);
			}
		}

		if (r_dsq_info->valid)
		{
			render_model_dsq_info *m_dsq_info = &m_section_data->dsq_info;

			tag_set_word(&m_dsq_info->carmack_silhouette_quad_count, r_dsq_info->carmack_silhouette_quad_count, r_dsq_info->dsq_silhouette_quads.count + 1);

			tool_tag_block_resize(THIS_FILE, 319, &m_dsq_info->raw_vertices, r_dsq_info->dsq_vertices.count);

			for (long index = 0; index < r_dsq_info->dsq_vertices.count; index++)
			{
				render_dsq_vertex const *r_dsq_vertex = r_dsq_info->dsq_vertices.get_element(index);
				render_model_dsq_raw_vertex *m_dsq_vertex = TAG_BLOCK_GET_ELEMENT(&m_dsq_info->raw_vertices, index, render_model_dsq_raw_vertex);
				connected_point const *c_point = geometry->points.get_element(r_dsq_vertex->connected_point_index);
				long plane_index = TRIANGLE_PLANE_DESIGNATOR_INDEX(r_dsq_vertex->plane_designator);
				bool plane_reversed = TRIANGLE_PLANE_DESIGNATOR_REVERSED(r_dsq_vertex->plane_designator);
				connected_plane const *c_plane = geometry->planes.get_element(plane_index);
				long node_index = c_point->node_indices[0];
				long node_count = geometry->nodes.count;

				match_assert(THIS_FILE, 338, c_point->node_indices[1]==NONE);

				m_dsq_vertex->position = c_point->position;

				if (plane_reversed)
				{
					negate_vector3d(&c_plane->plane.n, &m_dsq_vertex->plane.n);
					m_dsq_vertex->plane.d = -c_plane->plane.d;
				}
				else
				{
					m_dsq_vertex->plane = c_plane->plane;
				}

				if (r_section->inverse_node_map.count > 0)
				{
					node_index = r_section->node_map.element(node_index);
					node_count = r_section->inverse_node_map.count;
				}

				tag_set_long(&m_dsq_vertex->node_index, node_index, node_count, false);
			}

			tool_tag_block_resize(THIS_FILE, 365, &m_dsq_info->strip_indices, r_dsq_info->dsq_strip_indices.count);

			for (long index = 0; index < r_dsq_info->dsq_strip_indices.count; index++)
			{
				long vertex_index = r_dsq_info->dsq_strip_indices.element(index);
				word *m_strip_index = TAG_BLOCK_GET_ELEMENT(&m_dsq_info->strip_indices, index, word);

				tag_set_word(m_strip_index, vertex_index, r_dsq_info->dsq_vertices.count);
			}

			tool_tag_block_resize(THIS_FILE, 380, &m_dsq_info->silhouette_quads, r_dsq_info->dsq_silhouette_quads.count);

			for (long index = 0; index < r_dsq_info->dsq_silhouette_quads.count; index++)
			{
				render_dsq_silhouette_quad const *r_quad = r_dsq_info->dsq_silhouette_quads.get_element(index);
				render_model_dsq_silhouette_quad *m_quad = TAG_BLOCK_GET_ELEMENT(&m_dsq_info->silhouette_quads, index, render_model_dsq_silhouette_quad);

				tag_set_word(&m_quad->vertex_indices[0], r_quad->vertex_indices[0], r_dsq_info->dsq_vertices.count);
				tag_set_word(&m_quad->vertex_indices[1], r_quad->vertex_indices[1], r_dsq_info->dsq_vertices.count);
				tag_set_word(&m_quad->vertex_indices[2], r_quad->vertex_indices[2], r_dsq_info->dsq_vertices.count);
				tag_set_word(&m_quad->vertex_indices[3], r_quad->vertex_indices[3], r_dsq_info->dsq_vertices.count);
			}
		}
	}

	progress_done();

	if (sections.count > 1)
	{
		tool_tag_block_resize(THIS_FILE, 402, &render_model->invalid_section_pair_bits, invalid_section_pairs.count);
		csmemcpy(render_model->invalid_section_pair_bits.address, invalid_section_pairs.elements, invalid_section_pairs.count * invalid_section_pairs.element_size);
	}

	progress_new("writing section groups");
	tool_tag_block_resize(THIS_FILE, 413, &render_model->section_groups, section_groups.count);

	for (long section_group_index = 0; section_group_index < section_groups.count; section_group_index++)
	{
		render_section_group const *r_section_group = section_groups.get_element(section_group_index);
		render_model_section_group *m_section_group = TAG_BLOCK_GET_ELEMENT(&render_model->section_groups, section_group_index, render_model_section_group);

		progress_update(section_group_index, section_groups.count);

		tag_set_word(&m_section_group->detail_level_flags, r_section_group->LOD_flags, FLAG(NUMBER_OF_GEOMETRY_DETAIL_LEVELS));

		tool_tag_block_resize(THIS_FILE, 431, &m_section_group->compound_nodes, r_section_group->compound_nodes.count);

		for (long compound_node_index = 0; compound_node_index < r_section_group->compound_nodes.count; compound_node_index++)
		{
			render_compound_node const *r_compound_node = r_section_group->compound_nodes.get_element(compound_node_index);
			render_model_compound_node *m_compound_node = TAG_BLOCK_GET_ELEMENT(&m_section_group->compound_nodes, compound_node_index, render_model_compound_node);

			match_assert(THIS_FILE, 440, r_compound_node->influences.count<=NUMBEROF(m_compound_node->node_indices));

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

	progress_new("writing nodes");
	tool_tag_block_resize(THIS_FILE, 481, &render_model->nodes, geometry->nodes.count);

	for (long node_index = 0; node_index < geometry->nodes.count; node_index++)
	{
		connected_node const *c_node = geometry->nodes.get_element(node_index);
		render_model_node *m_node = TAG_BLOCK_GET_ELEMENT(&render_model->nodes, node_index, render_model_node);

		progress_update(node_index, geometry->nodes.count);

		m_node->name.set_string(c_node->name);
		tag_set_short(&m_node->parent_node_index, c_node->parent_node_index, geometry->nodes.count);
		tag_set_short(&m_node->first_child_node_index, c_node->first_child_node_index, geometry->nodes.count);
		tag_set_short(&m_node->next_sibling_node_index, c_node->next_sibling_node_index, geometry->nodes.count);
		tag_set_word(&m_node->import_node_index, c_node->import_node_index, geometry->nodes.count);
		m_node->default_translation = c_node->default_orientation.translation;
		m_node->default_rotation = c_node->default_orientation.rotation;
		match_assert(THIS_FILE, 500, c_node->default_orientation.scale==1.0f);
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

	progress_new("writing marker groups");
	tool_tag_block_resize(THIS_FILE, 523, &render_model->marker_groups, marker_groups.count);

	for (long marker_group_index = 0; marker_group_index < marker_groups.count; marker_group_index++)
	{
		render_marker_group const *r_marker_group = marker_groups.get_element(marker_group_index);
		render_model_marker_group *m_marker_group = TAG_BLOCK_GET_ELEMENT(&render_model->marker_groups, marker_group_index, render_model_marker_group);

		progress_update(marker_group_index, marker_groups.count);

		tool_tag_block_resize(THIS_FILE, 533, &m_marker_group->markers, r_marker_group->markers.count);
		m_marker_group->name.set_string(r_marker_group->name);

		for (long marker_index = 0; marker_index < r_marker_group->markers.count; marker_index++)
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
				match_assert(THIS_FILE, 555, r_marker->permutation_index==NONE);

				m_marker->region_index = NONE;
				m_marker->permutation_index = NONE;
			}

			tag_set_byte(&m_marker->node_index, r_marker->node_index, geometry->nodes.count);
			m_marker->translation = r_marker->orientation.translation;
			m_marker->rotation = r_marker->orientation.rotation;
		}
	}

	progress_done();

	progress_new("writing materials");
	tool_tag_block_resize(THIS_FILE, 580, &render_model->materials, materials.count);

	for (long material_index = 0; material_index < materials.count; material_index++)
	{
		render_material const *r_material = materials.get_element(material_index);
		geometry_material *m_material = TAG_BLOCK_GET_ELEMENT(&render_model->materials, material_index, geometry_material);

		progress_update(material_index, materials.count);

		if (r_material->shader_group_tag == SHADER_DEFINITION_TAG)
		{
			tag_reference_set(&m_material->shader, SHADER_DEFINITION_TAG, r_material->shader_name);
		}
		else
		{
			tag_reference_set(&m_material->old_shader, r_material->shader_group_tag, r_material->shader_name);
		}

		tool_tag_block_resize(THIS_FILE, 602, &m_material->properties, r_material->properties.count);

		for (long property_index = 0; property_index < r_material->properties.count; property_index++)
		{
			render_material_property const *r_property = r_material->properties.get_element(property_index);
			geometry_material_property *m_property = TAG_BLOCK_GET_ELEMENT(&m_material->properties, 0, geometry_material_property);

			m_property->type = r_property->type;
			m_property->integer_value = r_property->int_value;
			m_property->real_value = r_property->real_value;
		}
	}

	progress_done();
}
