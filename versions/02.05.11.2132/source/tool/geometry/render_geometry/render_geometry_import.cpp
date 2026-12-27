/* ---------- headers */

#include "cseries/cseries.h"
#include "geometry/geometry_definitions_new.h"
#include "math/real_math.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"
#include "tool/geometry/render_geometry/render_geometry.h"
#include "tool/tool.h"

/* ---------- constants */

#define THIS_FILE "geometry\\render_geometry\\render_geometry_import.cpp"

/* ---------- code */

void render_geometry::write_to_geometry_compression_info(geometry_compression_info *out_compression_info, long *out_compression_mask) const
{
	match_assert(THIS_FILE, 19, out_compression_info);
	match_assert(THIS_FILE, 20, out_compression_mask);

	*out_compression_mask = 0;

	if (position_bounds.x0 < position_bounds.x1 && position_bounds.y0 < position_bounds.y1 && position_bounds.z0 < position_bounds.z1)
	{
		out_compression_info->position_bounds = position_bounds;
		SET_FLAG(*out_compression_mask, _geometry_compression_position_bit, true);
	}

	if (texcoord_bounds.x0 < texcoord_bounds.x1 && texcoord_bounds.y0 < texcoord_bounds.y1)
	{
		out_compression_info->texcoord_bounds = texcoord_bounds;
		SET_FLAG(*out_compression_mask, _geometry_compression_texcoord_bit, true);
	}

	if (secondary_texcoord_bounds.x0 < secondary_texcoord_bounds.x1 && secondary_texcoord_bounds.y0 < secondary_texcoord_bounds.y1)
	{
		out_compression_info->secondary_texcoord_bounds = secondary_texcoord_bounds;
		SET_FLAG(*out_compression_mask, _geometry_compression_secondary_texcoord_bit, true);
	}
}

