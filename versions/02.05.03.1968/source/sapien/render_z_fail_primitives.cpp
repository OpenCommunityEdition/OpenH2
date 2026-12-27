/* ---------- headers */

#include "stdafx.h"
#include "sapien/render_z_fail_primitives.h"

#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "game/game_globals.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_dynamic_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_dynavobgeom.h"
#include "render/old_render_debug.h"
#include "sapien/create_tool_cursor.h"
#include "sapien/editor.h"
#include "scenario/scenario.h"

/* ---------- constants */

enum
{
	NUMBER_OF_VERTICES_PER_TRIANGLE = 3,
	NUMBER_OF_VERTICES_PER_QUAD = 4,
	NUMBER_OF_VERTICES_PER_CUBE = 8,
	NUMBER_OF_FACES_PER_CUBE = 6
};

/* ---------- types */

struct dynamic_unlit_3d_texcoord_vertex
{
	real_point3d position;
	real_point3d texcoord;
	unsigned long color;
};

/* ---------- code */

void render_line_z_fail_transparent(real_point3d const &point0, real_point3d const &point1, real_argb_color const &color)
{
	real_argb_color z_fail_color = color;
	real_point3d triangle[NUMBER_OF_VERTICES_PER_TRIANGLE];
	real_point3d clipped_triangle[NUMBER_OF_VERTICES_PER_TRIANGLE + 1];
	real_plane3d near_clip_plane;

	z_fail_color.alpha *= 1.0f / 3.0f;

	near_clip_plane.d = -editor_render_camera.z_near;

	triangle[0] = point0;
	triangle[1] = point1;
	triangle[2] = editor_render_camera.position;

	set_real_vector3d(&near_clip_plane.n, 0.0f, 0.0f, 1.0f);
	matrix4x3_transform_plane(&editor_render_projection.view_to_world, &near_clip_plane, &near_clip_plane);

	if (valid_polygon3d(NUMBER_OF_VERTICES_PER_TRIANGLE, triangle))
	{
		short clipped_point_count = plane3d_clip_polygon(&near_clip_plane, false, 0.001f, NUMBER_OF_VERTICES_PER_TRIANGLE, triangle, NUMBER_OF_VERTICES_PER_TRIANGLE + 1, clipped_triangle);

		OLD_render_debug_polygon_edges(clipped_triangle, clipped_point_count, &z_fail_color);
		OLD_render_debug_line(true, &point0, &point1, &color);
	}
}

