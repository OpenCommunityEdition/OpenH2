/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/geometry_cache.h"
#ifdef TAG_BUILD
#include "decorators/decorator_definitions.h"
#endif
#include "decorators/decoratorutils.h"
#include "game/game_globals.h"
#include "geometry/geometry_definitions_new.h"
#include "math/color_math.h"
#include "math/convex_hulls.h"
#include "math/real_math.h"
#include "objects/object_lights.h"
#include "physics/havok_utilities.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/rasterizer_widgets.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_lightmap_definitions.h"
#include "structures/structures.h"
#include "tag_files/tag_groups.h"

#include <hkbase/hkBase.h>
#include <hkcollide2/hkCollide2.h>
#include <hkcollide2/algorithms/mopp/code/hkMoppCode.h>
#include <hkcollide2/algorithms/mopp/machine/hkMoppMachine.h>
#include <hkmath2/basetypes/hkSphere.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\decorators\\decoratorutils.cpp"

enum
{
	/* a triangle that is cut by a quad has up to seven corners */
	k_maximum_clipped_triangle_points = 7,
	k_maximum_clipped_triangle_vertices = 3 * k_maximum_clipped_triangle_points
};

/* ---------- prototypes */

long get_triangle_lightmap_colors(geometry_section *section, word const *indices, real_rgb_color *colors, long owner_index, bool instanced);
void clip_triangle(s_decorator_decal_vertex const *triangle, s_decorator_decal_projection const *projection, s_decorator_decal_vertex *vertices, long *vertex_count);
long project_onto_subpart(geometry_section *section, long owner_index, bool instanced, long subpart_index, s_decorator_decal_vertex *vertices, long *vertex_count, s_decorator_decal_projection const *projection);
long project_onto_hits(s_decorator_decal_vertex *vertices, long *vertex_count, geometry_section *section, long owner_index, bool instanced, hkArray<hkShapeKey> const *hits_pointer, bool ranges, s_decorator_decal_projection const *projection);
void debug_draw_decal(long object_index, long widget_index);
long triangle_outside_of_decal_projection(real_point3d const *points, s_decorator_decal_projection const *projection);

/* ---------- globals */

static struct
{
	s_decorator_decal_projection projection;
	s_decorator_decal_vertex *vertices;
	long vertex_count;
	long maximum_vertex_count;
} g_debug;

#ifdef TAG_BUILD

enum
{
	k_kilo = 1024
};

GLOBAL_TAG_BLOCK(decorator_placement_block, 32*k_kilo, sizeof(s_decorator_placement), NULL, NULL, NULL)
{
	{ _field_long_integer, "internal data 1" },
	{ _field_long_integer, "compressed position" },
	{ _field_rgb_color, "tint color" },
	{ _field_rgb_color, "lightmap color" },
	{ _field_long_integer, "compressed light direction" },
	{ _field_long_integer, "compressed light 2 direction" },
	FIELD_TERMINATOR
};

#endif // TAG_BUILD

/* ---------- public code */

/* hits: the indices of the subparts, or with ranges the first and the last reorder element of each range. */
long project_onto_hits(
	s_decorator_decal_vertex *vertices,
	long *vertex_count,
	geometry_section *section,
	long owner_index,
	bool instanced,
	hkArray<hkShapeKey> const *hits_pointer,
	bool ranges,
	s_decorator_decal_projection const *projection)
{
	hkArray<hkShapeKey> const &hits = *hits_pointer;
	long result = _decorator_decal_result_success;

	for (long key_count = 0; key_count < hits.getSize(); key_count++)
	{
		if (!ranges)
		{
			word subpart_index = (word)hits[key_count];

			result = project_onto_subpart(section, owner_index, instanced, subpart_index, vertices, vertex_count, projection);
		}
		else
		{
			match_assert(THIS_FILE, 195, key_count+1<hits.getSize());

			word start_index = *geometry_section_get_mopp_subpart_reorder_element(section, (word)hits[key_count]);
			word end_index = *geometry_section_get_mopp_subpart_reorder_element(section, (word)hits[key_count + 1]);

			match_assert(THIS_FILE, 198, start_index<=end_index);

			for (long index = start_index; index <= end_index; index++)
			{
				word subpart_index = *geometry_section_get_mopp_subpart_order_element(section, (short)index);

				result = project_onto_subpart(section, owner_index, instanced, subpart_index, vertices, vertex_count, projection);
			}

			key_count++;
		}
	}

	return result;
}

