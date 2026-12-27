/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "interface/user_interface.h"
#include "interface/user_interface_utilities.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_dynamic_screen_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_debug.h"
#include "shaders/shader_definitions.h"
#include "sound/game_sound.h"
#include "text/draw_string.h"
#include "text/text_group.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\interface\\user_interface_utilities.cpp"

/* ---------- prototypes */

static void draw_bitmap_internal(bitmap_data *bitmap, real_rectangle2d *dest, real_point2d uvs[2], dword argb_tint);

/* ---------- public code */

void center_rectangle2d_horizontal(rectangle2d *a, rectangle2d const *b)
{
	short wa = a->x1 - a->x0;
	short wb = b->x1 - b->x0;

	a->x0 = b->x0 + (wb >> 1) - (wa >> 1);
	a->x1 = a->x0 + wa;
}

void center_rectangle2d_vertical(rectangle2d *a, rectangle2d const *b)
{
	short ha = a->y1 - a->y0;
	short hb = b->y1 - b->y0;

	a->y0 = b->y0 + (hb >> 1) - (ha >> 1);
	a->y1 = a->y0 + ha;
}

void center_rectangle2d(rectangle2d *a, rectangle2d const *b)
{
	center_rectangle2d_horizontal(a, b);
	center_rectangle2d_vertical(a, b);
}

void frame_rectangle2d(rectangle2d const *rect, real z, real_argb_color const *color, rectangle2d const *viewport_bounds)
{
	point2d points[5];
	real_point3d top_left;
	real_point3d top_right;
	real_point3d bottom_left;
	real_point3d bottom_right;

	top_left.x = (real)rect->x0;
	top_left.y = (real)rect->y0;
	top_left.z = z;
	top_right.x = (real)rect->x1;
	top_right.y = (real)rect->y0;
	top_right.z = z;
	bottom_left.x = (real)rect->x0;
	bottom_left.y = (real)rect->y1;
	bottom_left.z = z;
	bottom_right.x = (real)rect->x1;
	bottom_right.y = (real)rect->y1;
	bottom_right.z = z;

	user_interface_transform_real_point3d(&top_left, viewport_bounds);
	user_interface_transform_real_point3d(&top_right, viewport_bounds);
	user_interface_transform_real_point3d(&bottom_left, viewport_bounds);
	user_interface_transform_real_point3d(&bottom_right, viewport_bounds);

	points[0].x = (short)top_left.x;
	points[0].y = (short)top_left.y;
	points[1].x = (short)bottom_left.x;
	points[1].y = (short)bottom_left.y;
	points[2].x = (short)bottom_right.x;
	points[2].y = (short)bottom_right.y;
	points[3].x = (short)top_right.x;
	points[3].y = (short)top_right.y;
	points[4].x = (short)top_left.x;
	points[4].y = (short)top_left.y;

	rasterizer_debug_immediate_begin_screenspace();
	rasterizer_debug_immediate_linestrip_screenspace(points, NUMBEROF(points), &color->rgb);
	rasterizer_debug_immediate_end_screenspace();
}

void draw_bitmap(bitmap_data *bitmap, real_rectangle2d *source, real_rectangle2d *dest, dword argb_tint, bool stretch_to_fit)
{
	match_assert(THIS_FILE, 102, bitmap != NULL);
	match_assert(THIS_FILE, 103, source != NULL);
	match_assert(THIS_FILE, 104, dest != NULL);

	real true_width = (real)bitmap->width;
	real true_height = (real)bitmap->height;
	real used_width = source->x1 - source->x0;
	real used_height = source->y1 - source->y0;
	real_point2d uvs[2];

	uvs[0].u = uvs[0].v = 0.0f;
	uvs[1].u = used_width / MAX(1.0f, true_width);
	uvs[1].v = used_height / MAX(1.0f, true_height);

	if (stretch_to_fit)
	{
		uvs[1].u = CEILING(uvs[1].u, 1.0f);
		uvs[1].v = CEILING(uvs[1].v, 1.0f);
	}

	if (TEST_BIT(bitmap->flags, _bitmap_linear_bit))
	{
		real surface_width = (real)bitmap->width;
		real surface_height = (real)bitmap->height;

		uvs[0].u *= surface_width;
		uvs[1].u *= surface_width;
		uvs[0].v *= surface_height;
		uvs[1].v *= surface_height;
	}

	draw_bitmap_internal(bitmap, dest, uvs, argb_tint);
}

