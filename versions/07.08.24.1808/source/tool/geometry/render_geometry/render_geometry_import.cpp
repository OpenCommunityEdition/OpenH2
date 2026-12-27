/* ---------- headers */

#include "cseries/cseries.h"
#include "geometry/geometry_definitions_new.h"
#include "math/real_math.h"
#include "structures/structure_bsp_definitions.h"
#include "tool/geometry/connected_geometry/connected_geometry.h"
#include "tool/geometry/render_geometry/render_geometry.h"
#include "tool/geometry/structure_geometry/structure_builder.h"
#include "tool/tool.h"

/* ---------- constants */

#define THIS_FILE ".\\geometry\\render_geometry\\render_geometry_import.cpp"

static real const k_minimum_visibility_radius_squared = 0.0001f; /* the name is a guess */

/* ---------- prototypes */

void geometry_section_build_visibility_mopp(geometry_section *geometry_section, geometry_section_info const *section_info);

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

void render_geometry::build_visibility_bounds(geometry_section *out_geometry_section, geometry_section_info const *geometry_section_info) const
{
	for (long part_index = 0; part_index < out_geometry_section->parts.count; part_index++)
	{
		geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&out_geometry_section->parts, part_index, geometry_part);

		for (long subpart_index = 0; subpart_index < part->subpart_count; subpart_index++)
		{
			geometry_subpart *subpart = TAG_BLOCK_GET_ELEMENT(&out_geometry_section->subparts, part->first_subpart_index + subpart_index, geometry_subpart);
			real_point3d centroid;

			set_real_point3d(&centroid, 0.0f, 0.0f, 0.0f);

			word const *strip_indices = TAG_BLOCK_GET_ELEMENT(&out_geometry_section->indices, subpart->indices_start_index, word);
			geometry_vertex const *first_vertex = TAG_BLOCK_GET_ELEMENT(&out_geometry_section->raw_vertices, strip_indices[0], geometry_vertex);
			long node_index = first_vertex->point.node_indices_NEW[0];
			long vertex_count = 0;

			for (long strip_index = 0; strip_index < subpart->indices_length; strip_index++)
			{
				word vertex_index = strip_indices[strip_index];
				geometry_vertex const *vertex = TAG_BLOCK_GET_ELEMENT(&out_geometry_section->raw_vertices, vertex_index, geometry_vertex);

				match_assert(THIS_FILE, 76, vertex->point.node_indices_NEW[0]== node_index);

				centroid.x += vertex->point.position.x;
				centroid.y += vertex->point.position.y;
				centroid.z += vertex->point.position.z;
				vertex_count++;
			}

			if (vertex_count > 0)
			{
				centroid.x /= (real)vertex_count;
				centroid.y /= (real)vertex_count;
				centroid.z /= (real)vertex_count;
			}

			real maximum_distance_squared = k_minimum_visibility_radius_squared;

			for (long strip_index = 0; strip_index < subpart->indices_length; strip_index++)
			{
				word vertex_index = strip_indices[strip_index];
				geometry_vertex const *vertex = TAG_BLOCK_GET_ELEMENT(&out_geometry_section->raw_vertices, vertex_index, geometry_vertex);
				real distance_squared = distance_squared3d(&vertex->point.position, &centroid);

				if (distance_squared > maximum_distance_squared)
				{
					maximum_distance_squared = distance_squared;
				}
			}

			real radius = sqrtf(maximum_distance_squared);
			long visibility_bounds_index = tool_tag_block_add_element(THIS_FILE, 102, &out_geometry_section->visibility_bounds);

			if (visibility_bounds_index != NONE)
			{
				subpart->visibility_bounds_index = (word)visibility_bounds_index;

				geometry_visibility *visibility_bounds = TAG_BLOCK_GET_ELEMENT(&out_geometry_section->visibility_bounds, visibility_bounds_index, geometry_visibility);

				visibility_bounds->position = centroid;
				visibility_bounds->radius = radius;
				visibility_bounds->node_index = (byte)node_index;
			}
		}
	}
}