void render_geometry::write_to_geometry_section(long section_index, geometry_section_info *out_geometry_section_info, geometry_section *out_geometry_section, long geometry_compression_flags) const
{
	render_section const *r_section = sections.get_element(section_index);

	match_assert(THIS_FILE, 57, out_geometry_section_info);
	match_assert(THIS_FILE, 58, out_geometry_section);

	tag_set_word(&out_geometry_section_info->geometry_classification_OLD, r_section->geometry_classification, NUMBER_OF_GEOMETRY_CLASSIFICATIONS);
	tag_set_word(&out_geometry_section_info->geometry_compression_flags, geometry_compression_flags, FLAG(NUMBER_OF_GEOMETRY_COMPRESSION_FLAGS));

	if (has_shadow_manifolds)
	{
		long local_compression_mask;

		tool_tag_block_resize(THIS_FILE, 69, &out_geometry_section_info->compression_info, 1);

		geometry_compression_info *out_compression_info = TAG_BLOCK_GET_ELEMENT(&out_geometry_section_info->compression_info, 0, geometry_compression_info);

		write_to_geometry_compression_info(out_compression_info, &local_compression_mask);
	}

	tag_set_word(&out_geometry_section_info->total_vertex_count, r_section->vertices.count, MAXIMUM_VERTICES_PER_GEOMETRY_SECTION + 1);
	tag_set_word(&out_geometry_section_info->total_triangle_count, r_section->triangles.count, MAXIMUM_TRIANGLES_PER_GEOMETRY_SECTION + 1);
	tag_set_word(&out_geometry_section_info->total_part_count, r_section->parts.count, MAXIMUM_PARTS_PER_GEOMETRY_SECTION);
	tag_set_word(&out_geometry_section_info->shadow_casting_triangle_count, r_section->shadow_casting_triangle_count, r_section->triangles.count + 1);
	tag_set_word(&out_geometry_section_info->shadow_casting_rigid_triangle_count_OLD, r_section->shadow_casting_rigid_triangle_count, r_section->triangles.count + 1);
	tag_set_word(&out_geometry_section_info->shadow_casting_part_count, r_section->shadow_casting_part_count, r_section->parts.count + 1);
	tag_set_word(&out_geometry_section_info->opaque_point_count_OLD, has_points ? r_section->opaque_point_count : 0, r_section->opaque_vertex_count + 1);
	tag_set_word(&out_geometry_section_info->opaque_vertex_count_OLD, r_section->opaque_vertex_count, r_section->vertices.count + 1);
	tag_set_word(&out_geometry_section_info->opaque_part_count, r_section->opaque_part_count, r_section->parts.count + 1);
	tag_set_byte(&out_geometry_section_info->opaque_maximum_nodes_per_vertex, r_section->opaque_max_nodes_per_vertex == NONE ? 0 : r_section->opaque_max_nodes_per_vertex, MAXIMUM_NODE_INDICES_PER_RENDER_VERTEX + 1);
	tag_set_byte(&out_geometry_section_info->transparent_maximum_nodes_per_vertex, r_section->transparent_max_nodes_per_vertex == NONE ? 0 : r_section->transparent_max_nodes_per_vertex, MAXIMUM_NODE_INDICES_PER_RENDER_VERTEX + 1);
	tag_set_byte(&out_geometry_section_info->hardware_node_count, r_section->hardware_node_count == NONE ? 0 : r_section->hardware_node_count, 36);

	connected_section const *c_section = geometry->sections.get_element(section_index);
	render_region const *r_region = regions.get_element(c_section->region_index);

	tool_tag_block_resize(THIS_FILE, 94, &out_geometry_section->raw_vertices, r_section->vertices.count);

	for (long vertex_index = 0; vertex_index < r_section->vertices.count; vertex_index++)
	{
		render_vertex const *r_vertex = r_section->vertices.get_element(vertex_index);
		geometry_vertex *out_vertex = TAG_BLOCK_GET_ELEMENT(&out_geometry_section->raw_vertices, vertex_index, geometry_vertex);

		write_to_geometry_point(out_vertex, section_index, vertex_index, true);

		out_vertex->texcoord = r_vertex->texcoords[0];
		out_vertex->normal = r_vertex->normal;
		out_vertex->binormal = r_vertex->tangent_spaces[0].binormal;
		out_vertex->tangent = r_vertex->tangent_spaces[0].tangent;
		out_vertex->secondary_texcoord = r_vertex->texcoords[1];
	}

	tool_tag_block_resize(THIS_FILE, 116, &out_geometry_section->strip_indices, r_section->strip_indices.count);

	word *out_strip_index = (word *)out_geometry_section->strip_indices.address;

	for (long strip_index = 0; strip_index < r_section->strip_indices.count; strip_index++, out_strip_index++)
	{
		long r_strip_index = r_section->strip_indices.element(strip_index);

		tag_set_word(out_strip_index, r_strip_index, r_section->vertices.count);
	}

	tool_tag_block_resize(THIS_FILE, 131, &out_geometry_section->parts, r_section->parts.count);

	for (long part_index = 0; part_index < r_section->parts.count; part_index++)
	{
		render_part const *r_part = r_section->parts.get_element(part_index);
		connected_material const *c_material = geometry->materials.get_element(r_part->connected_material_index);
		geometry_part *g_part = TAG_BLOCK_GET_ELEMENT(&out_geometry_section->parts, part_index, geometry_part);
		long material_index = connected_material_render_material_indices.element(r_part->connected_material_index);
		word flags = 0;

		if (TEST_FLAG(c_material->flags, _connected_material_render_decalable_bit))
		{
			SET_FLAG(flags, _geometry_part_decalable_bit, true);
		}
		SET_FLAG(flags, _geometry_part_new_part_types_bit, true);

		tag_set_word(&g_part->type, r_part->geometry_part_type, NUMBER_OF_GEOMETRY_PART_TYPES);
		tag_set_word(&g_part->flags, flags, FLAG(NUMBER_OF_GEOMETRY_PART_FLAGS));
		tag_set_short(&g_part->material_index, material_index, materials.count);
		tag_set_word(&g_part->geometry_subclassification, r_part->flags, NUMBER_OF_GEOMETRY_SUBCLASSIFICATIONS);
		tag_set_word(&g_part->strip_start_index, r_part->section_strip_start_index, r_section->strip_indices.count);
		tag_set_word(&g_part->indices_length, r_part->strip_index_count, r_section->strip_indices.count - r_part->section_strip_start_index + 1);
		tag_set_word(&g_part->first_vertex_index, r_part->section_first_vertex_index, r_section->vertices.count);
		tag_set_word(&g_part->vertex_count, r_part->vertex_count, r_section->vertices.count - r_part->section_first_vertex_index + 1);
		tag_set_word(&g_part->first_triangle_index, r_part->section_first_triangle_index, r_section->triangles.count);
		tag_set_word(&g_part->triangle_count, r_part->triangle_count, r_section->triangles.count - r_part->section_first_triangle_index + 1);

		if (r_part->section_first_strip_segment_index != NONE)
		{
			tag_set_word(&g_part->first_strip_segment_index, r_part->section_first_strip_segment_index, r_section->strip_segments.count);
			tag_set_word(&g_part->strip_segment_count, r_part->strip_segment_count, r_section->strip_segments.count - r_part->section_first_strip_segment_index + 1);
		}

		tag_set_byte(&g_part->maximum_nodes_per_vertex, r_part->vertex_info.max_nodes_per_vertex == NONE ? 0 : r_part->vertex_info.max_nodes_per_vertex, MAXIMUM_NODE_INDICES_PER_RENDER_VERTEX + 1);

		g_part->position.x = (r_part->bounds.x0 + r_part->bounds.x1) * 0.5f;
		g_part->position.y = (r_part->bounds.y0 + r_part->bounds.y1) * 0.5f;
		g_part->position.z = (r_part->bounds.z0 + r_part->bounds.z1) * 0.5f;

		if (has_skinning)
		{
			for (long node_num = 0; node_num < NUMBEROF(g_part->node_indices); node_num++)
			{
				tag_set_byte(&g_part->node_indices[node_num], r_part->centroid_node_indices[node_num] == NONE ? 0 : r_part->centroid_node_indices[node_num], geometry->nodes.count);

				if (node_num < NUMBEROF(g_part->node_weights))
				{
					g_part->node_weights[node_num] = r_part->centroid_node_weights[node_num];
				}
			}
		}
	}
}