void draw_bitmap_with_animated_uvs(bitmap_data *bitmap, real_rectangle2d *source, real_rectangle2d *dest, dword argb_tint, real_point2d *uv)
{
	match_assert(THIS_FILE, 142, bitmap != NULL);
	match_assert(THIS_FILE, 143, source != NULL);
	match_assert(THIS_FILE, 144, dest != NULL);
	match_assert(THIS_FILE, 145, uv!=NULL);
	match_assert(THIS_FILE, 146, 0.f<=uv->u && uv->u<=1.f);
	match_assert(THIS_FILE, 147, 0.f<=uv->v && uv->v<=1.f);

	for (long quadrant = 0; quadrant < 4; quadrant++)
	{
		real_rectangle2d quadrant_dest;
		real_point2d uvs[2];

		switch (quadrant)
		{
		case 0:
			quadrant_dest.x0 = dest->x0;
			quadrant_dest.y0 = dest->y0;
			quadrant_dest.x1 = dest->x0 + (dest->x1 - dest->x0) * uv->u;
			quadrant_dest.y1 = dest->y0 + (dest->y1 - dest->y0) * uv->v;
			uvs[0].u = 1.0f - uv->u;
			uvs[0].v = 1.0f - uv->v;
			uvs[1].u = 1.0f;
			uvs[1].v = 1.0f;
			break;
		case 1:
			quadrant_dest.x0 = dest->x0 + (dest->x1 - dest->x0) * uv->u;
			quadrant_dest.y0 = dest->y0;
			quadrant_dest.x1 = dest->x1;
			quadrant_dest.y1 = dest->y0 + (dest->y1 - dest->y0) * uv->v;
			uvs[0].u = 0.0f;
			uvs[0].v = 1.0f - uv->v;
			uvs[1].u = 1.0f - uv->u;
			uvs[1].v = 1.0f;
			break;
		case 2:
			quadrant_dest.x0 = dest->x0;
			quadrant_dest.y0 = dest->y0 + (dest->y1 - dest->y0) * uv->v;
			quadrant_dest.x1 = dest->x0 + (dest->x1 - dest->x0) * uv->u;
			quadrant_dest.y1 = dest->y1;
			uvs[0].u = 1.0f - uv->u;
			uvs[0].v = 0.0f;
			uvs[1].u = 1.0f;
			uvs[1].v = 1.0f - uv->v;
			break;
		case 3:
			quadrant_dest.x0 = dest->x0 + (dest->x1 - dest->x0) * uv->u;
			quadrant_dest.y0 = dest->y0 + (dest->y1 - dest->y0) * uv->v;
			quadrant_dest.x1 = dest->x1;
			quadrant_dest.y1 = dest->y1;
			uvs[0].u = 0.0f;
			uvs[0].v = 0.0f;
			uvs[1].u = 1.0f - uv->u;
			uvs[1].v = 1.0f - uv->v;
			break;
		default:
			match_unreachable(THIS_FILE, 204);
			break;
		}

		if (quadrant_dest.x1 - quadrant_dest.x0 >= 1.0f && quadrant_dest.y1 - quadrant_dest.y0 >= 1.0f)
		{
			if (TEST_BIT(bitmap->flags, _bitmap_linear_bit))
			{
				real surface_width = (real)bitmap->width;
				real surface_height = (real)bitmap->height;

				uvs[0].u *= surface_width;
				uvs[1].u *= surface_width;
				uvs[0].v *= surface_height;
				uvs[1].v *= surface_height;
			}

			draw_bitmap_internal(bitmap, &quadrant_dest, uvs, argb_tint);
		}
	}
}

