/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/progress.h"
#include "math/real_math.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"
#include "tool/geometry/render_geometry/render_geometry.h"
#include "tool/geometry/structure_geometry/structure_builder.h"
#include "tool/tool.h"

/* ---------- constants */

#define THIS_FILE "geometry\\render_geometry\\render_geometry_import_structure.cpp"

/* ---------- code */

void render_geometry::write_to_structure_tag(structure_bsp *structure) const
{
	match_assert(THIS_FILE, 23, builder);
	match_assert(THIS_FILE, 24, structure);
	match_assert(THIS_FILE, 25, status_flags==(FLAG(NUMBER_OF_RENDER_GEOMETRY_STATUS_FLAGS) - 1));

	/* surface references */
	{
		long leaf_count = builder->leaves.count;
		long leaf_index;

		tag_block_resize(&structure->surface_references, 0);

		for (leaf_index = 0; leaf_index < leaf_count; leaf_index++)
		{
			structure_builder_leaf const *builder_leaf = builder->leaves.get_element(leaf_index);
			render_section const *r_section = sections.get_element(builder_leaf->cluster_index);
			structure_leaf *leaf = TAG_BLOCK_GET_ELEMENT(&structure->leaves, leaf_index, structure_leaf);
			long surface_reference_count = builder_leaf->surface_references.count;
			long surface_reference_index;

			leaf->first_surface_reference_index = structure->surface_references.count;

			for (surface_reference_index = 0; surface_reference_index < surface_reference_count; surface_reference_index++)
			{
				leaf_surface_reference const *builder_surface_reference = builder_leaf->surface_references.get_element(surface_reference_index);
				long connected_triangle_index = builder_surface_reference->connected_triangle_index;
				connected_triangle const *c_triangle = geometry->triangles.get_element(connected_triangle_index);
				connected_triangle_render_mapping const *triangle_mapping = connected_triangle_mappings.get_element(connected_triangle_index);
				long side;

				for (side = 0; side < NUMBER_OF_RENDER_SIDES; side++)
				{
					long triangle_index = triangle_mapping->triangle_indices[side];

					if (triangle_index != NONE)
					{
						render_triangle const *r_triangle = r_section->triangles.get_element(triangle_index);
						long new_surface_reference_index = tag_block_add_element(&structure->surface_references);
						structure_surface_reference *surface_reference = TAG_BLOCK_GET_ELEMENT(&structure->surface_references, new_surface_reference_index, structure_surface_reference);

						surface_reference->bsp3d_node_index = builder_surface_reference->bsp3d_node_index;
						surface_reference->strip_index = (word)(r_triangle->strip_start_index - 2);
						surface_reference->lightmap_triangle_index = (word)triangle_index;
					}
				}
			}

			leaf->surface_reference_count = (short)(structure->surface_references.count - leaf->first_surface_reference_index);
		}
	}

	/* clusters */
	{
		long section_index;

		progress_new("writing clusters");

		match_assert(THIS_FILE, 83, structure->clusters.count == sections.count);

		for (section_index = 0; section_index < sections.count; section_index++)
		{
			render_section const *r_section = sections.get_element(section_index);
			connected_section const *c_section = geometry->sections.get_element(section_index);
			structure_builder_cluster const *builder_cluster = builder->clusters.get_element(section_index);
			structure_cluster *s_cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, section_index, structure_cluster);
			structure_cluster_data *cluster_data;
			long strip_segment_index;
			long strip_segment_reference_index;
			long subcluster_index;

			progress_update(section_index, sections.count);

			tool_tag_block_resize(THIS_FILE, 95, &s_cluster->cluster_data, 1);
			cluster_data = TAG_BLOCK_GET_ELEMENT(&s_cluster->cluster_data, 0, structure_cluster_data);

			write_to_geometry_section(section_index, &s_cluster->section_info, &cluster_data->geometry, 0);
			s_cluster->bounds = r_section->bounds;

			tool_tag_block_resize(THIS_FILE, 107, &cluster_data->strip_section_end_indices, r_section->strip_segments.count);

			for (strip_segment_index = 0; strip_segment_index < r_section->strip_segments.count; strip_segment_index++)
			{
				render_strip_segment const *r_strip_segment = r_section->strip_segments.get_element(strip_segment_index);
				word *strip_section_end_index = TAG_BLOCK_GET_ELEMENT(&cluster_data->strip_section_end_indices, strip_segment_index, word);

				if (strip_segment_index < r_section->strip_segments.count - 1)
				{
					tag_set_word(strip_section_end_index, r_strip_segment->strip_start_index, r_section->strip_indices.count);
				}
				else
				{
					match_assert(THIS_FILE, 121, r_strip_segment->part_index==NONE);
					*strip_section_end_index = (word)r_strip_segment->strip_start_index;
				}
			}

			tool_tag_block_resize(THIS_FILE, 131, &cluster_data->strip_section_references, r_section->strip_segment_references.count);

			for (strip_segment_reference_index = 0; strip_segment_reference_index < r_section->strip_segment_references.count; strip_segment_reference_index++)
			{
				render_strip_segment_reference const *r_strip_segment_reference = r_section->strip_segment_references.get_element(strip_segment_reference_index);
				structure_strip_section_reference *strip_section_reference = TAG_BLOCK_GET_ELEMENT(&cluster_data->strip_section_references, strip_segment_reference_index, structure_strip_section_reference);

				tag_set_word(&strip_section_reference->strip_section_index, r_strip_segment_reference->strip_segment_index, r_section->strip_segments.count);
				tag_set_byte(&strip_section_reference->part_index, r_strip_segment_reference->part_index, r_section->parts.count);
				strip_section_reference->lightmap_fragment_index = NONE;
			}

			tool_tag_block_resize(THIS_FILE, 148, &s_cluster->subclusters, r_section->subclusters.count);

			for (subcluster_index = 0; subcluster_index < builder_cluster->subclusters.count; subcluster_index++)
			{
				structure_builder_subcluster const *builder_subcluster = builder_cluster->subclusters.get_element(subcluster_index);
				render_subcluster const *r_subcluster = r_section->subclusters.get_element(subcluster_index);
				structure_subcluster *subcluster = TAG_BLOCK_GET_ELEMENT(&s_cluster->subclusters, subcluster_index, structure_subcluster);

				subcluster->bounds = builder_subcluster->bounds;
				tag_set_word(&subcluster->first_strip_section_reference_index, r_subcluster->first_strip_segment_reference_index, r_section->strip_segment_references.count);
				tag_set_word(&subcluster->strip_section_reference_count, r_subcluster->strip_segment_reference_count, r_section->strip_segment_references.count - r_subcluster->first_strip_segment_reference_index + 1);
				tag_set_short(&subcluster->first_shadow_edge_index, r_subcluster->first_explicit_edge_index, r_section->explicit_edges.count);
				tag_set_word(&subcluster->shadow_edge_count, r_subcluster->explicit_edge_count, r_section->explicit_edges.count - r_subcluster->first_explicit_edge_index + 1);
			}

			if (TEST_FLAG(r_section->flags, _render_section_valid_shadow_manifold_bit))
			{
				structure_cluster_isq_info *isq_info = &cluster_data->isq_info;
				long subcluster_boundary_index;

				write_to_geometry_isq_info(section_index, &isq_info->geometry);

				tool_tag_block_resize(THIS_FILE, 176, &isq_info->strip_section_shadow_indices, r_section->strip_segments.count);

				for (strip_segment_index = 0; strip_segment_index < r_section->strip_segments.count; strip_segment_index++)
				{
					render_strip_segment const *r_strip_segment = r_section->strip_segments.get_element(strip_segment_index);
					word *strip_section_shadow_index = TAG_BLOCK_GET_ELEMENT(&isq_info->strip_section_shadow_indices, strip_segment_index, word);

					if (strip_segment_index < r_section->strip_segments.count - 1)
					{
						match_assert(THIS_FILE, 185, r_strip_segment->part_index>=0 && r_strip_segment->part_index<r_section->parts.count);
						tag_set_word(strip_section_shadow_index, r_strip_segment->section_triangle_index, r_section->triangles.count);
					}
					else
					{
						match_assert(THIS_FILE, 191, r_strip_segment->part_index==NONE);
						*strip_section_shadow_index = 0;
					}
				}

				if (r_section->forward_shared_edge_count > 0)
				{
					long section_forward_shared_edge_index = 0;
					long group_index;

					tool_tag_block_resize(THIS_FILE, 203, &isq_info->forward_edge_groups, r_section->forward_shared_edge_groups.count);
					tool_tag_block_resize(THIS_FILE, 204, &isq_info->forward_edges, r_section->forward_shared_edge_count);

					for (group_index = 0; group_index < r_section->forward_shared_edge_groups.count; group_index++)
					{
						structure_shared_edge_group *shared_edge_group = TAG_BLOCK_GET_ELEMENT(&isq_info->forward_edge_groups, group_index, structure_shared_edge_group);
						render_shared_edge_group const *r_shared_edge_group = r_section->forward_shared_edge_groups.get_element(group_index);
						array_template<render_shared_edge> const *r_shared_edges;
						long adjacent_section_index = NONE;
						long edge_index;

						if (r_shared_edge_group->region_adjacency_index != NONE)
						{
							render_region_adjacency const *r_region_adjacency = region_adjacencies.get_element(r_shared_edge_group->region_adjacency_index);
							render_section const *r_adjacent_section = sections.get_element(r_region_adjacency->upper_region_index);

							match_assert(THIS_FILE, 219, r_region_adjacency->lower_region_index==c_section->region_index);

							if (TEST_FLAG(r_adjacent_section->flags, _render_section_valid_shadow_manifold_bit))
							{
								adjacent_section_index = r_region_adjacency->upper_region_index;
							}

							r_shared_edges = &r_region_adjacency->shared_edges;
						}
						else
						{
							r_shared_edges = &r_section->open_edges;
						}

						match_assert(THIS_FILE, 233, section_forward_shared_edge_index==r_shared_edge_group->first_shared_edge_offset);

						tag_set_word(&shared_edge_group->first_shared_edge_index, section_forward_shared_edge_index, r_section->forward_shared_edge_count);
						tag_set_word(&shared_edge_group->shared_edge_count, r_shared_edge_group->shared_edge_indices.count, r_section->forward_shared_edge_count - section_forward_shared_edge_index + 1);
						tag_set_word(&shared_edge_group->subcluster_index, r_shared_edge_group->subcluster_index, r_section->subclusters.count);
						tag_set_short(&shared_edge_group->adjacent_cluster_index, adjacent_section_index, sections.count);

						for (edge_index = 0; edge_index < r_shared_edge_group->shared_edge_indices.count; edge_index++)
						{
							structure_shared_edge *shared_edge = TAG_BLOCK_GET_ELEMENT(&isq_info->forward_edges, section_forward_shared_edge_index, structure_shared_edge);
							render_shared_edge const *r_shared_edge = r_shared_edges->get_element(r_shared_edge_group->shared_edge_indices.element(edge_index));
							render_triangle_reference const *r_triangle_reference = r_shared_edge->adjacent_triangle_references.get_element(0);
							long triangle_index = EDGE_TRIANGLE_DESIGNATOR_INDEX(r_triangle_reference->triangle_designator);
							long triangle_edge = EDGE_TRIANGLE_DESIGNATOR_EDGE(r_triangle_reference->triangle_designator);

							match_assert(THIS_FILE, 250, triangle_edge>=0 && triangle_edge<k_edges_per_triangle_count);

							tag_set_word(&shared_edge->plane_index, triangle_index, r_section->shadow_casting_triangle_count);

							if (adjacent_section_index != NONE)
							{
								tag_set_word(&shared_edge->forward_edge_index, r_shared_edge->backward_shared_edge_index, 0xFFFFFF);
							}
							else
							{
								shared_edge->forward_edge_index = (word)NONE;
							}

							{
								render_triangle const *r_triangle = r_section->triangles.get_element(triangle_index);
								long connected_triangle_index = r_triangle->connected_triangle_designator & CONNECTED_TRIANGLE_DESIGNATOR_INDEX_MASK;
								bool backfacing = CONNECTED_TRIANGLE_DESIGNATOR_BACKFACING(r_triangle->connected_triangle_designator);
								connected_triangle const *c_triangle = geometry->triangles.get_element(connected_triangle_index);
								long connected_triangle_edge = render_triangle_vertex_table[backfacing][triangle_edge];
								long connected_vertex1_index = c_triangle->vertex_indices[connected_triangle_edge];
								long connected_vertex2_index = c_triangle->vertex_indices[(connected_triangle_edge + 1) % k_edges_per_triangle_count];
								connected_vertex_render_mapping const *vertex_mapping1 = connected_vertex_mappings.get_element(connected_vertex1_index);
								connected_vertex_render_mapping const *vertex_mapping2 = connected_vertex_mappings.get_element(connected_vertex2_index);
								long vertex1_index = vertex_mapping1->vertex_indices[backfacing];
								long vertex2_index = vertex_mapping2->vertex_indices[backfacing];

								match_assert(THIS_FILE, 277, connected_triangle_index==r_triangle_reference->connected_triangle_index);
								match_assert(THIS_FILE, 278, vertex_mapping1->part_index==r_triangle_reference->part_index);
								match_assert(THIS_FILE, 279, vertex_mapping2->part_index==r_triangle_reference->part_index);

								tag_set_word(&shared_edge->vertex_indices[0], vertex1_index, r_section->vertices.count);
								tag_set_word(&shared_edge->vertex_indices[1], vertex2_index, r_section->vertices.count);
							}

							section_forward_shared_edge_index++;
						}
					}

					match_assert(THIS_FILE, 289, section_forward_shared_edge_index==r_section->forward_shared_edge_count);
				}

				if (r_section->backward_shared_edge_count > 0)
				{
					long section_backward_shared_edge_index = 0;
					long group_index;

					tool_tag_block_resize(THIS_FILE, 298, &isq_info->backward_edge_groups, r_section->backward_shared_edge_groups.count);
					tool_tag_block_resize(THIS_FILE, 299, &isq_info->backward_edges, r_section->backward_shared_edge_count);

					for (group_index = 0; group_index < r_section->backward_shared_edge_groups.count; group_index++)
					{
						structure_shared_edge_group *shared_edge_group = TAG_BLOCK_GET_ELEMENT(&isq_info->backward_edge_groups, group_index, structure_shared_edge_group);
						render_shared_edge_group const *r_shared_edge_group = r_section->backward_shared_edge_groups.get_element(group_index);
						array_template<render_shared_edge> const *r_shared_edges;
						long adjacent_section_index = NONE;
						long edge_index;

						if (r_shared_edge_group->region_adjacency_index != NONE)
						{
							render_region_adjacency const *r_region_adjacency = region_adjacencies.get_element(r_shared_edge_group->region_adjacency_index);
							render_section const *r_adjacent_section = sections.get_element(r_region_adjacency->lower_region_index);

							match_assert(THIS_FILE, 314, r_region_adjacency->upper_region_index==c_section->region_index);

							if (TEST_FLAG(r_adjacent_section->flags, _render_section_valid_shadow_manifold_bit))
							{
								adjacent_section_index = r_region_adjacency->lower_region_index;
							}

							r_shared_edges = &r_region_adjacency->shared_edges;
						}
						else
						{
							match_vassert(THIS_FILE, 325, false, "found backward edge without region-adjacency");
							r_shared_edges = &r_section->open_edges;
						}

						match_assert(THIS_FILE, 329, section_backward_shared_edge_index==r_shared_edge_group->first_shared_edge_offset);

						tag_set_word(&shared_edge_group->first_shared_edge_index, section_backward_shared_edge_index, r_section->backward_shared_edge_count);
						tag_set_word(&shared_edge_group->shared_edge_count, r_shared_edge_group->shared_edge_indices.count, r_section->backward_shared_edge_count - section_backward_shared_edge_index + 1);
						tag_set_word(&shared_edge_group->subcluster_index, r_shared_edge_group->subcluster_index, r_section->subclusters.count);
						tag_set_short(&shared_edge_group->adjacent_cluster_index, adjacent_section_index, sections.count);

						for (edge_index = 0; edge_index < r_shared_edge_group->shared_edge_indices.count; edge_index++)
						{
							structure_shared_edge *shared_edge = TAG_BLOCK_GET_ELEMENT(&isq_info->backward_edges, section_backward_shared_edge_index, structure_shared_edge);
							render_shared_edge const *r_shared_edge = r_shared_edges->get_element(r_shared_edge_group->shared_edge_indices.element(edge_index));
							render_triangle_reference const *r_triangle_reference = r_shared_edge->adjacent_triangle_references.get_element(1);
							long triangle_index = EDGE_TRIANGLE_DESIGNATOR_INDEX(r_triangle_reference->triangle_designator);
							long triangle_edge = EDGE_TRIANGLE_DESIGNATOR_EDGE(r_triangle_reference->triangle_designator);

							match_assert(THIS_FILE, 346, triangle_edge>=0 && triangle_edge<k_edges_per_triangle_count);

							tag_set_word(&shared_edge->plane_index, triangle_index, r_section->shadow_casting_triangle_count);

							if (adjacent_section_index != NONE)
							{
								tag_set_word(&shared_edge->forward_edge_index, r_shared_edge->forward_shared_edge_index, 0xFFFFFF);
							}
							else
							{
								shared_edge->forward_edge_index = (word)NONE;
							}

							{
								render_triangle const *r_triangle = r_section->triangles.get_element(triangle_index);
								long connected_triangle_index = r_triangle->connected_triangle_designator & CONNECTED_TRIANGLE_DESIGNATOR_INDEX_MASK;
								bool backfacing = CONNECTED_TRIANGLE_DESIGNATOR_BACKFACING(r_triangle->connected_triangle_designator);
								connected_triangle const *c_triangle = geometry->triangles.get_element(connected_triangle_index);
								long connected_triangle_edge = render_triangle_vertex_table[backfacing][triangle_edge];
								long connected_vertex1_index = c_triangle->vertex_indices[connected_triangle_edge];
								long connected_vertex2_index = c_triangle->vertex_indices[(connected_triangle_edge + 1) % k_edges_per_triangle_count];
								connected_vertex_render_mapping const *vertex_mapping1 = connected_vertex_mappings.get_element(connected_vertex1_index);
								connected_vertex_render_mapping const *vertex_mapping2 = connected_vertex_mappings.get_element(connected_vertex2_index);
								long vertex1_index = vertex_mapping1->vertex_indices[backfacing];
								long vertex2_index = vertex_mapping2->vertex_indices[backfacing];

								match_assert(THIS_FILE, 373, connected_triangle_index==r_triangle_reference->connected_triangle_index);
								match_assert(THIS_FILE, 374, vertex_mapping1->part_index==r_triangle_reference->part_index);
								match_assert(THIS_FILE, 375, vertex_mapping2->part_index==r_triangle_reference->part_index);

								/* the edge runs in the other direction in this triangle */
								tag_set_word(&shared_edge->vertex_indices[0], vertex2_index, r_section->vertices.count);
								tag_set_word(&shared_edge->vertex_indices[1], vertex1_index, r_section->vertices.count);
							}

							section_backward_shared_edge_index++;
						}
					}

					match_assert(THIS_FILE, 386, section_backward_shared_edge_index==r_section->backward_shared_edge_count);
				}

				tool_tag_block_resize(THIS_FILE, 393, &isq_info->subcluster_boundaries, r_section->subcluster_boundaries.count);

				for (subcluster_boundary_index = 0; subcluster_boundary_index < r_section->subcluster_boundaries.count; subcluster_boundary_index++)
				{
					render_subcluster_boundary const *r_subcluster_boundary = r_section->subcluster_boundaries.get_element(subcluster_boundary_index);
					structure_subcluster_boundary *subcluster_boundary = TAG_BLOCK_GET_ELEMENT(&isq_info->subcluster_boundaries, subcluster_boundary_index, structure_subcluster_boundary);

					tag_set_word(&subcluster_boundary->lower_subcluster_index, r_subcluster_boundary->lower_subcluster_index, r_section->subclusters.count);
					tag_set_word(&subcluster_boundary->upper_subcluster_index, r_subcluster_boundary->upper_subcluster_index, r_section->subclusters.count);
					tag_set_word(&subcluster_boundary->first_edge_index, r_subcluster_boundary->first_explicit_edge_index, r_section->explicit_edges.count);
					tag_set_word(&subcluster_boundary->edge_count, r_subcluster_boundary->explicit_edge_count, r_section->explicit_edges.count - r_subcluster_boundary->first_explicit_edge_index + 1);
				}
			}
		}

		progress_done();
	}

	/* materials */
	{
		long material_index;

		tool_tag_block_resize(THIS_FILE, 416, &structure->materials, materials.count);

		for (material_index = 0; material_index < materials.count; material_index++)
		{
			render_material const *r_material = materials.get_element(material_index);
			geometry_material *material = TAG_BLOCK_GET_ELEMENT(&structure->materials, material_index, geometry_material);
			long property_index;

			if (r_material->shader_group_tag == SHADER_DEFINITION_TAG)
			{
				tag_reference_set(&material->shader, SHADER_DEFINITION_TAG, r_material->shader_name);
			}
			else
			{
				tag_reference_set(&material->old_shader, r_material->shader_group_tag, r_material->shader_name);
			}

			tool_tag_block_resize(THIS_FILE, 436, &material->properties, r_material->properties.count);

			for (property_index = 0; property_index < r_material->properties.count; property_index++)
			{
				render_material_property const *r_property = r_material->properties.get_element(property_index);
				geometry_material_property *property = TAG_BLOCK_GET_ELEMENT(&material->properties, 0, geometry_material_property);

				property->type = r_property->type;
				property->integer_value = r_property->int_value;
				property->real_value = r_property->real_value;
			}
		}
	}
}
