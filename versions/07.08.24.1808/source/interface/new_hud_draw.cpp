/*
NEW_HUD_DRAW.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "cache/texture_cache.h"
#include "game/players.h"
#include "interface/hud.h"
#include "interface/hud_definitions.h"
#include "interface/hud_messaging.h"
#include "interface/new_hud.h"
#include "interface/new_hud_definitions.h"
#include "interface/new_hud_draw.h"
#include "interface/user_interface_text.h"
#include "math/color_math.h"
#include "math/function_definitions.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "rasterizer/rasterizer_screen_effects.h"
#include "rasterizer/rasterizer_shaders.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#include "render/render.h"
#include "render/shader_extern_info.h"
#include "saved_games/player_profile.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "text/font_group.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include "cseries/system_headers.h"

/* ---------- constants */

#define THIS_FILE "..\\interface\\new_hud_draw.cpp"

/* ---------- types */

struct s_new_hud_quad_vertex
{
	real_vector2d position;
	real z;
	real w;
	real_point2d texcoord;
	unsigned long color;
};

/* ---------- prototypes */

static void new_hud_get_text_widget_text_and_font(
	long user_index,
	s_new_hud_temporary_user_state *state,
	s_hud_text_widget_definition *definition,
	real *input_values,
	c_static_wchar_string<512> *out_text,
	e_font_id *out_font);
static e_font_id new_hud_get_font_id_from_hud_font_type(char hud_font_type);
static void new_hud_get_bitmap_widget_bitmap_data(
	long user_index,
	s_new_hud_temporary_user_state *state,
	s_hud_bitmap_widget_definition const *definition,
	long *out_bitmap_index,
	long *out_width,
	long *out_height,
	real_rectangle2d *out_texture_bounds);
void new_hud_apply_widget_effect(
	long user_index,
	s_new_hud_temporary_user_state *state,
	tag_block const *effects,
	real_point2d *offset,
	real_vector2d *scale,
	real *theta);

/* ---------- globals */

shader_extern_info g_shader_extern_info;
real new_hud_screen_scale = 1.0f;
real new_hud_scale = 0.8f;

/* ---------- code */

void new_hud_draw_initialize_for_new_map(void)
{
	initialize_default_shader_extern_info(&g_shader_extern_info);
	g_shader_extern_info.context = NONE;
	g_shader_extern_info.context_interface = new_hud_get_function_value;
}

shader_extern_info *new_hud_get_shader_extern_info(void)
{
	return &g_shader_extern_info;
}

void new_hud_draw_bitmap_quad(
	real_point2d *points,
	long bitmap_group_index,
	long bitmap_index,
	real_rectangle2d *texture_bounds,
	long shader_index)
{
	bitmap_group *group = bitmap_group_get(bitmap_group_index);
	bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 89, group)->bitmaps, bitmap_index, bitmap_data);

	if (texture_cache_bitmap_load(bitmap, 0.0f) != NULL)
	{
		real_point2d screen_origin;
		screen_origin.x = 0.0f;
		screen_origin.y = 0.0f;
		s_new_hud_quad_vertex vertices[4];

		vertices[0].color = vertices[1].color = vertices[2].color = vertices[3].color = 0xFFFFFFFF;
		vector_from_points2d(&screen_origin, &points[0], &vertices[0].position);
		vector_from_points2d(&screen_origin, &points[1], &vertices[1].position);
		vector_from_points2d(&screen_origin, &points[2], &vertices[2].position);
		vector_from_points2d(&screen_origin, &points[3], &vertices[3].position);
		vertices[0].z = vertices[1].z = vertices[2].z = vertices[3].z = 0.0f;
		vertices[0].w = vertices[1].w = vertices[2].w = vertices[3].w = 1.0f;
		set_real_point2d(&vertices[0].texcoord, texture_bounds->x0, texture_bounds->y0);
		set_real_point2d(&vertices[1].texcoord, texture_bounds->x1, texture_bounds->y0);
		set_real_point2d(&vertices[2].texcoord, texture_bounds->x1, texture_bounds->y1);
		set_real_point2d(&vertices[3].texcoord, texture_bounds->x0, texture_bounds->y1);

		new_hud_global_shader_data.bitmap_group_index = bitmap_group_index;
		new_hud_global_shader_data.bitmap_index = bitmap_index;

		rasterizer_shader_signal_new_light();
		rasterizer_shader_signal_new_extern_info(NULL);
		rasterizer_shader_signal_new_extern_info(&g_shader_extern_info);
		rasterizer_shader_submit(shader_index, 0, 1, 0, 0, 100.0f);
		rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_hud);
		rasterizer_submit_vertex_declaration(_rasterizer_vertex_declaration_dynamic_screen_transformed);
		rasterizer_submit_stream_and_declaration_flush();
		rasterizer_submit_primitive_up(D3DPT_TRIANGLEFAN, 2, vertices, sizeof(s_new_hud_quad_vertex));
	}
}