long decorator_decal_build_vertices(
	s_decorator_decal_vertex *vertices,
	long *vertex_count,
	s_decorator_decal_projection const *projection)
{
	long result = _decorator_decal_result_success;
	real radius;
	short cluster_index;

	g_debug.maximum_vertex_count = *vertex_count;
	*vertex_count = 0;

	radius = square_root(projection->extents.i * projection->extents.i + projection->extents.j * projection->extents.j + projection->extents.k * projection->extents.k);
	cluster_index = (short)scenario_cluster_index_from_leaf_index(scenario_leaf_index_from_point(&projection->transform.position));

	if (cluster_index != NONE)
	{
		short cluster_indices[MAXIMUM_CLUSTERS_PER_STRUCTURE];
		long cluster_count = structure_clusters_in_sphere(cluster_index, &projection->transform.position, radius, MAXIMUM_CLUSTERS_PER_STRUCTURE, cluster_indices, NULL);

		if (cluster_count == 0)
		{
			*vertex_count = 0;
			return _decorator_decal_result_success;
		}

		hkTransform obb_to_world;
		hkVector4 extents;

		hkTransform_from_matrix4x3(&obb_to_world, &projection->transform);
		hkVector4_from_real_vector3d(&extents, &projection->extents);

		hkArray<hkShapeKey> hits;

		for (long index = 0; index < cluster_count; index++)
		{
			long intersected_cluster_index = cluster_indices[index];
			structure_cluster *cluster_definition = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->clusters, intersected_cluster_index, structure_cluster);

			if (geometry_cache_block_load(&cluster_definition->block_info))
			{
				geometry_section *section = TAG_BLOCK_GET_ELEMENT(&cluster_definition->cluster_data, 0, geometry_section);

				if (geometry_section_has_subpart_mopp(section))
				{
					hkMoppCode *mopp_code = mopp_code_data_get_mopp_code(&section->visibility_mopp_code, 0);

					hits.clear();
					hkMoppObbVirtualMachine_queryObb(mopp_code, obb_to_world, extents, 0.0f, &hits);
					result = project_onto_hits(vertices, vertex_count, section, intersected_cluster_index, false, &hits, false, projection);
					if (result != _decorator_decal_result_success)
					{
						return result;
					}
				}

				structure_bsp *structure = global_structure_bsp_get();

				for (long instance = 0; instance < cluster_definition->instanced_geometry_indices.count; instance++)
				{
					short instance_index = *TAG_BLOCK_GET_ELEMENT(&cluster_definition->instanced_geometry_indices, instance, short);
					structure_instanced_geometry_instance *geometry_instance = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_instances, instance_index, structure_instanced_geometry_instance);
					structure_instanced_geometry_definition *definition = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_definitions, geometry_instance->definition_block_index, structure_instanced_geometry_definition);

					section = TAG_BLOCK_GET_ELEMENT(&definition->render_data, 0, geometry_section);

					if (geometry_section_has_subpart_mopp(section))
					{
						hkMoppCode *mopp_code = mopp_code_data_get_mopp_code(&section->visibility_mopp_code, 0);
						real_matrix4x3 temp;

						matrix4x3_inverse(&geometry_instance->world_transform, &temp);
						matrix4x3_multiply(&temp, &projection->transform, &temp);
						hkTransform_from_matrix4x3(&obb_to_world, &temp);

						hits.clear();
						hkMoppObbVirtualMachine_queryObb(mopp_code, obb_to_world, extents, 0.0f, &hits);
						result = project_onto_hits(vertices, vertex_count, section, instance_index, true, &hits, false, projection);
						if (result != _decorator_decal_result_success)
						{
							return result;
						}
					}
				}
			}
			else
			{
				result = _decorator_decal_result_not_loaded;
			}
		}

		g_debug.vertices = vertices;
		g_debug.vertex_count = *vertex_count;
		g_debug.projection = *projection;
	}

	return result;
}