void render_geometry::write_to_geometry_section(long section_index, geometry_section_info *out_geometry_section_info, geometry_section *out_geometry_section, long geometry_compression_flags, long visibility_type) const
{
	render_section const *r_section = sections.get_element(section_index);

	match_assert(THIS_FILE, 126, out_geometry_section_info);
	match_assert(THIS_FILE, 127, out_geometry_section);

	tag_set_word(&out_geometry_section_info->geometry_classification_OLD, r_section->geometry_classification, NUMBER_OF_GEOMETRY_CLASSIFICATIONS);
	tag_set_word(&out_geometry_section_info->geometry_compression_flags, geometry_compression_flags, FLAG(NUMBER_OF_GEOMETRY_COMPRESSION_FLAGS));

	if (has_shadow_manifolds)
	{
		geometry_compression_info *out_compression_info = NULL;
		long local_compression_mask;

		tool_tag_block_resize(THIS_FILE, 138, &out_geometry_section_info->compression_info, 1);
		out_compression_info = TAG_BLOCK_GET_ELEMENT(&out_geometry_section_info->compression_info, 0, geometry_compression_info);
		write_to_geometry_compression_info(out_compression_info, &local_compression_mask);
	}

	tag_set_word(&out_geometry_section_info->total_vertex_count, r_section->vertices.count, MAXIMUM_VERTICES_PER_GEOMETRY_SECTION + 1);
	tag_set_word(&out_geometry_section_info->total_triangle_count, r_section->triangles.count, MAXIMUM_TRIANGLES_PER_GEOMETRY_SECTION + 1);
	tag_set_word(&out_geometry_section_info->total_part_count, r_section->parts.count, MAXIMUM_PARTS_PER_GEOMETRY_SECTION);
	tag_set_word(&out_geometry_section_info->shadow_casting_triangle_count, r_section->shadow_casting_triangle_count, r_section->triangles.count + 1);
	tag_set_word(&out_geometry_section_info->shadow_casting_rigid_triangle_count, r_section->shadow_casting_rigid_triangle_count, r_section->triangles.count + 1);
	tag_set_word(&out_geometry_section_info->shadow_casting_part_count, r_section->shadow_casting_part_count, r_section->parts.count + 1);
	tag_set_word(&out_geometry_section_info->opaque_point_count, has_points ? r_section->opaque_point_count : 0, r_section->opaque_vertex_count + 1);
	tag_set_word(&out_geometry_section_info->opaque_vertex_count, r_section->opaque_vertex_count, r_section->vertices.count + 1);
	tag_set_word(&out_geometry_section_info->opaque_part_count, r_section->opaque_part_count, r_section->parts.count + 1);
	tag_set_char(&out_geometry_section_info->opaque_maximum_nodes_per_vertex, r_section->opaque_max_nodes_per_vertex == NONE ? 0 : r_section->opaque_max_nodes_per_vertex, MAXIMUM_NODE_INDICES_PER_RENDER_VERTEX + 1);
	tag_set_char(&out_geometry_section_info->transparent_maximum_nodes_per_vertex, r_section->transparent_max_nodes_per_vertex == NONE ? 0 : r_section->transparent_max_nodes_per_vertex, MAXIMUM_NODE_INDICES_PER_RENDER_VERTEX + 1);
	tag_set_byte(&out_geometry_section_info->hardware_node_count, r_section->hardware_node_count == NONE ? 0 : r_section->hardware_node_count, MAXIMUM_NODES_PER_RENDER_SECTION + 1);

	connected_section const *c_section = geometry->sections.get_element(section_index);

	tool_tag_block_resize(THIS_FILE, 162, &out_geometry_section->raw_vertices, r_section->vertices.count);

	for (long vertex_index = 0; vertex_index < r_section->vertices.count; vertex_index++)
	{
		render_vertex const *r_vertex = r_section->vertices.get_element(vertex_index);
		geometry_vertex *out_vertex = TAG_BLOCK_GET_ELEMENT(&out_geometry_section->raw_vertices, vertex_index, geometry_vertex);

		write_to_geometry_point(&out_vertex->point, section_index, vertex_index, true);

		out_vertex->texcoord = r_vertex->texcoords[0];
		out_vertex->normal = r_vertex->normal;
		out_vertex->binormal = r_vertex->tangent_spaces[0].binormal;
		out_vertex->tangent = r_vertex->tangent_spaces[0].tangent;
		out_vertex->secondary_texcoord = r_vertex->texcoords[1];
	}

	word *out_indices = NULL;

	tool_tag_block_resize(THIS_FILE, 184, &out_geometry_section->indices, r_section->indices.count);
	out_indices = (word *)tag_block_get_address(&out_geometry_section->indices);

	for (long index = 0; index < r_section->indices.count; index++)
	{
		long vertex_index = r_section->indices.element(index);

		tag_set_word(&out_indices[index], vertex_index, r_section->vertices.count);
	}

	long part_index;
	long first_subpart_index = 0;

	tool_tag_block_resize(THIS_FILE, 200, &out_geometry_section->parts, r_section->parts.count);

	for (part_index = 0; part_index < r_section->parts.count; part_index++)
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

		if (TEST_FLAG(c_material->flags, _connected_material_dislikes_photons_bit))
		{
			SET_FLAG(flags, _geometry_part_dislikes_photons_bit, true);
		}

		if (TEST_FLAG(c_material->flags, _connected_material_ignored_by_lightmapper_bit))
		{
			SET_FLAG(flags, _geometry_part_ignored_by_lightmapper_bit, true);
		}

		SET_FLAG(flags, _geometry_part_override_triangle_list_bit, !geometry_is_stripified);
		SET_FLAG(flags, _geometry_part_new_part_types_bit, true);

		tag_set_word(&g_part->type, r_part->geometry_part_type, NUMBER_OF_GEOMETRY_PART_TYPES);
		tag_set_word(&g_part->flags, flags, FLAG(NUMBER_OF_GEOMETRY_PART_FLAGS));
		tag_set_short(&g_part->material_index, material_index, has_auxillary_override_render_materials ? auxillary_override_render_materials->count : materials.count);
		tag_set_word(&g_part->indices_start_index, r_part->section_start_index, r_section->indices.count);
		tag_set_word(&g_part->indices_length, r_part->indices_length, r_section->indices.count - r_part->section_start_index + 1);
		tag_set_byte((byte *)&g_part->maximum_nodes_per_vertex, r_part->vertex_info.max_nodes_per_vertex == NONE ? 0 : r_part->vertex_info.max_nodes_per_vertex, MAXIMUM_NODE_INDICES_PER_RENDER_VERTEX + 1);

		tag_set_char(&g_part->contributing_compound_node_count, r_part->contributing_compound_node_count == NONE ? 0 : MIN(r_part->contributing_compound_node_count, CHAR_MAX), CHAR_MAX + 1);
		g_part->subpart_count = (short)r_part->subparts.count;
		g_part->bounds = r_part->bounds;
		g_part->first_subpart_index = (short)first_subpart_index;
		first_subpart_index += r_part->subparts.count;

		/* the subparts of all parts, again for every part */
		long local_total_subpart_count = 0;

		for (long subpart_part_index = 0; subpart_part_index < r_section->parts.count; subpart_part_index++)
		{
			local_total_subpart_count += r_section->parts.get_element(subpart_part_index)->subparts.count;
		}

		tool_tag_block_resize(THIS_FILE, 251, &out_geometry_section->subparts, local_total_subpart_count);
		out_geometry_section_info->total_subpart_count = (word)local_total_subpart_count;

		local_total_subpart_count = 0;
		for (long subpart_part_index = 0; subpart_part_index < out_geometry_section->parts.count; subpart_part_index++)
		{
			render_part const *r_subpart_part = r_section->parts.get_element(subpart_part_index);

			for (long subpart_index = 0; subpart_index < r_subpart_part->subparts.count; subpart_index++)
			{
				render_subpart const *r_subpart = r_subpart_part->subparts.get_element(subpart_index);
				geometry_subpart *out_subpart = TAG_BLOCK_GET_ELEMENT(&out_geometry_section->subparts, local_total_subpart_count, geometry_subpart);

				out_subpart->indices_start_index = (word)r_subpart->section_start_index;
				out_subpart->indices_length = (word)r_subpart->indices_length;
				out_subpart->part_index = (word)subpart_part_index;
				out_subpart->visibility_bounds_index = (word)NONE;
				local_total_subpart_count++;
			}
		}

		tool_tag_block_resize(THIS_FILE, 273, &out_geometry_section->mopp_reorder_table, 0);
		tool_tag_data_resize(THIS_FILE, 274, &out_geometry_section->visibility_mopp_code, 0);

		g_part->position.x = (r_part->bounds.x0 + r_part->bounds.x1) / 2.0f;
		g_part->position.y = (r_part->bounds.y0 + r_part->bounds.y1) / 2.0f;
		g_part->position.z = (r_part->bounds.z0 + r_part->bounds.z1) / 2.0f;

		if (has_skinning)
		{
			match_vassert(THIS_FILE, 287, NUMBEROF(r_part->centroid_node_indices)==NUMBEROF(g_part->node_indices), "NUMBEROF(r_part->centroid_node_indices)==NUMBEROF(g_part->centroid.node_indices)");

			for (long node_num = 0; node_num < NUMBEROF(g_part->node_indices); node_num++)
			{
				long node_index = r_part->centroid_node_indices[node_num] == NONE ? 0 : r_part->centroid_node_indices[node_num];

				tag_set_byte(&g_part->node_indices[node_num], node_index, geometry->nodes.count);

				if (node_num < NUMBEROF(g_part->node_weights))
				{
					match_assert(THIS_FILE, 297, node_num >= 0 && node_num < 3);
					g_part->node_weights[node_num] = r_part->centroid_node_weights[node_num];
				}
			}
		}
	}

	if (out_geometry_section->subparts.count > 0 || out_geometry_section->parts.count > 0)
	{
		if (visibility_type == _render_geometry_visibility_mopp)
		{
			match_assert(THIS_FILE, 313, out_geometry_section_info->geometry_classification_OLD==_geometry_classification_rigid || out_geometry_section_info->geometry_classification_OLD==_geometry_classification_world);
			geometry_section_build_visibility_mopp(out_geometry_section, out_geometry_section_info);
		}
		else if (visibility_type == _render_geometry_visibility_bounds)
		{
			build_visibility_bounds(out_geometry_section, out_geometry_section_info);
		}
	}
}