/* new in 2007, and so is its name */
void new_hud_draw_bitmap(
	real_point2d position,
	short width,
	short height,
	real scale,
	real theta,
	long bitmap_group_index,
	long bitmap_index,
	real_rectangle2d const *texture_bounds,
	long shader_index)
{
	bitmap_group *group = bitmap_group_get(bitmap_group_index);
	bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 150, group)->bitmaps, bitmap_index, bitmap_data);

	if (texture_cache_bitmap_load(bitmap, 0.0f) != NULL)
	{
		s_new_hud_quad_vertex vertices[4];
		real_vector2d x_axis = { 1.0f, 0.0f };
		real_vector2d y_axis = { 0.0f, 1.0f };

		if (theta != 0.0f)
		{
			real sine = sin(theta);
			real cosine = cos(theta);

			rotate_vector2d(&x_axis, sine, cosine, &x_axis);
			rotate_vector2d(&y_axis, sine, cosine, &y_axis);
		}

		real half_height = (real)height * (scale * 0.5f);
		real half_width = (real)width * (scale * 0.5f);

		/* Preserve the order of the x87 loads for the axis products. */
		real_vector2d const volatile &x_basis = x_axis;
		real_vector2d const volatile &y_basis = y_axis;

		for (long i = 0; i < 4; i++)
		{
			bool bottom = i > 1;
			bool right = (i == 1 || i == 2);
			real dx = right ? half_width : -half_width;
			real dy = bottom ? half_height : -half_height;

			s_new_hud_quad_vertex *vertex = &vertices[i];
			vertex->position.i = position.x + half_width + x_basis.i * dx + y_basis.i * dy;
			vertex->position.j = position.y + half_height + x_basis.j * dx + y_basis.j * dy;
			vertex->z = 0.0f;
			vertex->w = 1.0f;
		}

		vertices[0].color = vertices[1].color = vertices[2].color = vertices[3].color = 0xFFFFFFFF;
		set_real_point2d(&vertices[0].texcoord, texture_bounds->x0, texture_bounds->y0);
		set_real_point2d(&vertices[1].texcoord, texture_bounds->x1, texture_bounds->y0);
		set_real_point2d(&vertices[2].texcoord, texture_bounds->x1, texture_bounds->y1);
		set_real_point2d(&vertices[3].texcoord, texture_bounds->x0, texture_bounds->y1);

		new_hud_global_shader_data.bitmap_group_index = bitmap_group_index;
		new_hud_global_shader_data.bitmap_index = bitmap_index;

		rasterizer_shader_signal_new_light();
		rasterizer_shader_signal_new_extern_info(NULL);
		rasterizer_shader_signal_new_extern_info(&g_shader_extern_info);
		rasterizer_shader_submit(shader_index, 0, 1, 0, 0, 100.0f);
		rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_hud);
		rasterizer_submit_vertex_declaration(_rasterizer_vertex_declaration_dynamic_screen_transformed);
		rasterizer_submit_stream_and_declaration_flush();
		rasterizer_submit_primitive_up(D3DPT_TRIANGLEFAN, 2, vertices, sizeof(s_new_hud_quad_vertex));
	}
}

bool new_hud_is_text_widget_cached(
	long user_index,
	s_new_hud_temporary_user_state *state,
	s_hud_text_widget_definition *definition,
	real *input_values)
{
	bool result = true;

	if (definition->string != 0 && definition->shader.index != NONE)
	{
		c_static_wchar_string<512> text;
		e_font_id font;

		new_hud_get_text_widget_text_and_font(user_index, state, definition, input_values, &text, &font);
		if (!precache_wchar_string(text))
		{
			result = false;
		}
	}

	return result;
}

static void new_hud_get_text_widget_text_and_font(
	long user_index,
	s_new_hud_temporary_user_state *state,
	s_hud_text_widget_definition *definition,
	real *input_values,
	c_static_wchar_string<512> *out_text,
	e_font_id *out_font)
{
	if (definition->string != 0 && definition->shader.index != NONE)
	{
		long size = new_hud_get_current_user_size(definition->anchor);

		csmemcpy(new_hud_global_shader_data.input_values, input_values, sizeof(real) * k_hud_widget_input_count);

		if (TEST_BIT(definition->flags, _hud_text_widget_string_is_a_number_bit))
		{
			long value;
			real function_value = new_hud_get_function_value(NONE, definition->string);
			value = (long)function_value;

			if (TEST_BIT(definition->flags, _hud_text_widget_force_2_digit_number_bit))
			{
				value = PIN(value, 0, 99);
				if (value < 10)
				{
					out_text->print(L"0%d", value);
				}
				else
				{
					out_text->print(L"%d", value);
				}
			}
			else if (TEST_BIT(definition->flags, _hud_text_widget_force_3_digit_number_bit))
			{
				value = PIN(value, 0, 999);
				if (value < 10)
				{
					out_text->print(L"00%d", value);
				}
				else if (value < 100)
				{
					out_text->print(L"0%d", value);
				}
				else
				{
					out_text->print(L"%d", value);
				}
			}
			else
			{
				out_text->print(L"%d", value);
			}
		}
		else if (TEST_BIT(definition->flags, _hud_text_widget_talking_player_bit))
		{
			long player_index = state->talking_player_index;

			if (state->talking_player_available && player_index != NONE)
			{
				player_datum *player = player_try_and_get(player_index);

				if (player != NULL)
				{
					out_text->print(L"%s", player->configuration.name);
				}
				else
				{
					out_text->print(L"");
				}
			}
			else
			{
				out_text->print(L"");
			}
		}
		else
		{
			hud_get_string(definition->string, out_text);
			user_interface_parse_normal_string(out_text);
		}

		*out_font = _invalid_font;
		switch (size)
		{
		case _hud_size_fullscreen:
			*out_font = new_hud_get_font_id_from_hud_font_type(definition->fullscreen_font);
			break;
		case _hud_size_halfscreen:
			*out_font = new_hud_get_font_id_from_hud_font_type(definition->halfscreen_font);
			break;
		case _hud_size_quarterscreen:
			*out_font = new_hud_get_font_id_from_hud_font_type(definition->quarterscreen_font);
			break;
		}
	}
}