void render_quad_z_fail_transparent(bitmap_data *bitmap, real_point3d const &point0, real_point3d const &point1, real_point3d const &point2, real_point3d const &point3, real_argb_color const &color, real_argb_color const &line_color, unsigned long flags, long face)
{
	if (bitmap && bitmap->hardware_format)
	{
		s_game_globals *game_globals = scenario_get_game_globals();
		s_game_globals_rasterizer_data *rasterizer_data = game_globals->rasterizer_data.count ? TAG_BLOCK_GET_ELEMENT(&game_globals->rasterizer_data, 0, s_game_globals_rasterizer_data) : NULL;
		unsigned long geometry_flags = flags ? flags : NONE;
		long pass;

		for (pass = 0; pass < 2; pass++)
		{
			dynamic_unlit_3d_texcoord_vertex vertices[NUMBER_OF_VERTICES_PER_QUAD];
			real_point3d centroid = *global_origin3d;
			unsigned long pixel_color;
			long geometry_index;

			if (pass)
			{
				real_argb_color transparent_color = color;

				transparent_color.alpha *= 0.5f;
				pixel_color = real_argb_color_to_pixel32(&transparent_color);
			}
			else
			{
				pixel_color = real_argb_color_to_pixel32(&color);
			}

			vertices[0].position = point0;
			vertices[0].color = pixel_color;
			vertices[1].position = point1;
			vertices[1].color = pixel_color;
			vertices[2].position = point2;
			vertices[2].color = pixel_color;
			vertices[3].position = point3;
			vertices[3].color = pixel_color;

			add_vectors3d((real_vector3d const *)&point0, (real_vector3d const *)&point1, (real_vector3d *)&centroid);
			add_vectors3d((real_vector3d const *)&centroid, (real_vector3d const *)&point2, (real_vector3d *)&centroid);
			add_vectors3d((real_vector3d const *)&centroid, (real_vector3d const *)&point3, (real_vector3d *)&centroid);
			scale_vector3d((real_vector3d const *)&centroid, 0.25f, (real_vector3d *)&centroid);

			if (face != NONE)
			{
				long face_axes[NUMBER_OF_FACES_PER_CUBE][2] =
				{
					{ 1, 2 },
					{ 1, 2 },
					{ 0, 2 },
					{ 0, 2 },
					{ 0, 1 },
					{ 0, 1 }
				};
				long face_signs[NUMBER_OF_FACES_PER_CUBE][3] =
				{
					{ 1, 1, 1 },
					{ 1, -1, 1 },
					{ -1, 1, 1 },
					{ 1, 1, 1 },
					{ 1, 1, 1 },
					{ -1, 1, 1 }
				};
				long axis = face / 2;
				long u_axis = face_axes[face][0];
				long v_axis = face_axes[face][1];
				real depth = face_signs[face][axis] * ((face % 2) ? -1.01 : 1.01);

				vertices[0].texcoord.n[axis] = depth;
				vertices[0].texcoord.n[u_axis] = face_signs[face][u_axis];
				vertices[0].texcoord.n[v_axis] = face_signs[face][v_axis];
				vertices[1].texcoord.n[axis] = depth;
				vertices[1].texcoord.n[u_axis] = face_signs[face][u_axis];
				vertices[1].texcoord.n[v_axis] = -face_signs[face][v_axis];
				vertices[2].texcoord.n[axis] = depth;
				vertices[2].texcoord.n[u_axis] = -face_signs[face][u_axis];
				vertices[2].texcoord.n[v_axis] = -face_signs[face][v_axis];
				vertices[3].texcoord.n[axis] = depth;
				vertices[3].texcoord.n[u_axis] = -face_signs[face][u_axis];
				vertices[3].texcoord.n[v_axis] = face_signs[face][v_axis];
			}
			else
			{
				set_real_point3d(&vertices[0].texcoord, 1.0f, 1.0f, 0.0f);
				vertices[1].texcoord = *global_x_axis3d;
				vertices[2].texcoord = *global_origin3d;
				vertices[3].texcoord = *global_y_axis3d;
			}

			geometry_index = rasterizer_dynamic_geometry_new(_rasterizer_dynamic_geometry_type_temporary, _rasterizer_dynamic_geometry_usage_raw_primitives, _rasterizer_dynamic_geometry_primitive_type_quad_list, _rasterizer_vertex_declaration_dynamic_unlit_3d_texcoord, NUMBER_OF_VERTICES_PER_QUAD, rasterizer_dynamic_geometry_build_vertices_default, 0, NULL, vertices);
			rasterizer_dynamic_unlit_geometry_draw_in_the_worst_possible_way(bitmap, geometry_index, NUMBER_OF_VERTICES_PER_QUAD, &centroid, pass ^ geometry_flags);
		}
	}

	render_line_z_fail_transparent(point0, point1, line_color);
	render_line_z_fail_transparent(point1, point2, line_color);
	render_line_z_fail_transparent(point2, point3, line_color);
	render_line_z_fail_transparent(point3, point0, line_color);
}