void render_geometry::write_to_geometry_point_data(long section_index, geometry_point_data *out_geometry_point_data) const
{
	render_section const *r_section = sections.get_element(section_index);
	render_section_group const *r_section_group = section_groups.get_element(r_section->section_group_index);

	match_assert(THIS_FILE, 210, out_geometry_point_data);
	match_assert(THIS_FILE, 211, has_points && has_skinning);

	tool_tag_block_resize(THIS_FILE, 217, &out_geometry_point_data->raw_points, r_section->opaque_point_count);

	for (long point_index = 0; point_index < r_section->opaque_point_count; point_index++)
	{
		render_point const *r_point = r_section->points.get_element(point_index);
		long first_vertex_index = r_point->vertex_indices.element(0);
		geometry_point *out_point = TAG_BLOCK_GET_ELEMENT(&out_geometry_point_data->raw_points, point_index, geometry_point);

		write_to_geometry_point(out_point, section_index, first_vertex_index, false);
	}

	tool_tag_block_resize(THIS_FILE, 233, &out_geometry_point_data->rigid_point_groups, r_section->rigid_point_groups.count);

	for (long rigid_point_group_index = 0; rigid_point_group_index < r_section->rigid_point_groups.count; rigid_point_group_index++)
	{
		render_rigid_point_group const *r_rigid_point_group = r_section->rigid_point_groups.get_element(rigid_point_group_index);
		geometry_rigid_point_group *out_rigid_point_group = TAG_BLOCK_GET_ELEMENT(&out_geometry_point_data->rigid_point_groups, rigid_point_group_index, geometry_rigid_point_group);

		if (optimizations.sort_points_by_node && has_skinning)
		{
			match_assert(THIS_FILE, 242, r_rigid_point_group->max_nodes_per_point>=1);
			match_assert(THIS_FILE, 243, r_rigid_point_group->max_nodes_per_point>=2 || r_rigid_point_group->rigid_node_index!=NONE);
		}

		if (r_rigid_point_group->rigid_node_index == NONE)
		{
			out_rigid_point_group->rigid_node_index = NONE;
		}
		else if (has_skinning)
		{
			tag_set_byte(&out_rigid_point_group->rigid_node_index, r_rigid_point_group->rigid_node_index, geometry->nodes.count + r_section_group->compound_nodes.count);
		}
		else
		{
			match_assert(THIS_FILE, 256, r_rigid_point_group->rigid_node_index==0);
			out_rigid_point_group->rigid_node_index = 0;
		}

		tag_set_word(&out_rigid_point_group->point_count, r_rigid_point_group->point_count, r_section->opaque_point_count - r_rigid_point_group->first_point_index + 1);
		tag_set_byte(&out_rigid_point_group->nodes_per_point, r_rigid_point_group->max_nodes_per_point, MAXIMUM_NODE_INDICES_PER_RENDER_VERTEX + 1);
	}

	tool_tag_block_resize(THIS_FILE, 269, &out_geometry_point_data->vertex_point_indices, r_section->opaque_vertex_count);

	for (long vertex_index = 0; vertex_index < r_section->opaque_vertex_count; vertex_index++)
	{
		render_vertex const *r_vertex = r_section->vertices.get_element(vertex_index);
		word *out_vertex_point_index = TAG_BLOCK_GET_ELEMENT(&out_geometry_point_data->vertex_point_indices, vertex_index, word);

		tag_set_word(out_vertex_point_index, r_vertex->section_point_index, r_section->points.count);
	}
}