void decorator_decal_debug_render(void)
{
	real_rectangle3d bounds;
	real_argb_color color;
	real_point3d center;

	color.alpha = 1.0f;
	color.red = 1.0f;
	color.green = 0.6f;
	color.blue = 0.0f;
	bounds.x0 = -g_debug.projection.extents.i;
	bounds.x1 = g_debug.projection.extents.i;
	bounds.y0 = -g_debug.projection.extents.j;
	bounds.y1 = g_debug.projection.extents.j;
	bounds.z0 = -g_debug.projection.extents.k;
	bounds.z1 = g_debug.projection.extents.k;
	render_debug_box_outline_oriented(false, &bounds, &g_debug.projection.transform, &color);

	center.x = center.y = center.z = 0.0f;

	for (long vertex_index = 0; vertex_index < g_debug.vertex_count; vertex_index += 3)
	{
		real_point3d position[3];
		real_argb_color local_color;

		position[0] = g_debug.vertices[vertex_index].position;
		position[1] = g_debug.vertices[vertex_index + 1].position;
		position[2] = g_debug.vertices[vertex_index + 2].position;

		local_color.alpha = 1.0f;
		local_color.red = 1.0f;
		local_color.green = 0.6f;
		local_color.blue = 0.0f;
		render_debug_triangle_outline(false, &position[0], &position[1], &position[2], &local_color);
	}

	rasterizer_widget_submit(NONE, NONE, &center, debug_draw_decal, "test decal");
}

/* ---------- private code */

long get_triangle_lightmap_colors(
	geometry_section *section,
	word const *indices,
	real_rgb_color *colors,
	long owner_index,
	bool instanced)
{
	real_point2d uvs[3];
	long result;

	if (rasterizer_lightmaps_available())
	{
		long vertex_buffer_index = 3;

		if (vertex_buffer_index < section->vertex_buffers.count)
		{
			rasterizer_vertex_buffer *vertex_buffer;
			bool compressed = false;

			for (; vertex_buffer_index < section->vertex_buffers.count; vertex_buffer_index++)
			{
				vertex_buffer = TAG_BLOCK_GET_ELEMENT(&section->vertex_buffers, vertex_buffer_index, rasterizer_vertex_buffer);

				if (vertex_buffer->type == _rasterizer_vertex_declaration_secondary_texcoord)
				{
					compressed = false;
					break;
				}
				else if (vertex_buffer->type == _rasterizer_vertex_declaration_secondary_texcoord_compressed)
				{
					compressed = true;
					break;
				}
			}

			if (!compressed)
			{
				real_point2d const *vertex_texcoords = (real_point2d const *)vertex_buffer->base_address;

				uvs[0] = vertex_texcoords[indices[0]];
				uvs[1] = vertex_texcoords[indices[1]];
				uvs[2] = vertex_texcoords[indices[2]];
			}
			else
			{
				uvs[0].x = uncompress_int16_to_real(((word const *)vertex_buffer->base_address)[2 * indices[0]]);
				uvs[0].y = uncompress_int16_to_real(((word const *)vertex_buffer->base_address)[2 * indices[0] + 1]);
				uvs[1].x = uncompress_int16_to_real(((word const *)vertex_buffer->base_address)[2 * indices[1]]);
				uvs[1].y = uncompress_int16_to_real(((word const *)vertex_buffer->base_address)[2 * indices[1] + 1]);
				uvs[2].x = uncompress_int16_to_real(((word const *)vertex_buffer->base_address)[2 * indices[2]]);
				uvs[2].y = uncompress_int16_to_real(((word const *)vertex_buffer->base_address)[2 * indices[2] + 1]);
			}
		}

		structure_lightmap *lightmap = global_structure_lightmap_get();
		structure_lightmap_group *lightmap_group = TAG_BLOCK_GET_ELEMENT(&lightmap->groups, 0, structure_lightmap_group);
		lightmap_geometry_render_info const *lightmap_info;

		if (!instanced)
		{
			lightmap_info = TAG_BLOCK_GET_ELEMENT(&lightmap_group->cluster_render_infos, owner_index, lightmap_geometry_render_info);
		}
		else
		{
			lightmap_info = TAG_BLOCK_GET_ELEMENT(&lightmap_group->instance_render_infos, owner_index, lightmap_geometry_render_info);
		}

		long palette_index = lightmap_info->palette_index;
		long bitmap_index = lightmap_info->bitmap_index;

		result = sample_lightmap_color(0, bitmap_index, palette_index, uvs[0].x, uvs[0].y, &colors[0], NULL);
		if (result == _distant_lighting_result_success)
		{
			sample_lightmap_color(1, bitmap_index, palette_index, uvs[1].x, uvs[1].y, &colors[1], NULL);
			sample_lightmap_color(2, bitmap_index, palette_index, uvs[2].x, uvs[2].y, &colors[2], NULL);
		}
	}
	else
	{
		colors[0].red = 1.0f;
		colors[1].red = 1.0f;
		colors[2].red = 1.0f;
		colors[0].green = 1.0f;
		colors[1].green = 1.0f;
		colors[2].green = 1.0f;
		colors[0].blue = 1.0f;
		colors[1].blue = 1.0f;
		colors[2].blue = 1.0f;

		result = _distant_lighting_result_success;
	}

	return result;
}

