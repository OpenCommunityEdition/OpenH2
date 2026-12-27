/*
NEW_HUD_DASHLIGHTS.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "game/game_time.h"
#include "interface/hud.h"
#include "interface/hud_definitions.h"
#include "interface/new_hud.h"
#include "interface/new_hud_dashlights.h"
#include "interface/new_hud_definitions.h"
#include "interface/new_hud_draw.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "render/render.h"
#include "sound/game_sound.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\interface\\new_hud_dashlights.cpp"

static real const k_dashlight_pulse_duration = 0.5f;
static real const k_dashlight_fade_duration = 0.66f;

/* ---------- types */

struct s_hud_dashlight_definition
{
	tag_reference bitmap;
	tag_reference shader;
	short sequence_index;
	word flags;
	tag_reference sound;
};

/* ---------- prototypes */

static real dashlight_fade_from_state(s_new_hud_persistent_dashlight_state const *state, bool for_size);
static real dashlight_size_scale_from_state(s_new_hud_persistent_dashlight_state const *state, bool for_spacing);
static real dashlight_theta_from_state(s_new_hud_persistent_dashlight_state const *state);

/* ---------- public code */

void new_hud_update_user_dashlights(long user_index)
{
	s_new_hud_persistent_user_state *user_state = new_hud_get_persistent_user_state(user_index);

	for (long dashlight_index = 0; dashlight_index < k_hud_dashlight_count; dashlight_index++)
	{
		s_new_hud_persistent_dashlight_state *state = &user_state->dashlights[dashlight_index];

		if (state->pulse_ticks > 0)
		{
			state->pulse_ticks--;
			if (state->pulse_ticks == 0)
			{
				state->pulse_count--;
				if (state->pulse_count > 0)
				{
					state->pulse_ticks = (char)game_seconds_to_ticks_round(k_dashlight_pulse_duration);
				}
				else
				{
					state->fade_ticks = (char)game_seconds_to_ticks_round(k_dashlight_fade_duration);
				}
			}
			else if (state->fade_ticks != 0)
			{
				state->fade_ticks += 2;
				if (game_ticks_to_seconds((real)state->fade_ticks) > k_dashlight_fade_duration)
				{
					state->fade_ticks = 0;
				}
			}
		}
		else if (state->fade_ticks > 0)
		{
			state->fade_ticks--;
		}
	}
}