static e_font_id new_hud_get_font_id_from_hud_font_type(char hud_font_type)
{
	e_font_id font_id = _invalid_font;

	switch (hud_font_type)
	{
	case _hud_font_type_default:
		font_id = hud_get_font_index(false);
		break;
	case _hud_font_type_number:
		font_id = _hud_number_font;
		break;
	}

	return font_id;
}

void new_hud_draw_text_widget(
	long user_index,
	s_new_hud_temporary_user_state *state,
	s_hud_text_widget_definition *definition,
	real *input_values)
{
	if (definition->string != 0 && definition->shader.index != NONE)
	{
		c_static_wchar_string<512> text;
		e_font_id font = _invalid_font;

		new_hud_get_text_widget_text_and_font(user_index, state, definition, input_values, &text, &font);
		draw_string_set_draw_mode(font, _text_style_plain, _text_justification_left, 0, global_real_argb_white, global_real_argb_black);

		if (precache_wchar_string(text))
		{
			rasterizer_shader_signal_new_light();
			rasterizer_shader_signal_new_extern_info(NULL);
			rasterizer_shader_signal_new_extern_info(&g_shader_extern_info);
			pixel32_to_real_rgb_color(hud_globals->messaging.color.color, &new_hud_global_shader_data.primary_color);
			rasterizer_shader_submit(definition->shader.index, 0, 1, 0, 0, 100.0f);
			draw_string_set_indents(0, 0);

			rectangle2d maximum_bounds;
			rectangle2d cursor_bounds;
			rectangle2d draw_bounds;
			rectangle2d text_bounds;
			real_point2d position;
			real_point2d offset = { 0.0f, 0.0f };
			real_vector2d scale = { 1.0f, 1.0f };

			new_hud_apply_widget_effect(user_index, state, &definition->effects, &offset, &scale, NULL);
			new_hud_get_anchor_position(definition->anchor, &position);
			offset_real_point2d(
				&position,
				((real)definition->fullscreen_offset.x + offset.x) * new_hud_scale * scale.i,
				((real)definition->fullscreen_offset.y + offset.y) * new_hud_scale * scale.j);

			position.x -= (real)render.camera.viewport_bounds.x0;
			position.y -= (real)render.camera.viewport_bounds.y0;

			set_rectangle2d(&maximum_bounds, 0, 0, 1000, 1000);
			draw_wchar_string_compute_bounds(&maximum_bounds, text, &text_bounds, &cursor_bounds, 1.0f);

			long width = (long)ceil((real)rectangle2d_width(&text_bounds) * (new_hud_scale * scale.i));
			long height = (long)ceil((real)rectangle2d_height(&text_bounds) * (new_hud_scale * scale.j));

			draw_string_set_color_allow_overbright(global_real_argb_white);
			draw_string_set_shadow_color(global_real_argb_black);

			switch (definition->justification)
			{
			case _hud_text_widget_justification_left:
				set_rectangle2d(&draw_bounds, (short)position.x, (short)position.y, (short)(position.x + (real)width), (short)(position.y + (real)height));
				break;
			case _hud_text_widget_justification_center:
				set_rectangle2d(&draw_bounds, (short)(position.x - (real)(width >> 1)), (short)position.y, (short)(position.x + (real)(width - (width >> 1))), (short)(position.y + (real)height));
				break;
			case _hud_text_widget_justification_right:
				set_rectangle2d(&draw_bounds, (short)(position.x - (real)width), (short)position.y, (short)position.x, (short)(position.y + (real)height));
				break;
			default:
				match_assert(THIS_FILE, 440, false);
				break;
			}

			rasterizer_draw_wchar_string_shader(&draw_bounds, text, new_hud_scale);
		}
	}
}

bool new_hud_use_elite_hud(long user_index)
{
	long player_index = player_index_from_user_index(user_index);
	bool result = false;

	if (player_index != NONE)
	{
		player_datum *player = player_get(player_index);

		if (player->configuration.appearance.player_character_type == _player_character_type_dervish ||
			player->configuration.appearance.player_character_type == _player_character_type_elite)
		{
			result = true;
		}
	}

	return result;
}