void debug_draw_decal(
	long object_index,
	long widget_index)
{
	rasterizer_widget_begin(1, 4, 3);

	s_game_globals *game_globals = scenario_get_game_globals();
	s_game_globals_rasterizer_data *rasterizer_game_globals = game_globals->rasterizer_data.count != 0 ?
		TAG_BLOCK_GET_ELEMENT(&game_globals->rasterizer_data, 0, s_game_globals_rasterizer_data) : NULL;
	real_argb_color color;

	rasterizer_widget_set_texture(0, rasterizer_game_globals->glow.index, 0, 1);

	color.alpha = 0.0f;
	color.green = 1.0f;
	color.blue = 1.0f;
	color.red = 1.0f;
	rasterizer_widget_set_texture_border_color(0, real_argb_color_to_pixel32(&color));

	for (long vertex_index = 0; vertex_index < g_debug.vertex_count; vertex_index += 3)
	{
		real_point3d position[3];
		real_vector2d uv[3];
		pixel32 vert_color[3];

		position[0] = g_debug.vertices[vertex_index].position;
		position[1] = g_debug.vertices[vertex_index + 1].position;
		position[2] = g_debug.vertices[vertex_index + 2].position;
		uv[0].i = g_debug.vertices[vertex_index].texcoord.x;
		uv[0].j = g_debug.vertices[vertex_index].texcoord.y;
		uv[1].i = g_debug.vertices[vertex_index + 1].texcoord.x;
		uv[1].j = g_debug.vertices[vertex_index + 1].texcoord.y;
		uv[2].i = g_debug.vertices[vertex_index + 2].texcoord.x;
		uv[2].j = g_debug.vertices[vertex_index + 2].texcoord.y;
		vert_color[0] = real_rgb_color_to_pixel32(&g_debug.vertices[vertex_index].color);
		vert_color[1] = real_rgb_color_to_pixel32(&g_debug.vertices[vertex_index + 1].color);
		vert_color[2] = real_rgb_color_to_pixel32(&g_debug.vertices[vertex_index + 2].color);
		rasterizer_widget_draw_triangle(position, uv, NULL, vert_color);
	}

	rasterizer_widget_end();
}

/* points: in the space of the box */
long triangle_outside_of_decal_projection(
	real_point3d const *points,
	s_decorator_decal_projection const *projection)
{
	return !triangle_intersects_box(&projection->transform.position, &projection->extents, points);
}

static __forceinline real interpolate_triangle_value(
	real value0,
	real value1,
	real value2,
	real s,
	real t)
{
	real result = (value1 - value0) * s + (value2 - value0) * t + value0;

	return result;
}

static inline real real_half(real x)
{
	return x * 0.5f;
}

static __forceinline void get_projected_texcoord(
	real_point3d const *point,
	s_decorator_decal_projection const *projection,
	real_point2d *texcoord)
{
	real_vector3d vector;

	vector_from_points3d(point, &projection->transform.position, &vector);
	texcoord->x = dot_product3d(&vector, &projection->transform.left) * (1.0f / projection->extents.j);
	texcoord->y = dot_product3d(&vector, &projection->transform.up) * (1.0f / projection->extents.k);
	texcoord->x = real_half(texcoord->x + 1.0f);
	texcoord->y = real_half(texcoord->y + 1.0f);
}

