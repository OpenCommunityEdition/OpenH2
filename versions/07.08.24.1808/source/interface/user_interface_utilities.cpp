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

#define THIS_FILE "..\\interface\\user_interface_utilities.cpp"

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

void user_interface_get_cursor_position(point2d *coords)
{
	match_assert(THIS_FILE, 46, coords!=NULL);
	if (coords != NULL)
	{
		input_get_cursor_position(coords);
		user_interface_screen_point_to_widget_point(coords);
	}
}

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
	match_assert(THIS_FILE, 132, bitmap != NULL);
	match_assert(THIS_FILE, 133, source != NULL);
	match_assert(THIS_FILE, 134, dest != NULL);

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
	match_assert(THIS_FILE, 173, bitmap != NULL);
	match_assert(THIS_FILE, 174, source != NULL);
	match_assert(THIS_FILE, 175, dest != NULL);
	match_assert(THIS_FILE, 176, uv!=NULL);
	match_assert(THIS_FILE, 177, 0.f<=uv->u && uv->u<=1.f);
	match_assert(THIS_FILE, 178, 0.f<=uv->v && uv->v<=1.f);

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
			match_unreachable(THIS_FILE, 235);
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

		points[0].x = (real)(rect->x0 + width);
		points[0].y = (real)rect->y0;
		points[1].x = (real)(rect->x0 + width);
		points[1].y = (real)(rect->y0 + width); /* not the height: so in the program, right only for squares */
		points[2].x = (real)rect->x0;
		points[2].y = (real)rect->y0;
		points[3].x = (real)rect->x0;
		points[3].y = (real)(rect->y0 + height);

		if (clip_rect != NULL)
		{
			if (clip_rect->x0 > rect->x0)
			{
				points[3].x = (real)clip_rect->x0;
				points[2].x = points[3].x;
			}
			if (clip_rect->x1 < rect->x1)
			{
				points[1].x = (real)clip_rect->x1;
				points[0].x = points[1].x;
			}
			if (clip_rect->y0 > rect->y0)
			{
				points[3].y = (real)clip_rect->y0;
				points[1].y = points[3].y;
			}
			if (clip_rect->y1 < rect->y1)
			{
				points[2].y = (real)clip_rect->y1;
				points[0].y = points[2].y;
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
			vertices[vertex_index].texcoord.x = TEST_BIT(vertex_index, 1) ? u[1] : u[0];
			vertices[vertex_index].texcoord.y = TEST_BIT(vertex_index, 0) ? v[0] : v[1];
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

rectangle2d *user_interface_transform_rectangle2d(rectangle2d *rect, real z, rectangle2d const *viewport_bounds)
{
	match_assert(THIS_FILE, 410, rect!=NULL);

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
	match_assert(THIS_FILE, 435, rect!=NULL);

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
bool user_interface_get_key_string(string_id id, c_static_wchar_string<512> *text)
{
	s_key_string key_strings[] =
	{
		{ _string_id_key_beta, L"\x00DF" },
		{ _string_id_key_grave_u, L"\x00F9" },
		{ _string_id_key_grave_o, L"\x00F2" },
		{ _string_id_key_grave_a, L"\x00E0" },
		{ _string_id_key_asterisk, L"*" },
		{ _string_id_key_acute, L"^" },
		{ _string_id_key_dollar, L"$" },
		{ _string_id_key_colon, L":" },
		{ _string_id_key_exclamation, L"!" },
		{ _string_id_key_grave_e, L"\x00E8" }
	};

	for (unsigned long index = 0; index < NUMBEROF(key_strings); index++)
	{
		if (id == key_strings[index].id)
		{
			text->set(key_strings[index].string);
			return true;
		}
	}

	return false;
}

void user_interface_global_string_get(string_id id, c_static_wchar_string<512> *text)
{
	text->clear();

	if (!user_interface_get_key_string(id, text) && id != _string_id_invalid)
	{
		s_user_interface_shared_globals const *globals = user_interface_shared_tag_globals_try_and_get();

		if (globals != NULL)
		{
			long string_tag_index = globals->global_text_strings.index;

			if (string_tag_index != NONE)
			{
				string_list_get_normal_string(string_tag_index, id, text);
			}
		}
	}
}

void user_interface_get_game_engine_type_string(e_game_engine_type game_engine_type, c_static_wchar_string<512> *result)
{
	string_id id = _string_id_invalid;

	result->clear();

	switch (game_engine_type)
	{
	case _game_engine_type_ctf:
		id = _string_id_capture_the_flag;
		break;
	case _game_engine_type_assault:
		id = _string_id_assault;
		break;
	case _game_engine_type_slayer:
		id = _string_id_slayer;
		break;
	case _game_engine_type_oddball:
		id = _string_id_oddball;
		break;
	case _game_engine_type_king:
		id = _string_id_king_of_the_hill;
		break;
	}

	if (id != _string_id_invalid)
	{
		s_user_interface_shared_globals const *globals = user_interface_shared_tag_globals_try_and_get();

		if (globals != NULL)
		{
			long string_list_index = globals->game_type_strings.index;

			if (string_list_index != NONE)
			{
				string_list_get_normal_string(string_list_index, id, result);
			}
		}
	}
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
		match_assert(THIS_FILE, 575, bitmap_group);
		long bitmap_count = bitmap_group->bitmaps.count;

		for (long bitmap_index = 0; bitmap_index < bitmap_count; bitmap_index++)
		{
			bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, bitmap_index, bitmap_data);
			real lod_bias = 0.0f;

			texture_cache_bitmap_load(bitmap, lod_bias);
		}
	}
}

void user_interface_play_sound(e_user_interface_sound_effect sound_effect)
{
	s_user_interface_shared_globals const *ui_globals = user_interface_shared_tag_globals_try_and_get();

	if (ui_globals != NULL)
	{
		long sound_tag_index = sound_effect < k_number_of_user_interface_sound_effects ? ui_globals->sounds[sound_effect].index : NONE;

		if (sound_tag_index != NONE)
		{
			sound_definition *definition = sound_definition_get(sound_tag_index);

			if (TEST_BIT(definition->flags, _sound_definition_pitch_range_is_language_bit))
			{
				string_id language_id = _string_id_invalid;

				switch (get_current_language())
				{
				case _language_english:
					language_id = _string_id_english;
					break;
				case _language_japanese:
					language_id = _string_id_japanese;
					break;
				case _language_german:
					language_id = _string_id_german;
					break;
				case _language_french:
					language_id = _string_id_french;
					break;
				case _language_spanish:
					language_id = _string_id_spanish;
					break;
				case _language_italian:
					language_id = _string_id_italian;
					break;
				case _language_korean:
					language_id = _string_id_korean;
					break;
				case _language_traditional_chinese:
					language_id = _string_id_chinese;
					break;
				case _language_portuguese:
					language_id = _string_id_portuguese;
					break;
				default:
					match_unreachable(THIS_FILE, 648);
					break;
				}

				if (language_id != _string_id_invalid)
				{
					for (long pitch_range_index = 0, pitch_range_count = sound_definition_get_pitch_range_count(definition);
						pitch_range_index < pitch_range_count;
						pitch_range_index++)
					{
						s_sound_pitch_range *pitch_range = sound_definition_get_pitch_range(definition, pitch_range_index);

						if (sound_pitch_range_get_name(pitch_range) == language_id)
						{
							s_game_sound_deterministic_permutation permutation;

							permutation.pitch_range_index = pitch_range_index;
							permutation.permutation_index = sound_definition_next_permutation(definition, (short)pitch_range_index);

							c_game_sound_impulse_parameters(sound_tag_index, 1.0f)
								.set_deterministic_permutation(&permutation)
								.submit_unspatialized_sound();
							break;
						}
					}
				}
			}
			else
			{
				unspatialized_impulse_sound_new(sound_tag_index, 1.0f);
			}
		}
	}
}

bool user_interface_precache_numeric_characters(e_font_id font)
{
	bool result = precache_wchar_string_for_font(L"0123456789", font);

	return result;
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

	match_assert(THIS_FILE, 735, viewport_bounds!=NULL);
	match_assert(THIS_FILE, 736, horizontal_offset!=NULL);
	match_assert(THIS_FILE, 737, vertical_offset!=NULL);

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

bool user_interface_single_player_level_load_render_magic_in_progress(void)
{
	return false;
}

void user_interface_setup_and_launch_campaign_game(void)
{
	e_campaign_id campaign_id_index = user_interface_get_selected_campaign_id();
	e_map_id level_id = user_interface_get_selected_campaign_map_id();
	long campaign_difficulty_level = user_interface_get_selected_campaign_difficulty();
	s_campaign_runtime_level_definition const *campaign_map_definition = levels_get_selected_campaign_map();
	e_map_load_status main_load_status = _map_load_status_failed_to_load;
	wchar_t scenario_filename[256];
	game_options temp_campaign_options;
	s_machine_identifier machine_identifier;
	long player_count;

	if (campaign_map_definition != NULL &&
		MultiByteToWideChar(CP_UTF8, 0, campaign_map_definition->scenario_file, -1, scenario_filename, NUMBEROF(scenario_filename)) != 0)
	{
		main_load_status = main_load_map_status(scenario_filename);
	}

	if (main_load_status == _map_load_status_loaded)
	{
		game_options_new(&temp_campaign_options);
		temp_campaign_options.game_mode = _game_mode_campaign;
		temp_campaign_options.campaign_difficulty = (short)campaign_difficulty_level;
		temp_campaign_options.campaign_allow_persistent_storage = false;
		temp_campaign_options.campaign_id = campaign_id_index;
		temp_campaign_options.map_id = level_id;
		csstrnzcpy(temp_campaign_options.scenario_path, scenario_filename, NUMBEROF(temp_campaign_options.scenario_path));
		temp_campaign_options.random_seed = generate_random_seed();

		user_interface_build_local_machine_and_players(&machine_identifier, &player_count, temp_campaign_options.players);

		temp_campaign_options.machines.local_machine_exists = true;
		temp_campaign_options.machines.local_machine_identifier = machine_identifier;
		temp_campaign_options.machines.machine_valid_mask = FLAG(0);
		temp_campaign_options.machines.machine_identifiers[0] = machine_identifier;
		temp_campaign_options.campaign_is_cooperative = player_count > 1;
		temp_campaign_options.campaign_allow_persistent_storage = !temp_campaign_options.campaign_is_cooperative;

		main_game_change(&temp_campaign_options);
	}
	else
	{
		error(_error_silent, "cannot launch into the campaign before the map finishes loading!!!");
	}
}

void user_interface_build_local_machine_and_players(s_machine_identifier *local_machine_identifier, long *local_player_count, game_player_options *local_players)
{
	match_assert(THIS_FILE, 893, local_machine_identifier);
	match_assert(THIS_FILE, 894, local_player_count);
	match_assert(THIS_FILE, 895, local_players);

	s_transport_unique_identifier const *machine_identifier = transport_unique_identifier_get();

	match_assert(THIS_FILE, 903, machine_identifier!=NULL);

	*local_machine_identifier = *(s_machine_identifier const *)machine_identifier;

	long player_count = 0;
	csmemset(local_players, 0, sizeof(game_player_options) * k_maximum_players);

	for (e_controller_index controller = first_controller();
		controller != k_no_controller;
		controller = next_controller(controller))
	{
		if (user_interface_controller_is_player_profile_valid(controller))
		{
			game_player_options *player_options = &local_players[player_count++];

			match_assert(THIS_FILE, 922, player_count<=k_maximum_players);

			player_options->valid = true;
			player_options->machine_identifier = *local_machine_identifier;
			player_options->user_index = (short)user_interface_controller_get_user_index(controller);
			player_options->controller_index = controller;
			user_interface_controller_get_player_configuration(controller, &player_options->player_identifier, &player_options->configuration);
		}
	}

	*local_player_count = player_count;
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

void user_interface_get_error_display_data(e_ui_error error_code, e_error_display_data_reason reason, s_displayed_error *result)
{
	user_interface_set_newest_error(error_code);

	bool found = false;
	s_user_interface_shared_globals const *globals = user_interface_shared_tag_globals_try_and_get();

	match_assert(THIS_FILE, 1015, result != NULL);

	csmemset(result, 0, sizeof(s_displayed_error));
	result->error = error_code;
	result->string_list_index = NONE;
	result->title = _string_id_empty_string;
	result->message = _string_id_empty_string;
	result->screen_id = _screen_error_dialog_ok_cancel;

	if (globals != NULL)
	{
		for (long category_index = 0; !found && category_index < globals->error_categories.count; category_index++)
		{
			s_ui_error_category const *category = TAG_BLOCK_GET_ELEMENT(&globals->error_categories, category_index, s_ui_error_category const);

			for (long entry_index = 0; !found && entry_index < category->entries.count; entry_index++)
			{
				s_ui_error_entry const *entry = TAG_BLOCK_GET_ELEMENT(&category->entries, entry_index, s_ui_error_entry const);

				if (entry->error == error_code)
				{
					found = true;

					if (category->string_list.index != NONE)
					{
						result->string_list_index = category->string_list.index;
					}

					if (entry->title != _string_id_empty_string)
					{
						result->title = entry->title;
					}
					else if (category->title != _string_id_empty_string)
					{
						result->title = category->title;
					}

					if (entry->message != _string_id_empty_string)
					{
						result->message = entry->message;
					}
					else if (category->message != _string_id_empty_string)
					{
						result->message = category->message;
					}

					if (entry->ok != _string_id_empty_string)
					{
						result->ok = entry->ok;
					}
					else if (category->ok != _string_id_empty_string)
					{
						result->ok = category->ok;
					}

					if (entry->cancel != _string_id_empty_string)
					{
						result->cancel = entry->cancel;
					}
					else if (category->cancel != _string_id_empty_string)
					{
						result->cancel = category->cancel;
					}

					result->default_button = category->default_button;
					if (entry->default_button != _default_error_button_none)
					{
						result->default_button = entry->default_button;
					}

					result->screen_id = (TEST_BIT(category->flags, _ui_error_fullscreen_dialog_bit) || TEST_BIT(entry->flags, _ui_error_fullscreen_dialog_bit)) ? _screen_error_dialog_ok_cancel_fullscreen : _screen_error_dialog_ok_cancel;
				}
			}
		}
	}

	if (!found)
	{
		error(_error_silent, "could not find error message for %s [%d]", user_interface_get_error_string(error_code), error_code);

		if (error_code != _ui_error_generic)
		{
			user_interface_get_error_display_data(_ui_error_generic, reason, result);
		}
	}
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
	match_assert(THIS_FILE, 1260, coords!=NULL);
	match_assert(THIS_FILE, 1261, coords->x >= 0);
	match_assert(THIS_FILE, 1262, coords->y >= 0);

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