real new_hud_get_function_value(long user_index, string_id name)
{
	real out_value = 1.0f;

	switch (name)
	{
	case _string_id_hud_wp_os_amt:
		out_value = new_hud_global_shader_data.offscreen_amount;
		break;
	case _string_id_hud_wp_alpha:
		out_value = new_hud_global_shader_data.alpha;
		break;
	case _string_id_hud_wp_theta:
		out_value = new_hud_global_shader_data.theta;
		break;
	case _string_id_hud_wp_arrow_t:
		out_value = new_hud_global_shader_data.arrow_t;
		break;
	case _string_id_hud_elite:
		out_value = new_hud_use_elite_hud(render.user_index) ? 1.0f : 0.0f;
		break;
	case _string_id_emblem_foreground_index:
	case _string_id_emblem_background_index:
	case _string_id_emblem_toggle_foreground:
	case _string_id_emblem_foreground_map_scale_x:
	case _string_id_emblem_background_map_scale_x:
	case _string_id_emblem_active:
		{
			long player_index = get_global_hud_emblem_player_index();

			if (player_index != NONE)
			{
				player_compute_emblem_function_value(player_index, name, &out_value);
			}
			else
			{
				player_appearance_compute_emblem_function_value(get_global_hud_player_appearance(), name, &out_value);
			}
		}
		break;
	case _string_id_emblem_rank_index:
		out_value = (real)get_global_hud_player_rank_index() / (real)k_player_rank_index_count;
		break;
	case _string_id_hud_input1:
		out_value = new_hud_global_shader_data.input_values[0];
		break;
	case _string_id_hud_input2:
		out_value = new_hud_global_shader_data.input_values[1];
		break;
	case _string_id_hud_input3:
		out_value = new_hud_global_shader_data.input_values[2];
		break;
	case _string_id_hud_input4:
		out_value = new_hud_global_shader_data.input_values[3];
		break;
	}

	match_assert(THIS_FILE, 523, valid_real(out_value));

	return out_value;
}

bool new_hud_is_bitmap_widget_cached(
	long user_index,
	s_new_hud_temporary_user_state *state,
	s_hud_bitmap_widget_definition const *definition)
{
	bool result = true;

	if (definition->shader.index != NONE && definition->bitmap.index != NONE)
	{
		long bitmap_index;
		long width;
		long height;
		real_rectangle2d texture_bounds;

		new_hud_get_bitmap_widget_bitmap_data(user_index, state, definition, &bitmap_index, &width, &height, &texture_bounds);
		if (bitmap_index != NONE)
		{
			bitmap_group *group = bitmap_group_get(definition->bitmap.index);
			bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 628, group)->bitmaps, bitmap_index, bitmap_data);

			if (texture_cache_bitmap_high_resolution_important_precache(bitmap) == NULL)
			{
				result = false;
			}
		}
	}

	return result;
}

static void new_hud_get_bitmap_widget_bitmap_data(
	long user_index,
	s_new_hud_temporary_user_state *state,
	s_hud_bitmap_widget_definition const *definition,
	long *out_bitmap_index,
	long *out_width,
	long *out_height,
	real_rectangle2d *out_texture_bounds)
{
	*out_bitmap_index = NONE;

	if (definition->shader.index != NONE && definition->bitmap.index != NONE)
	{
		bitmap_group *bitmap_group = bitmap_group_get(definition->bitmap.index);

		if (definition->fullscreen_sequence_index >= 0 && definition->fullscreen_sequence_index < match_assert_return(THIS_FILE, 544, bitmap_group)->sequences.count)
		{
			bitmap_group_sequence *sequence = TAG_BLOCK_GET_ELEMENT(&bitmap_group->sequences, definition->fullscreen_sequence_index, bitmap_group_sequence);

			if (match_assert_return(THIS_FILE, 547, sequence)->sprites.count > 0)
			{
				long sprite_index = 0;

				if (sequence->sprites.count > 1 && new_hud_use_elite_hud(user_index))
				{
					sprite_index = 1;
				}

				bitmap_group_sprite *sprite = TAG_BLOCK_GET_ELEMENT(&sequence->sprites, sprite_index, bitmap_group_sprite);
				bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, sprite->bitmap_index, bitmap_data);

				*out_width = match_assert_return(THIS_FILE, 561, bitmap)->width;
				*out_height = bitmap->height;
				*out_bitmap_index = sprite->bitmap_index;
				*out_texture_bounds = sprite->bounds;
			}
			else if (sequence->bitmap_count > 0)
			{
				long bitmap_offset = 0;

				if (sequence->bitmap_count > 1 && new_hud_use_elite_hud(user_index))
				{
					bitmap_offset = 1;
				}

				bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, sequence->first_bitmap_index + bitmap_offset, bitmap_data);

				*out_width = match_assert_return(THIS_FILE, 579, bitmap)->width;
				*out_height = bitmap->height;
				*out_bitmap_index = sequence->first_bitmap_index + bitmap_offset;
				set_real_rectangle2d(out_texture_bounds, 0.0f, 1.0f, 0.0f, 1.0f);
			}
		}
		else if (definition->fullscreen_sequence_index == 0 && match_assert_return(THIS_FILE, 587, bitmap_group)->sequences.count == 0 && bitmap_group->bitmaps.count > 0)
		{
			bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, 0, bitmap_data);

			*out_width = match_assert_return(THIS_FILE, 591, bitmap)->width;
			*out_height = bitmap->height;
			*out_bitmap_index = 0;
			set_real_rectangle2d(out_texture_bounds, 0.0f, 1.0f, 0.0f, 1.0f);
		}
	}
}