void render_geometry::write_to_geometry_point(geometry_point *out_geometry_point, long section_index, long vertex_index, bool use_node_map) const
{
	render_section const *r_section = sections.get_element(section_index);
	render_vertex const *r_vertex = r_section->vertices.get_element(vertex_index);

	/* always true, so the program does not have its text: that and the line are inferred */
	match_assert(THIS_FILE, 289, NUMBEROF(out_geometry_point->node_indices_NEW)==NUMBEROF(r_vertex->node_indices));

	out_geometry_point->position = r_vertex->position;

	if (has_skinning)
	{
		connected_section const *c_section = geometry->sections.get_element(section_index);
		render_region const *r_region = regions.get_element(c_section->region_index);
		render_section_group const *r_section_group = section_groups.get_element(r_section->section_group_index);

		if (r_vertex->compound_node_index != NONE)
		{
			long node_index = geometry->nodes.count + r_vertex->compound_node_index;
			long node_count = geometry->nodes.count + r_section_group->compound_nodes.count;

			if (r_section->inverse_node_map.count > 0 && use_node_map)
			{
				node_index = r_section->node_map.element(node_index);
				node_count = r_section->inverse_node_map.count;
			}

			tag_set_long(&out_geometry_point->adjusted_compound_node_index, node_index, node_count, false);
		}
		else
		{
			for (long influence_index = 0; influence_index < NUMBEROF(out_geometry_point->node_indices_NEW); influence_index++)
			{
				long node_index = r_vertex->node_indices[influence_index];
				long node_count = geometry->nodes.count;

				if (node_index != NONE && r_section->inverse_node_map.count > 0 && use_node_map)
				{
					node_index = r_section->node_map.element(node_index);
					node_count = r_section->inverse_node_map.count;
				}

				tag_set_long(&out_geometry_point->node_indices_NEW[influence_index], node_index, node_count, true);

				if (influence_index < NUMBEROF(out_geometry_point->node_weights))
				{
					out_geometry_point->node_weights[influence_index] = r_vertex->node_weights[influence_index];
				}
			}

			out_geometry_point->adjusted_compound_node_index = NONE;
		}
	}

	out_geometry_point->use_new_node_indices = true;
}