long project_onto_subpart(
	geometry_section *section,
	long owner_index,
	bool instanced,
	long subpart_index,
	s_decorator_decal_vertex *vertices,
	long *vertex_count,
	s_decorator_decal_projection const *projection)
{
	long result = _decorator_decal_result_success;
	geometry_subpart *subpart = TAG_BLOCK_GET_ELEMENT(&section->subparts, subpart_index, geometry_subpart);

	for (long index = subpart->indices_start_index; index < subpart->indices_start_index + subpart->indices_length; index += 3)
	{
		word const *indices = TAG_BLOCK_GET_ELEMENT(&section->indices, index, word);
		rasterizer_vertex_buffer *vb = TAG_BLOCK_GET_ELEMENT(&section->vertex_buffers, 0, rasterizer_vertex_buffer);
		real_point3d const *positions = (real_point3d const *)((byte *)vb->base_address + vb->default_vertex_offset_bytes);
		real_point3d triangle_positions[3];
		real_point3d triangle_positions_aabb[3];

		triangle_positions[0] = positions[indices[0]];
		triangle_positions[1] = positions[indices[1]];
		triangle_positions[2] = positions[indices[2]];

		if (instanced)
		{
			structure_bsp *structure = global_structure_bsp_get();
			structure_instanced_geometry_instance *geometry_instance = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_instances, owner_index, structure_instanced_geometry_instance);

			matrix4x3_transform_point(&geometry_instance->world_transform, &triangle_positions[0], &triangle_positions[0]);
			matrix4x3_transform_point(&geometry_instance->world_transform, &triangle_positions[1], &triangle_positions[1]);
			matrix4x3_transform_point(&geometry_instance->world_transform, &triangle_positions[2], &triangle_positions[2]);
		}

		matrix4x3_inverse_transform_point(&projection->transform, &triangle_positions[0], &triangle_positions_aabb[0]);
		matrix4x3_inverse_transform_point(&projection->transform, &triangle_positions[1], &triangle_positions_aabb[1]);
		matrix4x3_inverse_transform_point(&projection->transform, &triangle_positions[2], &triangle_positions_aabb[2]);

		if (!triangle_outside_of_decal_projection(triangle_positions_aabb, projection))
		{
			s_decorator_decal_vertex triangle_vertices[3];
			s_decorator_decal_vertex out_vertices[k_maximum_clipped_triangle_vertices];
			real_rgb_color colors[3];
			long num_of_vertices;
			long lighting_result;

			triangle_vertices[0].position = triangle_positions[0];
			triangle_vertices[1].position = triangle_positions[1];
			triangle_vertices[2].position = triangle_positions[2];
			get_projected_texcoord(&triangle_vertices[0].position, projection, &triangle_vertices[0].texcoord);
			get_projected_texcoord(&triangle_vertices[1].position, projection, &triangle_vertices[1].texcoord);
			get_projected_texcoord(&triangle_vertices[2].position, projection, &triangle_vertices[2].texcoord);

			lighting_result = get_triangle_lightmap_colors(section, indices, colors, owner_index, instanced);
			if (lighting_result == _distant_lighting_result_success)
			{
				result = _decorator_decal_result_success;
			}
			else if (lighting_result == _distant_lighting_result_failure)
			{
				result = _decorator_decal_result_no_lighting;
			}

			triangle_vertices[0].color = colors[0];
			triangle_vertices[1].color = colors[1];
			triangle_vertices[2].color = colors[2];

			num_of_vertices = 0;
			clip_triangle(triangle_vertices, projection, out_vertices, &num_of_vertices);
			match_assert(THIS_FILE, 425, num_of_vertices <= 21);

			if (*vertex_count + num_of_vertices <= g_debug.maximum_vertex_count)
			{
				csmemcpy(&vertices[*vertex_count], out_vertices, num_of_vertices * sizeof(s_decorator_decal_vertex));
				*vertex_count += num_of_vertices;
			}
		}
	}

	return result;
}