void render_geometry::write_to_geometry_point_data(long section_index, geometry_point_data *out_geometry_point_data) const
{
	match_assert(THIS_FILE, 331, out_geometry_point_data);
	match_assert(THIS_FILE, 332, has_points && has_skinning);

	/* never done, also in the original */
	if (false)
	{
		render_section const *r_section = sections.get_element(section_index);
		render_section_group const *r_section_group = section_groups.get_element(r_section->section_group_index);

		tool_tag_block_resize(THIS_FILE, 344, &out_geometry_point_data->raw_points, r_section->opaque_point_count);
		for (long point_index = 0; point_index < r_section->opaque_point_count; point_index++)
		{
			render_point const *r_point = r_section->points.get_element(point_index);
			long vertex_index = r_point->vertex_indices.element(0);
			geometry_point *out_point = TAG_BLOCK_GET_ELEMENT(&out_geometry_point_data->raw_points, point_index, geometry_point);

			write_to_geometry_point(out_point, section_index, vertex_index, false);
		}

		tool_tag_block_resize(THIS_FILE, 360, &out_geometry_point_data->rigid_point_groups, r_section->rigid_point_groups.count);
		for (long group_index = 0; group_index < r_section->rigid_point_groups.count; group_index++)
		{
			render_rigid_point_group const *r_rigid_point_group = r_section->rigid_point_groups.get_element(group_index);
			geometry_rigid_point_group *out_group = TAG_BLOCK_GET_ELEMENT(&out_geometry_point_data->rigid_point_groups, group_index, geometry_rigid_point_group);

			if (optimizations.sort_points_by_node && has_skinning)
			{
				match_assert(THIS_FILE, 369, r_rigid_point_group->max_nodes_per_point>=1);
				match_assert(THIS_FILE, 370, r_rigid_point_group->max_nodes_per_point>=2 || r_rigid_point_group->rigid_node_index!=NONE);
			}

			if (r_rigid_point_group->rigid_node_index == NONE)
			{
				out_group->rigid_node_index = (byte)NONE;
			}
			else if (has_skinning)
			{
				tag_set_byte(&out_group->rigid_node_index, r_rigid_point_group->rigid_node_index, geometry->nodes.count + r_section_group->compound_nodes.count);
			}
			else
			{
				match_assert(THIS_FILE, 383, r_rigid_point_group->rigid_node_index==0);
				out_group->rigid_node_index = 0;
			}

			tag_set_word(&out_group->point_count, r_rigid_point_group->point_count, r_section->opaque_point_count - r_rigid_point_group->first_point_index + 1);
			tag_set_byte(&out_group->nodes_per_point, r_rigid_point_group->max_nodes_per_point, MAXIMUM_NODE_INDICES_PER_RENDER_VERTEX + 1);
		}

		tool_tag_block_resize(THIS_FILE, 396, &out_geometry_point_data->vertex_point_indices, r_section->opaque_vertex_count);
		for (long vertex_index = 0; vertex_index < r_section->opaque_vertex_count; vertex_index++)
		{
			render_vertex const *r_vertex = r_section->vertices.get_element(vertex_index);
			word *out_point_index = TAG_BLOCK_GET_ELEMENT(&out_geometry_point_data->vertex_point_indices, vertex_index, word);

			tag_set_word(out_point_index, r_vertex->section_point_index, r_section->points.count);
		}
	}
}

