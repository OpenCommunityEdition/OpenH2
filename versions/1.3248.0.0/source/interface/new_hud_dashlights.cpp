#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\new_hud_dashlights.cpp"

static real const k_dashlight_pulse_duration = 0.5f;
static real const k_dashlight_fade_duration = 0.66f;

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

void new_hud_pulse_dashlight(
	long user_index,
	long dashlight_index,
	long pulse_count,
	long cancel_dashlight_index)
{
	long duration_ticks = game_seconds_to_ticks_round(k_dashlight_pulse_duration);

	match_assert(THIS_FILE, 264, user_index>=0 && user_index<k_number_of_users);
	match_assert(THIS_FILE, 265, dashlight_index>=0 && dashlight_index<k_hud_dashlight_count);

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
			s_new_hud_dashlight_definition *definition = TAG_BLOCK_GET_ELEMENT(&hud_globals->dashlights, dashlight_index, s_new_hud_dashlight_definition);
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