void new_hud_draw_bitmap_widget(
	long user_index,
	s_new_hud_temporary_user_state *state,
	s_hud_bitmap_widget_definition const *definition,
	real *input_values)
{
	if (definition->shader.index != NONE && definition->bitmap.index != NONE)
	{
		long bitmap_index;
		long width;
		long height;
		real_rectangle2d texture_bounds;
		real theta = 0.0f;

		new_hud_get_bitmap_widget_bitmap_data(user_index, state, definition, &bitmap_index, &width, &height, &texture_bounds);
		if (bitmap_index != NONE)
		{
			bool is_already_handled = false;
			real_point2d offset = { 0.0f, 0.0f };
			real_vector2d effect_scale = { 1.0f, 1.0f };
			real_point2d position;

			csmemcpy(new_hud_global_shader_data.input_values, input_values, sizeof(real) * k_hud_widget_input_count);
			new_hud_apply_widget_effect(user_index, state, &definition->effects, &offset, &effect_scale, &theta);

			width = (long)((real)width * effect_scale.i);
			height = (long)((real)height * effect_scale.j);

			real scale = definition->anchor == _hud_widget_anchor_crosshair ? new_hud_screen_scale : new_hud_scale;
			new_hud_get_anchor_position(definition->anchor, &position);

			real x = (real)definition->fullscreen_offset.x + offset.x;
			x = (x - (texture_bounds.x1 - texture_bounds.x0) * (real)width * definition->fullscreen_registration_point.x + texture_bounds.x0) * scale;
			position.x += x;

			real y = (real)definition->fullscreen_offset.y + offset.y;
			y = (y - (texture_bounds.y1 - texture_bounds.y0) * (real)height * definition->fullscreen_registration_point.y + texture_bounds.y0) * scale;
			position.y += y;

			if (TEST_BIT(definition->flags, _hud_bitmap_widget_flip_horizontally_bit))
			{
				real temp = texture_bounds.x0;
				texture_bounds.x0 = texture_bounds.x1;
				texture_bounds.x1 = temp;
			}

			if (TEST_BIT(definition->flags, _hud_bitmap_widget_flip_vertically_bit))
			{
				real temp = texture_bounds.y0;
				texture_bounds.y0 = texture_bounds.y1;
				texture_bounds.y1 = temp;
			}

			switch (definition->special_hud_type)
			{
			case _special_hud_type_scoreboard_player_emblem:
				set_global_hud_emblem_player_index(state->friendly_player_index);
				new_hud_global_shader_data.color0 = state->friendly_color;
				break;
			case _special_hud_type_scoreboard_other_player_emblem:
				set_global_hud_emblem_player_index(state->enemy_player_index);
				new_hud_global_shader_data.color0 = state->enemy_color;
				break;
			case _special_hud_type_scoreboard_player_score_meter:
				new_hud_global_shader_data.color0 = state->friendly_color;
				new_hud_global_shader_data.color1 = state->friendly_color;
				break;
			case _special_hud_type_scoreboard_other_player_score_meter:
				new_hud_global_shader_data.color0 = state->enemy_color;
				new_hud_global_shader_data.color1 = state->enemy_color;
				break;
			case _special_hud_type_unit_shield_meter:
				{
					is_already_handled = true;
					s_new_hud_persistent_user_state *persistent_user_data = new_hud_get_persistent_user_state(user_index);
					long const max_layers = 4;
					pixel32 const masterchief_dark_color = 0x000055AA;
					pixel32 const masterchief_color = 0x000078F0;
					pixel32 const elite_dark_color = 0x0045059A;
					pixel32 const elite_color1 = 0x009C46C1;
					pixel32 const overshield_colors[5] =
					{
						0x00000000,
						0x00FF0000,
						0x0000FF00,
						0x00FFFF00,
						0x007F00FF,
					};
					long layer_index;
					pixel32 const *overshield_color = overshield_colors;

					for (layer_index = 0; layer_index <= max_layers; layer_index++)
					{
						real shield_damage_time;
						real brightness;
						bool base_layer = layer_index == 0;
						real layer_offset = (real)layer_index;
						real new_shield = PIN(state->shield_vitality - layer_offset, 0.0f, 1.0f);
						real previous = PIN(persistent_user_data->last_shield - layer_offset, 0.0f, 1.0f);
						bool flashing = previous > new_shield;
						shield_damage_time = flashing ? persistent_user_data->shield_damage_time : -1.0f;
						brightness = shield_damage_time < 0.0f ? 0.0f : PIN(1.0f - shield_damage_time, 0.0f, 1.0f);
						real_rgb_color flash_color = *global_real_rgb_white;

						flash_color.red *= brightness;
						flash_color.green *= brightness;
						flash_color.blue *= brightness;

						if (!flashing)
						{
							previous = new_shield;
						}

						if (new_shield <= 0.0f && previous <= 0.0f)
						{
							break;
						}

						new_hud_global_shader_data.input_values[0] = previous;
						new_hud_global_shader_data.input_values[1] = new_shield;
						new_hud_global_shader_data.color0 = flash_color;

						if (base_layer)
						{
							if (new_hud_use_elite_hud(user_index))
							{
								pixel32_to_real_rgb_color(elite_dark_color, &new_hud_global_shader_data.color1);
								pixel32_to_real_rgb_color(elite_color1, &new_hud_global_shader_data.color2);
							}
							else
							{
								pixel32_to_real_rgb_color(masterchief_dark_color, &new_hud_global_shader_data.color1);
								pixel32_to_real_rgb_color(masterchief_color, &new_hud_global_shader_data.color2);
							}
						}
						else
						{
							pixel32_to_real_rgb_color(*overshield_color, &new_hud_global_shader_data.color1);
							pixel32_to_real_rgb_color(*overshield_color, &new_hud_global_shader_data.color2);
						}

						new_hud_draw_bitmap(position, (short)width, (short)height, scale, theta, definition->bitmap.index, bitmap_index, &texture_bounds, definition->shader.index);
						overshield_color++;
					}
				}
				break;
			case _special_hud_type_territory_meter:
				{
					is_already_handled = true;
					if (state->territory_count > 0)
					{
						real spacing = (real)(width + 1) * scale;
						real_point2d territory_position = position;
						real centering_offset = (0.5f * spacing) * (real)(state->territory_count - 1);

						territory_position.x -= centering_offset;
						new_hud_global_shader_data.color1 = *global_real_rgb_black;

						for (long territory_index = 0; territory_index < state->territory_count; territory_index++)
						{
							pixel32_to_real_rgb_color(state->territory_colors[territory_index], &new_hud_global_shader_data.color0);
							new_hud_global_shader_data.input_values[0] = state->territory_thetas[territory_index];
							new_hud_draw_bitmap(territory_position, (short)width, (short)height, scale, theta, definition->bitmap.index, bitmap_index, &texture_bounds, definition->shader.index);
							territory_position.x += spacing;
						}
					}
				}
				break;
			}

			if (TEST_BIT(definition->flags, _hud_bitmap_widget_stretch_bit))
			{
				position.x -= 9.0f * ((real)width * scale);
				position.y -= 9.0f * ((real)height * scale);
				texture_bounds.x0 -= (texture_bounds.x1 - texture_bounds.x0) * 9.0f;
				texture_bounds.y0 -= (texture_bounds.y1 - texture_bounds.y0) * 9.0f;
				scale *= 10.0f;
			}

			if (!is_already_handled)
			{
				new_hud_draw_bitmap(position, (short)width, (short)height, scale, theta, definition->bitmap.index, bitmap_index, &texture_bounds, definition->shader.index);

				if (TEST_BIT(definition->flags, _hud_bitmap_widget_mirror_horizontally_bit))
				{
					real_rectangle2d mirrored_bounds;
					real_point2d mirrored_position = position;

					mirrored_bounds.y0 = texture_bounds.y0;
					mirrored_bounds.y1 = texture_bounds.y1;
					mirrored_bounds.x0 = texture_bounds.x1;
					mirrored_bounds.x1 = texture_bounds.x0;
					mirrored_position.x += (real)width * scale;
					new_hud_draw_bitmap(mirrored_position, (short)width, (short)height, scale, theta, definition->bitmap.index, bitmap_index, &mirrored_bounds, definition->shader.index);
				}

				if (TEST_BIT(definition->flags, _hud_bitmap_widget_mirror_vertically_bit))
				{
					real_rectangle2d mirrored_bounds;
					real_point2d mirrored_position = position;

					mirrored_bounds.y0 = texture_bounds.y1;
					mirrored_bounds.y1 = texture_bounds.y0;
					mirrored_bounds.x0 = texture_bounds.x0;
					mirrored_bounds.x1 = texture_bounds.x1;
					mirrored_position.y += (real)height * scale;
					new_hud_draw_bitmap(mirrored_position, (short)width, (short)height, scale, theta, definition->bitmap.index, bitmap_index, &mirrored_bounds, definition->shader.index);
				}

				if (TEST_BIT(definition->flags, _hud_bitmap_widget_mirror_horizontally_bit) && TEST_BIT(definition->flags, _hud_bitmap_widget_mirror_vertically_bit))
				{
					real_rectangle2d mirrored_bounds;
					real_point2d mirrored_position = position;

					mirrored_bounds.y0 = texture_bounds.y1;
					mirrored_bounds.y1 = texture_bounds.y0;
					mirrored_bounds.x0 = texture_bounds.x1;
					mirrored_bounds.x1 = texture_bounds.x0;
					mirrored_position.x += (real)width * scale;
					mirrored_position.y += (real)height * scale;
					new_hud_draw_bitmap(mirrored_position, (short)width, (short)height, scale, theta, definition->bitmap.index, bitmap_index, &mirrored_bounds, definition->shader.index);
				}
			}
		}
	}
}

