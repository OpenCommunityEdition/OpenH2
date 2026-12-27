#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\new_hud_draw.cpp"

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

static void new_hud_get_bitmap_widget_bitmap_data(
	long user_index,
	s_new_hud_temporary_user_state *state,
	s_hud_bitmap_widget_definition const *definition,
	long *out_bitmap_index,
	long *out_width,
	long *out_height,
	real_rectangle2d *out_texture_bounds);

/* ---------- globals */

shader_extern_info g_shader_extern_info;
real new_hud_screen_scale = 1.0f;
real new_hud_scale = 0.8f;

/* ---------- code */

/* new in 2007, and so is its name */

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

	match_assert(THIS_FILE, 620, valid_real(out_value));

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
			bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 756, group)->bitmaps, bitmap_index, bitmap_data);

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

		if (sequence_index >= 0 && sequence_index < match_assert_return(THIS_FILE, 1166, bitmap_group)->sequences.count)
		{
			bitmap_group_sequence *sequence = TAG_BLOCK_GET_ELEMENT(&bitmap_group->sequences, sequence_index, bitmap_group_sequence);

			if (match_assert_return(THIS_FILE, 1169, sequence)->sprites.count > 0)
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
		else if (sequence_index == 0 && match_assert_return(THIS_FILE, 1207, bitmap_group)->sequences.count == 0 && bitmap_group->bitmaps.count > 0)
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

shader_extern_info *new_hud_get_shader_extern_info(void)
{
	return &g_shader_extern_info;
}