void render_geometry::write_to_geometry_point(geometry_point *point, long section_index, long vertex_index, bool use_node_map) const
{
	render_section const *r_section = sections.get_element(section_index);
	render_vertex const *r_vertex = r_section->vertices.get_element(vertex_index);

	point->position = r_vertex->position;

	if (has_skinning)
	{
		connected_section const *c_section = geometry->sections.get_element(section_index);
		render_region const *r_region = regions.get_element(c_section->region_index);
		render_section_group const *r_section_group = section_groups.get_element(r_section->section_group_index);

		match_assert(THIS_FILE, 428, NUMBEROF(point->node_indices_OLD)==NUMBEROF(r_vertex->node_indices));
		match_assert(THIS_FILE, 429, NUMBEROF(point->node_indices_NEW)==NUMBEROF(r_vertex->node_indices));

		if (r_vertex->compound_node_index != NONE)
		{
			long node_index = geometry->nodes.count + r_vertex->compound_node_index;
			long node_count = geometry->nodes.count + r_section_group->compound_nodes.count;

			if (r_section->inverse_node_map.count > 0 && use_node_map)
			{
				node_index = r_section->node_map.element(node_index);
				node_count = r_section->inverse_node_map.count;
			}

			tag_set_long(&point->adjusted_compound_node_index, node_index, node_count, false);
		}
		else
		{
			point->adjusted_compound_node_index = NONE;
		}

		for (long influence_index = 0; influence_index < NUMBEROF(point->node_indices_NEW); influence_index++)
		{
			long node_index = r_vertex->node_indices[influence_index];
			long node_count = geometry->nodes.count;

			if (node_index != NONE && r_section->inverse_node_map.count > 0 && use_node_map)
			{
				node_index = r_section->node_map.element(node_index);
				node_count = r_section->inverse_node_map.count;
			}

			tag_set_long(&point->node_indices_NEW[influence_index], node_index, node_count, true);

			if (influence_index < NUMBEROF(point->node_weights))
			{
				point->node_weights[influence_index] = r_vertex->node_weights[influence_index];
			}
		}
	}

	point->use_new_node_indices = true;
}

void render_geometry::write_to_geometry_isq_info(long section_index, geometry_isq_info *out_isq_info) const
{
	render_section const *r_section = sections.get_element(section_index);

	match_assert(THIS_FILE, 487, out_isq_info);

	tool_tag_block_resize(THIS_FILE, 489, &out_isq_info->raw_planes, 0);
	tool_tag_block_resize(THIS_FILE, 490, &out_isq_info->rigid_plane_groups, 0);
	tool_tag_block_resize(THIS_FILE, 491, &out_isq_info->explicit_edges, 0);
}

void render_geometry::write_to_instanced_geometry_definition(geometry_section *out_geometry_section, structure_instanced_geometry_definition *definition, array_template<structure_builder_cluster> *clusters) const
{
	long geometry_compression_flags = 0;

	for (long section_index = 0; section_index < sections.count; section_index++)
	{
		render_section const *r_section = sections.get_element(section_index);
		connected_section const *c_section = geometry->sections.get_element(section_index);
		structure_builder_cluster const *builder_cluster = clusters->get_element(section_index);

		write_to_geometry_section(section_index, &definition->section_info, out_geometry_section, geometry_compression_flags, _render_geometry_visibility_mopp);
	}
}