void draw_bitmap_in_rect_halo1(bitmap_data *bitmap, rectangle2d *rect, rectangle2d *bitmap_rect, rectangle2d *clip_rect, dword argb, rasterizer_dynamic_screen_geometry_parameters *multitexture_params, bool no_plasma_unused)
{
	if (bitmap != NULL && rect != NULL)
	{
		short vertex_index;
		real_point2d points[4];
		short width;
		short height;
		short true_width;
		short true_height;
		short used_width;
		short used_height;
		dynamic_screen_vertex vertices[4];
		rasterizer_dynamic_screen_geometry_parameters parameters;
		rectangle2d temp;
		real u[2];
		real v[2];

		if (bitmap_rect == NULL)
		{
			temp.x0 = 0;
			temp.y0 = 0;
			temp.x1 = bitmap->width;
			temp.y1 = bitmap->height;
			bitmap_rect = &temp;
		}

		width = rect->x1 - rect->x0;
		height = rect->y1 - rect->y0;
		true_width = bitmap->width;
		true_height = bitmap->height;
		used_width = bitmap_rect->x1 - bitmap_rect->x0;
		used_height = bitmap_rect->y1 - bitmap_rect->y0;

		points[0].x = (real)rect->x0;
		points[0].y = (real)rect->y0;
		points[1].x = (real)(rect->x0 + width);
		points[1].y = (real)rect->y0;
		points[2].x = (real)(rect->x0 + width);
		points[2].y = (real)(rect->y0 + height);
		points[3].x = (real)rect->x0;
		points[3].y = (real)(rect->y0 + height);

		if (clip_rect != NULL)
		{
			if (clip_rect->x0 > rect->x0)
			{
				points[3].x = (real)clip_rect->x0;
				points[0].x = points[3].x;
			}
			if (clip_rect->x1 < rect->x1)
			{
				points[2].x = (real)clip_rect->x1;
				points[1].x = points[2].x;
			}
			if (clip_rect->y0 > rect->y0)
			{
				points[1].y = (real)clip_rect->y0;
				points[0].y = points[1].y;
			}
			if (clip_rect->y1 < rect->y1)
			{
				points[3].y = (real)clip_rect->y1;
				points[2].y = points[3].y;
			}
		}

		u[0] = v[0] = 0.0f;
		u[1] = (real)used_width / MAX(1.0f, (real)true_width);
		u[1] = CEILING(u[1], 1.0f);
		v[1] = (real)used_height / MAX(1.0f, (real)true_height);
		v[1] = CEILING(v[1], 1.0f);

		if (TEST_BIT(bitmap->flags, _bitmap_linear_bit))
		{
			real surface_width = (real)bitmap->width;
			real surface_height = (real)bitmap->height;

			u[0] *= surface_width;
			u[1] *= surface_width;
			v[0] *= surface_height;
			v[1] *= surface_height;
		}

		for (vertex_index = 0; vertex_index < 4; vertex_index++)
		{
			vertices[vertex_index].color = argb;
			vertices[vertex_index].texcoord.x = vertex_index % 3 != 0 ? u[1] : u[0];
			vertices[vertex_index].texcoord.y = vertex_index > 1 ? v[1] : v[0];
			vertices[vertex_index].position = points[vertex_index];
		}

		csmemset(&parameters, 0, sizeof(parameters));
		parameters.map_texture_scale[0].i = parameters.map_texture_scale[0].j = 1.0f;
		parameters.map_scale[0].i = parameters.map_scale[0].j = 1.0f;
		parameters.meter_parameters = NULL;
		parameters.point_sampled = false;
		parameters.framebuffer_blend_function = _shader_framebuffer_blend_function_alpha_blend;
		parameters.map[0] = bitmap;

		rasterizer_psuedo_dynamic_screen_quad_draw(&parameters, vertices);
	}
}

void user_interface_transform_real_point3d(real_point3d *point, rectangle2d const *viewport_bounds)
{
	real x_center = (viewport_bounds->x1 - viewport_bounds->x0) * 0.5f;
	real y_center = (viewport_bounds->y1 - viewport_bounds->y0) * 0.5f;
	real projection_plane_distance = user_interface_get_projection_plane_distance();
	real factor;

	point->z += projection_plane_distance;
	if (ABS(point->z) < 1.0f)
	{
		point->z = point->z > 0.0f ? 1.0f : -1.0f;
	}

	factor = 1.0f / ((1.0f / projection_plane_distance) * point->z);
	point->x *= factor;
	point->y *= factor;
	point->x += x_center;
	point->y = -point->y + y_center;
	point->z -= projection_plane_distance;
}