void render_geometry::write_to_geometry_isq_info(long section_index, geometry_isq_info *out_isq_info) const
{
	render_section const *r_section = sections.get_element(section_index);

	match_assert(THIS_FILE, 356, out_isq_info);

	long explicit_edge_index = 0;
	long rigid_plane_index = 0;

	SET_FLAG(out_isq_info->flags, _geometry_isq_info_swizzled_planes_bit, true);

	tool_tag_block_resize(THIS_FILE, 367, &out_isq_info->raw_planes, r_section->shadow_casting_rigid_triangle_count);
	tool_tag_block_resize(THIS_FILE, 368, &out_isq_info->rigid_plane_groups, r_section->rigid_plane_groups.count);

	for (long rigid_plane_group_index = 0; rigid_plane_group_index < r_section->rigid_plane_groups.count; rigid_plane_group_index++)
	{
		render_rigid_plane_group const *r_rigid_plane_group = r_section->rigid_plane_groups.get_element(rigid_plane_group_index);
		geometry_rigid_plane_group *out_rigid_plane_group = TAG_BLOCK_GET_ELEMENT(&out_isq_info->rigid_plane_groups, rigid_plane_group_index, geometry_rigid_plane_group);

		if (r_rigid_plane_group->rigid_node_index == NONE)
		{
			out_rigid_plane_group->rigid_node_index = NONE;
		}
		else if (has_skinning)
		{
			tag_set_byte(&out_rigid_plane_group->rigid_node_index, r_rigid_plane_group->rigid_node_index, geometry->nodes.count);
		}
		else
		{
			match_assert(THIS_FILE, 386, r_rigid_plane_group->rigid_node_index==0);
			out_rigid_plane_group->rigid_node_index = 0;
		}

		if (r_rigid_plane_group->rigid_node_index != NONE)
		{
			match_assert(THIS_FILE, 392, r_rigid_plane_group->triangle_count<=(r_section->shadow_casting_rigid_triangle_count - rigid_plane_index));
		}

		tag_set_byte(&out_rigid_plane_group->part_index, r_rigid_plane_group->part_index, r_section->parts.count);
		tag_set_word(&out_rigid_plane_group->triangle_count, r_rigid_plane_group->triangle_count, r_section->shadow_casting_triangle_count - r_rigid_plane_group->first_triangle_index + 1);

		if (r_rigid_plane_group->rigid_node_index != NONE)
		{
			for (long triangle_index = r_rigid_plane_group->first_triangle_index; triangle_index < r_rigid_plane_group->triangle_count + r_rigid_plane_group->first_triangle_index; triangle_index++)
			{
				render_triangle const *r_triangle = r_section->triangles.get_element(triangle_index);
				long c_triangle_index = r_triangle->connected_triangle_designator & CONNECTED_TRIANGLE_DESIGNATOR_INDEX_MASK;
				bool backfacing = CONNECTED_TRIANGLE_DESIGNATOR_BACKFACING(r_triangle->connected_triangle_designator);
				connected_triangle const *c_triangle = geometry->triangles.get_element(c_triangle_index);
				long c_plane_index = TRIANGLE_PLANE_DESIGNATOR_INDEX(c_triangle->plane_designator);
				bool plane_reversed = TRIANGLE_PLANE_DESIGNATOR_REVERSED(c_triangle->plane_designator);
				connected_plane const *c_plane = geometry->planes.get_element(c_plane_index);
				real_plane3d *out_plane = TAG_BLOCK_GET_ELEMENT(&out_isq_info->raw_planes, rigid_plane_index, real_plane3d);
				real_plane3d plane = c_plane->plane;

				if (backfacing != plane_reversed)
				{
					plane.n.i = -plane.n.i;
					plane.n.j = -plane.n.j;
					plane.n.k = -plane.n.k;
					plane.d = -plane.d;
				}

				*out_plane = plane;
				rigid_plane_index++;
			}
		}
	}

	match_assert(THIS_FILE, 426, rigid_plane_index==r_section->shadow_casting_rigid_triangle_count);

	tool_tag_block_resize(THIS_FILE, 433, &out_isq_info->explicit_edges, r_section->explicit_edges.count);

	for (explicit_edge_index = 0; explicit_edge_index < r_section->explicit_edges.count; explicit_edge_index++)
	{
		geometry_explicit_edge *out_explicit_edge = TAG_BLOCK_GET_ELEMENT(&out_isq_info->explicit_edges, explicit_edge_index, geometry_explicit_edge);
		render_explicit_edge const *r_explicit_edge = r_section->explicit_edges.get_element(explicit_edge_index);

		tag_set_word(&out_explicit_edge->vertex_indices[0], r_explicit_edge->vertex_indices[0], r_section->shadow_casting_vertex_count);
		tag_set_word(&out_explicit_edge->vertex_indices[1], r_explicit_edge->vertex_indices[1], r_section->shadow_casting_vertex_count);
		tag_set_word(&out_explicit_edge->triangle_indices[0], r_explicit_edge->triangle_indices[0], r_section->shadow_casting_triangle_count);
		tag_set_word(&out_explicit_edge->triangle_indices[1], r_explicit_edge->triangle_indices[1], r_section->shadow_casting_triangle_count);
	}
}