/* Cuts a triangle by the side of the box that the decal is projected from. */
void clip_triangle(
	s_decorator_decal_vertex const *triangle,
	s_decorator_decal_projection const *projection,
	s_decorator_decal_vertex *vertices,
	long *vertex_count)
{
	real_plane3d plane;

	plane3d_from_points(&plane, &triangle[0].position, &triangle[1].position, &triangle[2].position);

	if (!(-dot_product3d(&plane.n, &projection->transform.forward) < 0.35f))
	{
		real_point3d box_point[4];
		real_point2d triangle_2d[3];
		real_point2d box_2d[4];
		real_point2d intersect2d[k_maximum_clipped_triangle_points];
		real_point3d intersect3d[k_maximum_clipped_triangle_points];
		short axis;
		bool sign;
		short count;

		set_real_point3d(&box_point[0], 0.0f, projection->extents.j, projection->extents.k);
		set_real_point3d(&box_point[1], 0.0f, projection->extents.j, -projection->extents.k);
		set_real_point3d(&box_point[2], 0.0f, -projection->extents.j, -projection->extents.k);
		set_real_point3d(&box_point[3], 0.0f, -projection->extents.j, projection->extents.k);

		for (long corner_index = 0; corner_index < NUMBEROF(box_point); corner_index++)
		{
			real t;

			matrix4x3_transform_point(&projection->transform, &box_point[corner_index], &box_point[corner_index]);
			t = vector_intersect_plane3d(&box_point[corner_index], &projection->transform.forward, &plane);
			point_from_line3d(&box_point[corner_index], &projection->transform.forward, t, &box_point[corner_index]);
		}

		axis = projection_from_vector3d(&plane.n);
		sign = projection_sign_from_vector3d(&plane.n, axis);
		project_point3d(&triangle[0].position, axis, sign, &triangle_2d[0]);
		project_point3d(&triangle[1].position, axis, sign, &triangle_2d[1]);
		project_point3d(&triangle[2].position, axis, sign, &triangle_2d[2]);
		project_point3d(&box_point[0], axis, sign, &box_2d[0]);
		project_point3d(&box_point[1], axis, sign, &box_2d[1]);
		project_point3d(&box_point[2], axis, sign, &box_2d[2]);
		project_point3d(&box_point[3], axis, sign, &box_2d[3]);

		count = convex_hull2d_intersect(3, triangle_2d, 4, box_2d, k_maximum_clipped_triangle_points, intersect2d, 0.001f);
		if (count == 0)
		{
			*vertex_count = 0;
			return;
		}

		real_point3d center;
		short index;

		match_assert(THIS_FILE, 584, count>=0 && count <= 7);

		center.x = 0.0f;
		center.y = 0.0f;
		center.z = 0.0f;
		for (index = 0; index < count; index++)
		{
			project_point2d(&intersect2d[index], &plane, axis, sign, &intersect3d[index]);
			center.x += intersect3d[index].x;
			center.y += intersect3d[index].y;
			center.z += intersect3d[index].z;
		}

		long clipped_vertex_count = 3 * count;

		*vertex_count = clipped_vertex_count;
		scale_vector3d((real_vector3d *)&center, 1.0f / count, (real_vector3d *)&center);
		short vertex_index = 0;
		long vertices_size = *vertex_count * sizeof(s_decorator_decal_vertex);

		csmemset(vertices, 0, vertices_size);

		/* a fan around the center */
		for (index = 0; index < count; index++)
		{
			vertices[vertex_index].position = center;
			vertices[vertex_index + 1].position = intersect3d[index];
			if (index + 1 < count)
			{
				vertices[vertex_index + 2].position = intersect3d[index + 1];
			}
			else
			{
				vertices[vertex_index + 2].position = intersect3d[0];
			}
			vertex_index += 3;
		}

		for (index = 0; index < vertex_index; index++)
		{
			s_decorator_decal_vertex *vertex = &vertices[index];
			real s = 0.0f;
			real t = 0.0f;

			point_in_triangle3d(&vertex->position, &triangle[0].position, &triangle[1].position, &triangle[2].position, &s, &t);
			vertex->texcoord.x = interpolate_triangle_value(triangle[0].texcoord.x, triangle[1].texcoord.x, triangle[2].texcoord.x, s, t);
			vertex->texcoord.y = interpolate_triangle_value(triangle[0].texcoord.y, triangle[1].texcoord.y, triangle[2].texcoord.y, s, t);
			vertex->color.red = interpolate_triangle_value(triangle[0].color.red, triangle[1].color.red, triangle[2].color.red, s, t);
			vertex->color.green = interpolate_triangle_value(triangle[0].color.green, triangle[1].color.green, triangle[2].color.green, s, t);
			vertex->color.blue = interpolate_triangle_value(triangle[0].color.blue, triangle[1].color.blue, triangle[2].color.blue, s, t);
		}
	}
	else
	{
		*vertex_count = 0;
	}
}