bool new_hud_is_screen_effect_widget_cached(
	long user_index,
	s_new_hud_temporary_user_state *state,
	s_hud_screen_effect_widget_definition const *definition,
	real *input_values)
{
	bool result = true;

	if (definition->fullscreen_shader.index != NONE && definition->bitmap.index != NONE)
	{
		bitmap_group *bitmap_group = bitmap_group_get(definition->bitmap.index);
		long sequence_index = definition->fullscreen_sequence_index;

		if (sequence_index >= 0 && sequence_index < match_assert_return(THIS_FILE, 940, bitmap_group)->sequences.count)
		{
			bitmap_group_sequence *sequence = TAG_BLOCK_GET_ELEMENT(&bitmap_group->sequences, sequence_index, bitmap_group_sequence);

			if (match_assert_return(THIS_FILE, 943, sequence)->sprites.count > 0)
			{
				long sprite_index = 0;

				if (sequence->sprites.count > 1 && new_hud_use_elite_hud(user_index))
				{
					sprite_index = 1;
				}

				bitmap_group_sprite *sprite = TAG_BLOCK_GET_ELEMENT(&sequence->sprites, sprite_index, bitmap_group_sprite);
				bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, sprite->bitmap_index, bitmap_data);

				if (texture_cache_bitmap_high_resolution_important_precache(bitmap) == NULL)
				{
					result = false;
				}
			}
			else if (sequence->bitmap_count > 0)
			{
				long bitmap_offset = 0;

				if (sequence->bitmap_count > 1 && new_hud_use_elite_hud(user_index))
				{
					bitmap_offset = 1;
				}

				bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, sequence->first_bitmap_index + bitmap_offset, bitmap_data);

				if (texture_cache_bitmap_high_resolution_important_precache(bitmap) == NULL)
				{
					result = false;
				}
			}
		}
		else if (sequence_index == 0 && match_assert_return(THIS_FILE, 981, bitmap_group)->sequences.count == 0 && bitmap_group->bitmaps.count > 0)
		{
			bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, 0, bitmap_data);

			if (texture_cache_bitmap_high_resolution_important_precache(bitmap) == NULL)
			{
				result = false;
			}
		}
	}

	return result;
}