void z_fail_transparent_marker_renderer::render_handle(real_point3d const &position, real size, real maximum_size, real_argb_color const &color, bool solid) const
{
	real world_size = editor_get_world_size(position, size, maximum_size);
	bitmap_data *face_bitmap;
	real_point3d box_points[NUMBER_OF_VERTICES_PER_CUBE];

	set_real_point3d(&box_points[0], position.x - world_size, position.y - world_size, position.z - world_size);
	set_real_point3d(&box_points[1], position.x + world_size, position.y - world_size, position.z - world_size);
	set_real_point3d(&box_points[2], position.x - world_size, position.y - world_size, position.z + world_size);
	set_real_point3d(&box_points[3], position.x + world_size, position.y - world_size, position.z + world_size);
	set_real_point3d(&box_points[4], position.x - world_size, position.y + world_size, position.z + world_size);
	set_real_point3d(&box_points[5], position.x + world_size, position.y + world_size, position.z + world_size);
	set_real_point3d(&box_points[6], position.x - world_size, position.y + world_size, position.z - world_size);
	set_real_point3d(&box_points[7], position.x + world_size, position.y + world_size, position.z - world_size);

	face_bitmap = solid ? bitmap : NULL;
	render_quad_z_fail_transparent(face_bitmap, box_points[0], box_points[2], box_points[4], box_points[6], color, color, ~3UL, NONE);
	render_quad_z_fail_transparent(face_bitmap, box_points[1], box_points[3], box_points[5], box_points[7], color, color, ~3UL, NONE);
	render_quad_z_fail_transparent(face_bitmap, box_points[0], box_points[1], box_points[3], box_points[2], color, color, ~3UL, NONE);
	render_quad_z_fail_transparent(face_bitmap, box_points[4], box_points[5], box_points[7], box_points[6], color, color, ~3UL, NONE);
	render_quad_z_fail_transparent(face_bitmap, box_points[0], box_points[1], box_points[7], box_points[6], color, color, ~3UL, NONE);
	render_quad_z_fail_transparent(face_bitmap, box_points[2], box_points[3], box_points[5], box_points[4], color, color, ~3UL, NONE);
}

void z_fail_transparent_marker_renderer::render_line(real_point3d const &point0, real_point3d const &point1, real_argb_color const &color) const
{
	render_line_z_fail_transparent(point0, point1, color);
}

void z_fail_transparent_marker_renderer::render_triangle(real_point3d const &point0, real_point3d const &point1, real_point3d const &point2, real_argb_color const &color) const
{
	unsigned long pixel_color;
	s_game_globals *game_globals;
	s_game_globals_rasterizer_data *rasterizer_data;

	{
		real_argb_color vertex_color = color;

		pixel_color = real_argb_color_to_pixel32(&vertex_color);
	}

	game_globals = scenario_get_game_globals();
	rasterizer_data = game_globals->rasterizer_data.count ? TAG_BLOCK_GET_ELEMENT(&game_globals->rasterizer_data, 0, s_game_globals_rasterizer_data) : NULL;

	if (bitmap && bitmap->hardware_format)
	{
		real_point3d centroid = *global_origin3d;
		dynamic_unlit_3d_texcoord_vertex vertices[NUMBER_OF_VERTICES_PER_TRIANGLE];
		long geometry_index;

		add_vectors3d((real_vector3d const *)&point0, (real_vector3d const *)&point1, (real_vector3d *)&centroid);
		add_vectors3d((real_vector3d const *)&centroid, (real_vector3d const *)&point2, (real_vector3d *)&centroid);
		scale_vector3d((real_vector3d const *)&centroid, 0.25f, (real_vector3d *)&centroid);

		vertices[0].position = point0;
		vertices[0].texcoord = *global_origin3d;
		vertices[0].color = pixel_color;
		vertices[1].position = point1;
		vertices[1].texcoord = *global_origin3d;
		vertices[1].color = pixel_color;
		vertices[2].position = point2;
		vertices[2].texcoord = *global_origin3d;
		vertices[2].color = pixel_color;

		geometry_index = rasterizer_dynamic_geometry_new(_rasterizer_dynamic_geometry_type_temporary, _rasterizer_dynamic_geometry_usage_raw_primitives, _rasterizer_dynamic_geometry_primitive_type_triangle_list, _rasterizer_vertex_declaration_dynamic_unlit_3d_texcoord, NUMBER_OF_VERTICES_PER_TRIANGLE, rasterizer_dynamic_geometry_build_vertices_default, 0, NULL, vertices);
		rasterizer_dynamic_unlit_geometry_draw_in_the_worst_possible_way(bitmap, geometry_index, NUMBER_OF_VERTICES_PER_TRIANGLE, &centroid, ~3UL);
	}
}

z_fail_transparent_marker_renderer::z_fail_transparent_marker_renderer()
{
	s_game_globals *game_globals = scenario_get_game_globals();
	s_game_globals_rasterizer_data *rasterizer_data = game_globals->rasterizer_data.count ? TAG_BLOCK_GET_ELEMENT(&game_globals->rasterizer_data, 0, s_game_globals_rasterizer_data) : NULL;

	bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group_get(rasterizer_data->default_textures[0].index)->bitmaps, 1, bitmap_data);
}
