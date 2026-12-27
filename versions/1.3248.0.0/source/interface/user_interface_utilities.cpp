#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "cache/texture_cache.h"
#include "cseries/cseries_errors.h"
#include "cutscene/cinematics.h"
#include "game/game.h"
#include "game/game_options.h"
#include "game/players.h"
#include "input/controllers.h"
#include "input/input_xbox.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_utilities.h"
#include "main/console.h"
#include "main/level_definitions.h"
#include "main/levels.h"
#include "main/loading.h"
#include "main/main_game.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_security.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_debug.h"
#include "rasterizer/rasterizer_dynamic_screen_geometry.h"
#include "rasterizer/rasterizer_globals.h"
#include "saved_games/game_variant.h"
#include "saved_games/player_profile.h"
#include "shaders/shader_definitions.h"
#include "sound/game_sound.h"
#include "sound/game_sound_deterministic.h"
#include "sound/sound_cache_file_definitions.h"
#include "sound/sound_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "text/font_group.h"
#include "text/text_group.h"

#include <math.h>
#include <windows.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\user_interface_utilities.cpp"

enum e_ui_error_flags
{
	_ui_error_fullscreen_dialog_bit = 0
};

/* ---------- types */

struct s_key_string
{
	string_id id;
	wchar_t const *string;
};

struct s_ui_error_entry
{
	e_ui_error error;
	short flags;
	c_enum<e_default_error_button, byte, _default_error_button_none, k_default_error_button_count> default_button;
	string_id title;
	string_id message;
	string_id ok;
	string_id cancel;
};

struct s_ui_error_category
{
	byte name[0x4];
	short flags;
	c_enum<e_default_error_button, byte, _default_error_button_none, k_default_error_button_count> default_button;
	tag_reference string_list;
	string_id title;
	string_id message;
	string_id ok;
	string_id cancel;
	tag_block entries;
};

/* ---------- prototypes */

static void draw_bitmap_internal(bitmap_data *bitmap, real_rectangle2d *dest, real_point2d uvs[2], dword argb_tint, long blend_function);
static void user_interface_test_error_display(short error_code, bool ok_cancel, bool confirmation);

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

	rasterizer_debug_begin_screenspace();
	rasterizer_debug_linestrip_screenspace(points, NUMBEROF(points), color);
	rasterizer_debug_end_screenspace();
}

void draw_bitmap(bitmap_data *bitmap, real_rectangle2d *source, real_rectangle2d *dest, dword argb_tint, bool stretch_to_fit, long blend_function)
{
	match_assert(THIS_FILE, 133, bitmap != NULL);
	match_assert(THIS_FILE, 134, source != NULL);
	match_assert(THIS_FILE, 135, dest != NULL);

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

	draw_bitmap_internal(bitmap, dest, uvs, argb_tint, blend_function);
}

void draw_bitmap_with_animated_uvs(bitmap_data *bitmap, real_rectangle2d *source, real_rectangle2d *dest, dword argb_tint, real_point2d *uv, long blend_function)
{
	match_assert(THIS_FILE, 174, bitmap != NULL);
	match_assert(THIS_FILE, 175, source != NULL);
	match_assert(THIS_FILE, 176, dest != NULL);
	match_assert(THIS_FILE, 177, uv!=NULL);
	match_assert(THIS_FILE, 178, 0.f<=uv->u && uv->u<=1.f);
	match_assert(THIS_FILE, 179, 0.f<=uv->v && uv->v<=1.f);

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
			match_unreachable(THIS_FILE, 236);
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

			draw_bitmap_internal(bitmap, &quadrant_dest, uvs, argb_tint, blend_function);
		}
	}
}

void user_interface_transform_real_point3d(real_point3d *point, rectangle2d const *viewport_bounds)
{
	real half_width = (viewport_bounds->x1 - viewport_bounds->x0) * 0.5f;
	real scale_factor;
	real half_height = (viewport_bounds->y1 - viewport_bounds->y0) * 0.5f;
	real projection_plane_distance = user_interface_get_projection_plane_distance();
	scale_factor = 0.0f;

	if (fabs(projection_plane_distance - 0.0f) < k_real_epsilon)
	{
		projection_plane_distance = 1.0f;
	}

	point->z += projection_plane_distance;

	if (point->z >= 0.0f)
	{
		point->z = MAX(point->z, 1.0f);
	}
	else
	{
		point->z = MIN(point->z, -1.0f);
	}

	scale_factor = 1.0f / ((1.0f / projection_plane_distance) * point->z);
	point->x *= rasterizer_globals.aspect_scale * scale_factor;
	point->y *= rasterizer_globals.aspect_scale * scale_factor;
	point->x += half_width;
	point->y = half_height - point->y;
	point->z -= projection_plane_distance;
}