void new_hud_render_dashlights(long user_index)
{
	s_new_hud_persistent_user_state *user_state = new_hud_get_persistent_user_state(user_index);
	real width = 0.0f;
	unsigned long visible_mask = 0;
	long count = 0;
	long dashlight_index;

	for (dashlight_index = 0; dashlight_index < k_hud_dashlight_count; dashlight_index++)
	{
		s_hud_dashlight_definition *dashlight_definition = TAG_BLOCK_GET_ELEMENT(&hud_globals->dashlights, dashlight_index, s_hud_dashlight_definition);
		s_new_hud_persistent_dashlight_state *dashlight_state = &user_state->dashlights[dashlight_index];

		if (dashlight_definition->bitmap.index != NONE && dashlight_definition->shader.index != NONE && (dashlight_state->pulse_ticks != 0 || dashlight_state->fade_ticks != 0))
		{
			bitmap_group *bitmap = bitmap_group_get(dashlight_definition->bitmap.index);
			long bitmap_index = NONE;
			real sprite_scale = 1.0f;

			if (dashlight_definition->sequence_index >= 0 && dashlight_definition->sequence_index < bitmap->sequences.count)
			{
				bitmap_group_sequence *sequence = TAG_BLOCK_GET_ELEMENT(&bitmap->sequences, dashlight_definition->sequence_index, bitmap_group_sequence);
				bitmap_index = sequence->first_bitmap_index;
				if (sequence->sprites.count > 0)
				{
					bitmap_group_sprite *sprite = TAG_BLOCK_GET_ELEMENT(&sequence->sprites, 0, bitmap_group_sprite);
					sprite_scale = sprite->bounds.x1 - sprite->bounds.x0;
				}
			}
			else if (dashlight_definition->sequence_index == 0 && bitmap->sequences.count == 0 && bitmap->bitmaps.count > 0)
			{
				bitmap_index = 0;
			}

			if (bitmap_index != NONE)
			{
				bitmap_data *bm = TAG_BLOCK_GET_ELEMENT(&bitmap->bitmaps, bitmap_index, bitmap_data);
				real element_width = (real)bm->width * sprite_scale;

				SET_BIT(visible_mask, dashlight_index, true);
				count++;
				width += dashlight_size_scale_from_state(dashlight_state, true) * element_width;
			}
		}
	}

	{
		real_point2d position;
		new_hud_get_anchor_position(_hud_widget_anchor_crosshair, &position);
		offset_real_point2d(&position, -width * 0.5f, 50.0f);

		for (dashlight_index = 0; dashlight_index < k_hud_dashlight_count; dashlight_index++)
		{
			s_hud_dashlight_definition *dashlight_definition = TAG_BLOCK_GET_ELEMENT(&hud_globals->dashlights, dashlight_index, s_hud_dashlight_definition);
			s_new_hud_persistent_dashlight_state *dashlight_state = &user_state->dashlights[dashlight_index];

			if (TEST_BIT(visible_mask, dashlight_index))
			{
				bitmap_group *bitmap = bitmap_group_get(dashlight_definition->bitmap.index);
				long bitmap_index = NONE;
				real_rectangle2d texture_bounds;
				set_real_rectangle2d(&texture_bounds, 0.0f, 1.0f, 0.0f, 1.0f);

				if (dashlight_definition->sequence_index >= 0 && dashlight_definition->sequence_index < bitmap->sequences.count)
				{
					bitmap_group_sequence *sequence = TAG_BLOCK_GET_ELEMENT(&bitmap->sequences, dashlight_definition->sequence_index, bitmap_group_sequence);
					bitmap_index = sequence->first_bitmap_index;
					if (sequence->sprites.count > 0)
					{
						bitmap_group_sprite *sprite = TAG_BLOCK_GET_ELEMENT(&sequence->sprites, 0, bitmap_group_sprite);
						texture_bounds = sprite->bounds;
					}
				}
				else if (dashlight_definition->sequence_index == 0 && bitmap->sequences.count == 0 && bitmap->bitmaps.count > 0)
				{
					bitmap_index = 0;
				}

				if (bitmap_index != NONE)
				{
					bitmap_data *bitmap_element = TAG_BLOCK_GET_ELEMENT(&bitmap->bitmaps, bitmap_index, bitmap_data);
					real scale = dashlight_size_scale_from_state(dashlight_state, false);
					real offset_scale = dashlight_size_scale_from_state(dashlight_state, true);
					real half_width = (real)bitmap_element->width * 0.5f * (texture_bounds.x1 - texture_bounds.x0);
					real half_height = (real)bitmap_element->height * 0.5f * (texture_bounds.y1 - texture_bounds.y0);

					offset_real_point2d(&position, offset_scale * half_width, 0.0f);

					real_point2d quad[4];
					set_real_point2d(&quad[0], position.x - scale * half_width, position.y - scale * half_height);
					set_real_point2d(&quad[1], position.x + scale * half_width, position.y - scale * half_height);
					set_real_point2d(&quad[2], position.x + scale * half_width, position.y + scale * half_height);
					set_real_point2d(&quad[3], position.x - scale * half_width, position.y + scale * half_height);

					new_hud_global_shader_data.primary_color = *default_hud_color(render.user_index);
					new_hud_global_shader_data.secondary_color = *global_real_rgb_green;
					new_hud_global_shader_data.offscreen_amount = 0.0f;
					new_hud_global_shader_data.theta = dashlight_theta_from_state(dashlight_state);
					new_hud_global_shader_data.alpha = dashlight_fade_from_state(dashlight_state, false) * new_hud_global_shader_data.user_alpha[render.user_index];

					new_hud_draw_bitmap_quad(quad, dashlight_definition->bitmap.index, bitmap_index, &texture_bounds, dashlight_definition->shader.index);

					offset_real_point2d(&position, offset_scale * half_width, 0.0f);
				}
			}
		}
	}
}