void new_hud_draw_screen_effect_widget(
	long user_index,
	s_new_hud_temporary_user_state *state,
	s_hud_screen_effect_widget_definition const *definition,
	real *input_values)
{
	long shader_index = definition->fullscreen_shader.index;

	if (shader_index != NONE)
	{
		long sequence_index = definition->fullscreen_sequence_index;
		long bitmap_index = NONE;
		long width;
		long height;

		if (definition->bitmap.index != NONE)
		{
			bitmap_group *bitmap_group = bitmap_group_get(definition->bitmap.index);

			if (sequence_index >= 0 && sequence_index < match_assert_return(THIS_FILE, 1018, bitmap_group)->sequences.count)
			{
				bitmap_group_sequence *sequence = TAG_BLOCK_GET_ELEMENT(&bitmap_group->sequences, sequence_index, bitmap_group_sequence);

				if (sequence->sprites.count > 0)
				{
					long sprite_index = 0;

					if (sequence->sprites.count > 1 && new_hud_use_elite_hud(user_index))
					{
						sprite_index = 1;
					}

					bitmap_group_sprite *sprite = TAG_BLOCK_GET_ELEMENT(&sequence->sprites, sprite_index, bitmap_group_sprite);
					bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, sprite->bitmap_index, bitmap_data);

					width = match_assert_return(THIS_FILE, 1034, bitmap)->width;
					height = bitmap->height;
					bitmap_index = sprite->bitmap_index;
				}
				else if (sequence->bitmap_count > 0)
				{
					long bitmap_offset = 0;

					if (sequence->bitmap_count > 1 && new_hud_use_elite_hud(user_index))
					{
						bitmap_offset = 1;
					}

					bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, sequence->first_bitmap_index + bitmap_offset, bitmap_data);

					width = match_assert_return(THIS_FILE, 1051, bitmap)->width;
					height = bitmap->height;
					bitmap_index = sequence->first_bitmap_index + bitmap_offset;
				}
			}
			else if (sequence_index == 0 && match_assert_return(THIS_FILE, 1058, bitmap_group)->sequences.count == 0 && bitmap_group->bitmaps.count > 0)
			{
				bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, 0, bitmap_data);

				width = bitmap->width;
				height = bitmap->height;
				bitmap_index = 0;
			}
		}

		{
			real_point2d anchor;

			new_hud_get_anchor_position(definition->anchor, &anchor);
			offset_real_point2d(&anchor, (real)definition->fullscreen_offset.x, (real)definition->fullscreen_offset.y);

			real half_texel_x;
			real half_texel_y;
			half_texel_x = 0.5f / (real)(render.camera.viewport_bounds.x1 - render.camera.viewport_bounds.x0);
			half_texel_y = 0.5f / (real)(render.camera.viewport_bounds.y1 - render.camera.viewport_bounds.y0);

			s_rasterizer_screen_effect_vertex vertices[9];

			set_real_point2d(&vertices[0].position, (real)render.camera.viewport_bounds.x0, (real)render.camera.viewport_bounds.y0);
			set_real_point2d(&vertices[1].position, anchor.x, (real)render.camera.viewport_bounds.y0);
			set_real_point2d(&vertices[2].position, (real)render.camera.viewport_bounds.x1, (real)render.camera.viewport_bounds.y0);
			set_real_point2d(&vertices[3].position, (real)render.camera.viewport_bounds.x0, anchor.y);
			set_real_point2d(&vertices[4].position, anchor.x, anchor.y);
			set_real_point2d(&vertices[5].position, (real)render.camera.viewport_bounds.x1, anchor.y);
			set_real_point2d(&vertices[6].position, (real)render.camera.viewport_bounds.x0, (real)render.camera.viewport_bounds.y1);
			set_real_point2d(&vertices[7].position, anchor.x, (real)render.camera.viewport_bounds.y1);
			set_real_point2d(&vertices[8].position, (real)render.camera.viewport_bounds.x1, (real)render.camera.viewport_bounds.y1);

			set_real_point2d(
				&vertices[0].texcoord,
				1.0f - (anchor.x - (real)render.camera.viewport_bounds.x0) * half_texel_x,
				1.0f - (anchor.y - (real)render.camera.viewport_bounds.y0) * half_texel_y);
			set_real_point2d(
				&vertices[1].texcoord,
				1.0f,
				1.0f - (anchor.y - (real)render.camera.viewport_bounds.y0) * half_texel_y);
			set_real_point2d(
				&vertices[2].texcoord,
				1.0f - ((real)render.camera.viewport_bounds.x1 - anchor.x) * half_texel_x,
				1.0f - (anchor.y - (real)render.camera.viewport_bounds.y0) * half_texel_y);
			set_real_point2d(
				&vertices[3].texcoord,
				1.0f - (anchor.x - (real)render.camera.viewport_bounds.x0) * half_texel_x,
				1.0f);
			set_real_point2d(&vertices[4].texcoord, 1.0f, 1.0f);
			set_real_point2d(
				&vertices[5].texcoord,
				1.0f - ((real)render.camera.viewport_bounds.x1 - anchor.x) * half_texel_x,
				1.0f);
			set_real_point2d(
				&vertices[6].texcoord,
				1.0f - (anchor.x - (real)render.camera.viewport_bounds.x0) * half_texel_x,
				1.0f - ((real)render.camera.viewport_bounds.y1 - anchor.y) * half_texel_y);
			set_real_point2d(
				&vertices[7].texcoord,
				1.0f,
				1.0f - ((real)render.camera.viewport_bounds.y1 - anchor.y) * half_texel_y);
			set_real_point2d(
				&vertices[8].texcoord,
				1.0f - ((real)render.camera.viewport_bounds.x1 - anchor.x) * half_texel_x,
				1.0f - ((real)render.camera.viewport_bounds.y1 - anchor.y) * half_texel_y);

			new_hud_global_shader_data.bitmap_group_index = definition->bitmap.index;
			new_hud_global_shader_data.bitmap_index = bitmap_index;
			csmemcpy(new_hud_global_shader_data.input_values, input_values, sizeof(real) * k_hud_widget_input_count);

			rasterizer_screen_effect_draw(shader_index, input_values, 3, 3, vertices);
		}
	}
}