rectangle2d *user_interface_transform_rectangle2d(rectangle2d *rect, real z, rectangle2d const *viewport_bounds)
{
	match_assert(THIS_FILE, 362, rect!=NULL);

	real_point3d top_left;
	real_point3d bottom_right;

	top_left.x = (real)rect->x0;
	top_left.y = (real)rect->y0;
	top_left.z = z;
	bottom_right.x = (real)rect->x1;
	bottom_right.y = (real)rect->y1;
	bottom_right.z = z;

	user_interface_transform_real_point3d(&top_left, viewport_bounds);
	user_interface_transform_real_point3d(&bottom_right, viewport_bounds);

	rect->x0 = (short)top_left.x;
	rect->y0 = (short)top_left.y;
	rect->x1 = (short)bottom_right.x;
	rect->y1 = (short)bottom_right.y;

	return rect;
}

real_rectangle2d *user_interface_transform_real_rectangle2d(real_rectangle2d *rect, real z, rectangle2d const *viewport_bounds)
{
	match_assert(THIS_FILE, 387, rect!=NULL);

	real_point3d top_left;
	real_point3d bottom_right;

	top_left.x = rect->x0;
	top_left.y = rect->y0;
	top_left.z = z;
	bottom_right.x = rect->x1;
	bottom_right.y = rect->y1;
	bottom_right.z = z;

	user_interface_transform_real_point3d(&top_left, viewport_bounds);
	user_interface_transform_real_point3d(&bottom_right, viewport_bounds);

	rect->x0 = top_left.x;
	rect->y0 = top_left.y;
	rect->x1 = bottom_right.x;
	rect->y1 = bottom_right.y;

	return rect;
}

bitmap_data *user_interface_global_bitmap_get(short sequence_index, short bitmap_index)
{
	return bitmap_group_get_bitmap_from_sequence(user_interface_tag_globals_get()->global_bitmaps.index, sequence_index, bitmap_index);
}

wchar_t const *user_interface_global_string_get(unsigned short string_index)
{
	s_user_interface_tag_globals *ui_globals = user_interface_tag_globals_get();
	wchar_t const *string = ui_globals ? unicode_string_list_get_string(ui_globals->global_text_strings.index, string_index) : L"";

	return string;
}

void user_interface_play_sound(e_user_interface_sound_effect sound_effect)
{
	s_user_interface_tag_globals *ui_globals = user_interface_tag_globals_get();
	long sound_tag_index = sound_effect < k_number_of_user_interface_sound_effects ? ui_globals->sounds[sound_effect].index : NONE;

	if (sound_tag_index != NONE)
	{
		unspatialized_impulse_sound_new(sound_tag_index, 1.0f);
	}
}

/* ---------- private code */

static void draw_bitmap_internal(bitmap_data *bitmap, real_rectangle2d *dest, real_point2d uvs[2], dword argb_tint)
{
	real width = (dest->x1 - dest->x0);
	real height = (dest->y1 - dest->y0);
	real_point2d points[4];
	dynamic_screen_vertex vertices[4];
	rasterizer_dynamic_screen_geometry_parameters parameters;
	long vertex_index;

	points[0].x = dest->x0;
	points[0].y = dest->y0;
	points[1].x = dest->x0 + width;
	points[1].y = dest->y0;
	points[2].x = dest->x0 + width;
	points[2].y = dest->y0 + height;
	points[3].x = dest->x0;
	points[3].y = dest->y0 + height;

	for (vertex_index = 0; vertex_index < 4; vertex_index++)
	{
		vertices[vertex_index].color = argb_tint;
		vertices[vertex_index].texcoord.x = vertex_index % 3 != 0 ? uvs[1].u : uvs[0].u;
		vertices[vertex_index].texcoord.y = vertex_index > 1 ? uvs[1].v : uvs[0].v;
		vertices[vertex_index].position = points[vertex_index];
	}

	csmemset(&parameters, 0, sizeof(parameters));
	parameters.map_texture_scale[0].i = parameters.map_texture_scale[0].j = 1.0f;
	parameters.map_scale[0].i = parameters.map_scale[0].j = 1.0f;
	parameters.framebuffer_blend_function = _shader_framebuffer_blend_function_alpha_blend;
	parameters.map[0] = bitmap;

	rasterizer_psuedo_dynamic_screen_quad_draw(&parameters, vertices);
}