void new_hud_pulse_dashlight(
	long user_index,
	long dashlight_index,
	long pulse_count,
	long cancel_dashlight_index)
{
	long duration_ticks = game_seconds_to_ticks_round(k_dashlight_pulse_duration);

	match_assert(THIS_FILE, 262, user_index>=0 && user_index<k_number_of_users);
	match_assert(THIS_FILE, 263, dashlight_index>=0 && dashlight_index<k_hud_dashlight_count);

	s_new_hud_persistent_user_state *user_state = new_hud_get_persistent_user_state(user_index);
	s_new_hud_persistent_dashlight_state *dashlight_state = &user_state->dashlights[dashlight_index];
	long other_dashlight_index;

	for (other_dashlight_index = 0; other_dashlight_index < k_hud_dashlight_count; other_dashlight_index++)
	{
		s_new_hud_persistent_dashlight_state *other_state = &user_state->dashlights[other_dashlight_index];
		if (other_dashlight_index != dashlight_index && other_state->pulse_ticks != 0)
		{
			if (game_ticks_to_seconds((real)other_state->pulse_ticks) < 0.5f * k_dashlight_pulse_duration)
			{
				duration_ticks += other_state->pulse_ticks;
			}
			else
			{
				duration_ticks = other_state->pulse_ticks;
			}
			break;
		}
	}

	if (dashlight_state->pulse_ticks != 0)
	{
		dashlight_state->pulse_count = (char)MAX(pulse_count, dashlight_state->pulse_count);
	}
	else
	{
		if (dashlight_index >= 0 && dashlight_index < hud_globals->dashlights.count)
		{
			s_hud_dashlight_definition *definition = TAG_BLOCK_GET_ELEMENT(&hud_globals->dashlights, dashlight_index, s_hud_dashlight_definition);
			if (definition->sound.index != NONE && dashlight_state->fade_ticks == 0)
			{
				unspatialized_impulse_sound_new(definition->sound.index, 1.0f);
			}
		}

		dashlight_state->pulse_count = (char)pulse_count;
		dashlight_state->pulse_ticks = (char)duration_ticks;
	}

	if (cancel_dashlight_index != NONE)
	{
		s_new_hud_persistent_dashlight_state *cancel_state = &user_state->dashlights[cancel_dashlight_index];
		cancel_state->fade_ticks = 0;
		cancel_state->pulse_count = 0;
		cancel_state->pulse_ticks = 0;
	}
}

/* ---------- private code */

static real dashlight_fade_from_state(s_new_hud_persistent_dashlight_state const *state, bool for_size)
{
	real fade = state->fade_ticks == 0 ? 1.0f : game_ticks_to_seconds((real)state->fade_ticks) / k_dashlight_fade_duration;

	return for_size ? PIN(fade * 2.0, 0.0, 1.0) : PIN((fade - 0.5f) * 2.0, 0.0, 1.0);
}

static real dashlight_size_scale_from_state(s_new_hud_persistent_dashlight_state const *state, bool for_spacing)
{
	real fade = dashlight_fade_from_state(state, true);

	return for_spacing ? fade * 1.0f : 1.0f;
}

static real dashlight_theta_from_state(s_new_hud_persistent_dashlight_state const *state)
{
	real theta = game_ticks_to_seconds((real)state->pulse_ticks) / k_dashlight_pulse_duration;
	return theta;
}