void new_hud_draw_emblem_in_rect(
	rectangle2d *rect,
	long shader_index,
	long bitmap_group_index,
	long bitmap_index,
	long player_index,
	real alpha)
{
	if (shader_index != NONE && bitmap_group_index != NONE && player_index != NONE && alpha > 0.0f)
	{
		real_rectangle2d texture_bounds;
		texture_bounds.x0 = 0.0f;
		texture_bounds.x1 = 1.0f;
		texture_bounds.y0 = 0.0f;
		texture_bounds.y1 = 1.0f;

		real_point2d position;
		position.x = (real)rect->x0;
		position.y = (real)rect->y0;

		new_hud_global_shader_data.input_values[3] = alpha;
		new_hud_global_shader_data.primary_color = *global_real_rgb_red;
		new_hud_global_shader_data.offscreen_amount = 0.0f;
		new_hud_global_shader_data.alpha = alpha;

		set_global_hud_emblem_player_index(player_index);
		new_hud_draw_bitmap(position, rect->x1 - rect->x0, rect->y1 - rect->y0, 1.0f, 0.0f, bitmap_group_index, bitmap_index, &texture_bounds, shader_index);
	}
}

void new_hud_apply_widget_effect(
	long user_index,
	s_new_hud_temporary_user_state *state,
	tag_block const *effects,
	real_point2d *offset,
	real_vector2d *scale,
	real *theta)
{
	if (effects->count != 0)
	{
		s_hud_widget_effect_definition *effect = TAG_BLOCK_GET_ELEMENT(effects, 0, s_hud_widget_effect_definition);

		if (theta != NULL && TEST_BIT(effect->flags, _hud_widget_effect_apply_theta_bit))
		{
			real theta_value = new_hud_get_function_value(NONE, effect->theta.input);
			*theta += effect->theta.function.map_to_output_range(effect->theta.function.evaluate(theta_value, 1.0f));
		}

		if (offset != NULL && TEST_BIT(effect->flags, _hud_widget_effect_apply_offset_bit))
		{
			real x_function_value = new_hud_get_function_value(NONE, effect->horizontal_offset.input);
			real x_offset = effect->horizontal_offset.function.map_to_output_range(effect->horizontal_offset.function.evaluate(x_function_value, 1.0f));
			real y_function_value = new_hud_get_function_value(NONE, effect->vertical_offset.input);
			real y_offset = effect->vertical_offset.function.map_to_output_range(effect->vertical_offset.function.evaluate(y_function_value, 1.0f));

			offset_real_point2d(offset, scale->i * x_offset, scale->j * y_offset);
		}

		if (scale != NULL && TEST_BIT(effect->flags, _hud_widget_effect_apply_scale_bit))
		{
			real horizontal_value = new_hud_get_function_value(NONE, effect->horizontal_scale.input);
			scale->i *= effect->horizontal_scale.function.map_to_output_range(effect->horizontal_scale.function.evaluate(horizontal_value, 1.0f));
			real vertical_value = new_hud_get_function_value(NONE, effect->vertical_scale.input);
			scale->j *= effect->vertical_scale.function.map_to_output_range(effect->vertical_scale.function.evaluate(vertical_value, 1.0f));
		}
	}
}