real_rectangle2d *user_interface_transform_real_rectangle2d(real_rectangle2d *rect, real z, rectangle2d const *viewport_bounds)
{
	match_assert(THIS_FILE, 341, rect!=NULL);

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

/* The characters of the keys that the string list does not have. The name is a guess. */

void user_interface_splitscreen_title_safe_calculate_render_offsets(rectangle2d const *viewport_bounds, short *horizontal_offset, short *vertical_offset)
{
	short const k_half_screen_width = 320;
	short const k_half_frame_height = 240;
	short const k_upper_left_offset_x = 20;
	short const k_quad_tl_dy = -16;
	short const k_upper_right_horizontal_offset = -20;
	short const k_top_right_y_offset = -16;
	short const k_bl_horiz = 20;
	short const k_lower_left_vertical_offset = 16;
	short const k_lower_right_x_offset = -20;
	short const k_lower_right_offset_y = 16;
	short const k_upper_vertical_offset = -16;
	short const k_lower_half_y_offset = 16;

	match_assert(THIS_FILE, 613, viewport_bounds!=NULL);
	match_assert(THIS_FILE, 614, horizontal_offset!=NULL);
	match_assert(THIS_FILE, 615, vertical_offset!=NULL);

	short region_width = viewport_bounds->x1 - viewport_bounds->x0;
	short viewport_height = viewport_bounds->y1 - viewport_bounds->y0;

	if (region_width == k_half_screen_width)
	{
		if (viewport_bounds->y0 == 0)
		{
			if (viewport_bounds->x0 == 0)
			{
				*horizontal_offset = k_upper_left_offset_x;
				*vertical_offset = k_quad_tl_dy;
			}
			else
			{
				*horizontal_offset = k_upper_right_horizontal_offset;
				*vertical_offset = k_top_right_y_offset;
			}
		}
		else
		{
			if (viewport_bounds->x0 == 0)
			{
				*horizontal_offset = k_bl_horiz;
				*vertical_offset = k_lower_left_vertical_offset;
			}
			else
			{
				*horizontal_offset = k_lower_right_x_offset;
				*vertical_offset = k_lower_right_offset_y;
			}
		}
	}
	else if (viewport_height == k_half_frame_height)
	{
		if (viewport_bounds->y0 == 0)
		{
			*horizontal_offset = 0;
			*vertical_offset = k_upper_vertical_offset;
		}
		else
		{
			*horizontal_offset = 0;
			*vertical_offset = k_lower_half_y_offset;
		}
	}
	else
	{
		*horizontal_offset = 0;
		*vertical_offset = 0;
	}
}

bool user_interface_error_display_allowed(void)
{
	bool error_display_allowed = true;

	if (cinematic_in_progress())
	{
		error_display_allowed = false;
	}

	if (game_in_progress() && game_is_ui_shell())
	{
		error_display_allowed = true;
	}

	return error_display_allowed;
}

void user_interface_test_error_ok(short error_code)
{
	user_interface_test_error_display(error_code, false, false);
}

void user_interface_test_error_ok_cancel(short error_code)
{
	user_interface_test_error_display(error_code, true, false);
}

void user_interface_test_confirmation(short error_code)
{
	user_interface_test_error_display(error_code, false, true);
}

/* ---------- private code */

static void draw_bitmap_internal(bitmap_data *bitmap, real_rectangle2d *dest, real_point2d uvs[2], dword argb_tint, long blend_function)
{
	real width = (dest->x1 - dest->x0);
	real height = (dest->y1 - dest->y0);
	real_point2d points[4];
	dynamic_screen_vertex vertices[4];
	rasterizer_dynamic_screen_geometry_parameters parameters;
	void *handle;
	bool bitmap_valid;
	long vertex_index;

	points[0].x = dest->x0 + width;
	points[0].y = dest->y0;
	points[1].x = dest->x0 + width;
	points[1].y = dest->y0 + height;
	points[2].x = dest->x0;
	points[2].y = dest->y0;
	points[3].x = dest->x0;
	points[3].y = dest->y0 + height;

	for (vertex_index = 0; vertex_index < 4; vertex_index++)
	{
		vertices[vertex_index].color = argb_tint;
		vertices[vertex_index].texcoord.x = TEST_BIT(vertex_index, 1) ? uvs[0].u : uvs[1].u;
		vertices[vertex_index].texcoord.y = TEST_BIT(vertex_index, 0) ? uvs[1].v : uvs[0].v;
		vertices[vertex_index].position = points[vertex_index];
	}

	csmemset(&parameters, 0, sizeof(parameters));
	parameters.map_scale[0].i = parameters.map_scale[0].j = 1.0f;
	parameters.framebuffer_blend_function = (short)blend_function;
	parameters.map[0] = bitmap;

	handle = texture_cache_bitmap_load(bitmap, 0.0f);
	bitmap_valid = handle != NULL;
	if (bitmap_valid)
	{
		parameters.map_texture_scale[0].i = 1.0f / bitmap->width;
		parameters.map_texture_scale[0].j = 1.0f / bitmap->height;
		rasterizer_psuedo_dynamic_screen_quad_draw(&parameters, vertices);
	}
}

static void user_interface_test_error_display(short error_code, bool ok_cancel, bool confirmation)
{
	if (error_code >= 0 && error_code < k_ui_error_count)
	{
		e_ui_error ui_error = (e_ui_error)error_code;

		console_printf("error code #%d= '%s'", ui_error, user_interface_get_error_string(ui_error));

		if (confirmation)
		{
			display_confirmation_dialog(_user_interface_channel_game_error, _console_window, NONE, NULL, ui_error);
		}
		else if (ok_cancel)
		{
			display_error_dialog_ok_cancel(_user_interface_channel_game_error, ui_error, _console_window, NONE, NULL, NULL, NULL);
		}
		else
		{
			display_error_dialog_ok(_user_interface_channel_game_error, ui_error, _console_window, NONE, NULL, NULL);
		}
	}
	else
	{
		error(_error_silent, "error code must be between 0 & %d", k_ui_error_count - 1);
	}
}

/* From pixels with the origin in the upper left corner to the coordinates of the widgets, whose origin is the middle of the screen. */
void user_interface_screen_point_to_widget_point(point2d *coords)
{
	match_assert(THIS_FILE, 1129, coords!=NULL);
	match_assert(THIS_FILE, 1130, coords->x >= 0);
	match_assert(THIS_FILE, 1131, coords->y >= 0);

	short half_height = (short)(rasterizer_globals.height >> 1);
	short half_width = (short)(rasterizer_globals.width >> 1);

	coords->x -= half_width;
	coords->y = half_height - coords->y;
	coords->x = (short)(coords->x / rasterizer_globals.aspect_scale);
	coords->y = (short)(coords->y / rasterizer_globals.aspect_scale);
}

void user_interface_screen_rectangle_to_widget_rectangle(rectangle2d *rect)
{
	point2d point;

	point.x = rect->x1;
	point.y = rect->y1;
	user_interface_screen_point_to_widget_point(&point);
	rect->x1 = point.x;
	rect->y1 = point.y;
	point.x = rect->x0;
	point.y = rect->y0;
	user_interface_screen_point_to_widget_point(&point);
	rect->x0 = point.x;
	rect->y0 = point.y;
}

bool user_interface_precache_numeric_characters(e_font_id font)
{
	bool result = precache_wchar_string_for_font(L"0123456789", font);

	return result;
}




rectangle2d *user_interface_transform_rectangle2d(rectangle2d *rect, real z, rectangle2d const *viewport_bounds)
{
	match_assert(THIS_FILE, 316, rect!=NULL);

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

bitmap_data *user_interface_global_bitmap_get_from_sequence(short sequence_index, short bitmap_index)
{
	bitmap_data *result = NULL;
	s_user_interface_shared_globals const *globals = user_interface_shared_tag_globals_try_and_get();

	if (globals != NULL && globals->global_bitmaps.index != NONE)
	{
		result = bitmap_group_get_bitmap_from_sequence(globals->global_bitmaps.index, sequence_index, bitmap_index);
	}

	return result;
}

void user_interface_precache_bitmaps_from_tag(long bitmap_tag_index)
{
	if (bitmap_tag_index != NONE)
	{
		struct bitmap_group *bitmap_group = (struct bitmap_group *)tag_get(BITMAP_GROUP_TAG, bitmap_tag_index);
		match_assert(THIS_FILE, 446, bitmap_group);
		long bitmap_count = bitmap_group->bitmaps.count;

		for (long bitmap_index = 0; bitmap_index < bitmap_count; bitmap_index++)
		{
			bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, bitmap_index, bitmap_data);
			real lod_bias = 0.0f;

			texture_cache_bitmap_load(bitmap, lod_bias);
		}
	}
}

string_id user_interface_get_player_model_string(e_player_character_type type)
{
	string_id model_string_id = _string_id_invalid;

	switch (type)
	{
	case _player_character_type_masterchief:
		model_string_id = _string_id_spartan;
		break;
	case _player_character_type_dervish:
		model_string_id = _string_id_covenant;
		break;
	}

	return model_string_id;
}

bool user_interface_precache_lowercase_alphabet_characters(e_font_id font)
{
	bool result = precache_wchar_string_for_font(L"abcdefghijklmnopqrstuvwxyz", font);

	return result;
}

bool user_interface_precache_uppercase_alphabet_characters(e_font_id font)
{
	bool result = precache_wchar_string_for_font(L"ABCDEFGHIJKLMNOPQRSTUVWXYZ", font);

	return result;
}

bool user_interface_precache_keyboard_symbol_characters(e_font_id font)
{
	bool result = precache_wchar_string_for_font(L"`-=[]\\;',./~!@#$%^&*()_+{}|:\"<>?", font);

	return result;
}
