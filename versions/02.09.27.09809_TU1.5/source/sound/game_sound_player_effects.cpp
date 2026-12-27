/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "math/real_math.h"
#include "objects/damage_effect_definitions.h"
#include "saved_games/game_state.h"
#include "sound/game_sound.h"
#include "sound/game_sound_player_effects.h"
#include "sound/platform_sound_effect_definitions.h"
#include "sound/platform_sound_effect_postprocess_xbox.h"
#include "sound/sound_dsound_xbox.h"
#include "sound/sound_effect_manager.h"
#include "sound/sound_manager.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\sound\\game_sound_player_effects.cpp"

enum e_game_sound_effect_type
{
	_game_sound_effect_impulse_damage = 0,
	_game_sound_effect_scripted,
	k_number_of_game_sound_effects
};

/* ---------- types */

struct s_game_sound_effect_datum
{
	bool valid;
	long sound_effect_index;
	real time_elapsed;
	union
	{
		struct
		{
			long damage_effect_definition_index;
			long response_index;
		} impulse;
		struct
		{
			string_id effect_id;
			real scale;
		} scripted;
	};
};

struct s_game_sound_player_effects_globals
{
	s_game_sound_effect_datum sound_effects[k_number_of_game_sound_effects];
};

/* ---------- prototypes */

static void game_sound_player_effects_set_global_low_frequency_input(e_game_sound_effect_type effect_type, long playback_designator);
static void game_sound_player_effects_continuous_start(string_id effect_label, real scale);
static void game_sound_player_effects_continuous_set_scale(string_id effect_label, real scale);

/* ---------- globals */

s_game_sound_player_effects_globals *g_game_sound_player_effects_globals;

/* ---------- code */

void game_sound_player_effects_initialize(void)
{
	g_game_sound_player_effects_globals = (s_game_sound_player_effects_globals *)game_state_malloc("game sound player effects globals", NULL, sizeof(s_game_sound_player_effects_globals));
}

void game_sound_player_effects_dispose(void)
{
}

void game_sound_player_effects_initialize_for_new_map(void)
{
	csmemset(g_game_sound_player_effects_globals, 0, sizeof(s_game_sound_player_effects_globals));
}

void game_sound_player_effects_dispose_from_old_map(void)
{
}

void game_sound_player_effects_handle_tag_reload(void)
{
	game_sound_player_effects_restore();
}

void game_sound_player_effects_restore(void)
{
	for (long sound_effect_index = 0; sound_effect_index < k_number_of_game_sound_effects; sound_effect_index++)
	{
		s_game_sound_effect_datum const *effect_datum = &g_game_sound_player_effects_globals->sound_effects[sound_effect_index];

		if (effect_datum->valid)
		{
			long playback_designator = NONE;

			switch (sound_effect_index)
			{
			case _game_sound_effect_impulse_damage:
			{
				s_damage_effect_definition const *damage_effect = (s_damage_effect_definition const *)tag_get(DAMAGE_EFFECT_DEFINITION_TAG, effect_datum->impulse.damage_effect_definition_index);
				s_damage_effect_player_response_definition const *player_response = TAG_BLOCK_GET_ELEMENT(&damage_effect->player_responses, effect_datum->impulse.response_index, s_damage_effect_player_response_definition const);

				playback_designator = game_sound_find_platform_playback_by_label(player_response->sound_effect.effect_id);
				break;
			}

			case _game_sound_effect_scripted:
				playback_designator = game_sound_find_platform_playback_by_label(effect_datum->scripted.effect_id);
				break;

			default:
				match_vassert(THIS_FILE, 118, false, "unknown game sound effect type being restored");
				break;
			}

			game_sound_player_effects_set_global_low_frequency_input((e_game_sound_effect_type)sound_effect_index, playback_designator);
		}
	}

	game_sound_player_effects_update(0.0f);
}

void game_sound_player_effects_update(real dt)
{
	s_platform_sound_global_effect_submit_parameters global_submit_parameters = { 0 };

	for (long sound_effect_index = 0; sound_effect_index < k_number_of_game_sound_effects; sound_effect_index++)
	{
		s_game_sound_effect_datum *effect_datum = &g_game_sound_player_effects_globals->sound_effects[sound_effect_index];

		if (effect_datum->valid)
		{
			bool stop_effect = false;
			long playback_designator = NONE;
			real scale;

			switch (sound_effect_index)
			{
			case _game_sound_effect_impulse_damage:
			{
				s_damage_effect_definition const *damage_effect = (s_damage_effect_definition const *)tag_get(DAMAGE_EFFECT_DEFINITION_TAG, effect_datum->impulse.damage_effect_definition_index);
				s_damage_effect_player_response_definition const *player_response = TAG_BLOCK_GET_ELEMENT(&damage_effect->player_responses, effect_datum->impulse.response_index, s_damage_effect_player_response_definition const);
				real input = effect_datum->time_elapsed / MAX(player_response->sound_effect.effect_time, 0.001f);

				scale = player_response->sound_effect.scale_function.evaluate_and_map_to_output_range(input, 0.0f);
				playback_designator = game_sound_find_platform_playback_by_label(player_response->sound_effect.effect_id);
				stop_effect = effect_datum->time_elapsed > player_response->sound_effect.effect_time;
				break;
			}

			case _game_sound_effect_scripted:
				scale = effect_datum->scripted.scale;
				playback_designator = game_sound_find_platform_playback_by_label(effect_datum->scripted.effect_id);
				break;

			default:
				match_vassert(THIS_FILE, 165, false, "unknown game sound effect type being updated");
				break;
			}

			if (effect_datum->sound_effect_index != NONE)
			{
				sound_effect_manager_set_scale_manual(effect_datum->sound_effect_index, scale);
			}

			{
				s_platform_sound_playback_definition const *effect_playback = game_sound_get_platform_playback_definition(NONE, playback_designator);

				if (effect_playback != NULL)
				{
					s_platform_sound_global_effect_submit_parameters local_submit_parameters = { 0 };
					s_platform_sound_effect_input_parameters input_parameters;

					input_parameters.inputs[_platform_sound_effect_input_zero] = 0.0f;
					input_parameters.inputs[_platform_sound_effect_input_time] = effect_datum->time_elapsed;
					input_parameters.inputs[_platform_sound_effect_input_scale] = scale;
					input_parameters.inputs[_platform_sound_effect_input_rolloff] = 1.0f;
					input_parameters.local_position = *global_origin3d;

					platform_sound_build_global_playback_submit_parameters(playback_designator, &input_parameters, &local_submit_parameters);

					if (local_submit_parameters.dsp_effect_size > 0)
					{
						global_submit_parameters = local_submit_parameters;
					}
				}
			}

			effect_datum->time_elapsed = effect_datum->time_elapsed + dt;

			if (stop_effect)
			{
				if (effect_datum->sound_effect_index != NONE)
				{
					sound_effect_manager_stop_manual(effect_datum->sound_effect_index);
				}

				effect_datum->valid = false;
			}
		}
	}

	platform_sound_set_global_playback_parameters(&global_submit_parameters);
}

void game_sound_player_effects_start_impulse(long damage_effect_definition_index, long response_index)
{
	s_damage_effect_definition const *damage_effect = (s_damage_effect_definition const *)tag_get(DAMAGE_EFFECT_DEFINITION_TAG, damage_effect_definition_index);
	s_damage_effect_player_response_definition const *player_response = TAG_BLOCK_GET_ELEMENT(&damage_effect->player_responses, response_index, s_damage_effect_player_response_definition const);
	long playback_designator = game_sound_find_platform_playback_by_label(player_response->sound_effect.effect_id);

	if (playback_designator != NONE)
	{
		s_game_sound_effect_datum *impulse_effect_datum = &g_game_sound_player_effects_globals->sound_effects[_game_sound_effect_impulse_damage];

		if (impulse_effect_datum->valid && impulse_effect_datum->sound_effect_index != NONE)
		{
			sound_effect_manager_stop_manual(impulse_effect_datum->sound_effect_index);
		}

		real scale = player_response->sound_effect.scale_function.evaluate_and_map_to_output_range(0.0f, 0.0f);

		impulse_effect_datum->valid = true;
		impulse_effect_datum->sound_effect_index = sound_effect_manager_create_manual(playback_designator, scale, FLAG(_sound_playback_bypass_global_effects_bit));
		impulse_effect_datum->time_elapsed = 0.0f;
		impulse_effect_datum->impulse.damage_effect_definition_index = damage_effect_definition_index;
		impulse_effect_datum->impulse.response_index = response_index;

		game_sound_player_effects_set_global_low_frequency_input(_game_sound_effect_impulse_damage, playback_designator);
	}
}

static void game_sound_player_effects_set_global_low_frequency_input(e_game_sound_effect_type effect_type, long playback_designator)
{
	if (playback_designator != NONE && IN_RANGE(effect_type, 0, k_number_of_game_sound_effects - 1))
	{
		s_platform_sound_low_frequency_output_definition low_frequency_output;

		platform_sound_build_low_frequency_output(NONE, playback_designator, &low_frequency_output);
		low_frequency_output.oscillator_index = (short)effect_type;
		platform_sound_set_low_frequency_effect_input(&low_frequency_output);
	}
}

void scripted_game_sound_player_effects_set_global_effect(string_id effect_name, real scale)
{
	game_sound_player_effects_continuous_start(effect_name, scale);
}

static void game_sound_player_effects_continuous_start(string_id effect_label, real scale)
{
	long playback_designator = game_sound_find_platform_playback_by_label(effect_label);

	if (playback_designator != NONE)
	{
		s_game_sound_effect_datum *scripted_effect_datum = &g_game_sound_player_effects_globals->sound_effects[_game_sound_effect_scripted];

		if (scripted_effect_datum->valid && scripted_effect_datum->sound_effect_index != NONE)
		{
			sound_effect_manager_stop_manual(scripted_effect_datum->sound_effect_index);
		}

		/* This hides the parameter: an effect always starts at full scale. */
		real scale = 1.0f;

		scripted_effect_datum->valid = true;
		scripted_effect_datum->sound_effect_index = sound_effect_manager_create_manual(playback_designator, scale, FLAG(_sound_playback_bypass_global_effects_bit));
		scripted_effect_datum->time_elapsed = 0.0f;
		scripted_effect_datum->scripted.effect_id = effect_label;
		scripted_effect_datum->scripted.scale = scale;

		game_sound_player_effects_set_global_low_frequency_input(_game_sound_effect_scripted, playback_designator);
	}
}

void scripted_game_sound_player_effects_set_global_effect_scale(string_id effect_name, real scale)
{
	game_sound_player_effects_continuous_set_scale(effect_name, scale);
}

static void game_sound_player_effects_continuous_set_scale(string_id effect_label, real scale)
{
	s_game_sound_effect_datum *scripted_effect_datum = &g_game_sound_player_effects_globals->sound_effects[_game_sound_effect_scripted];

	if (scripted_effect_datum->valid && scripted_effect_datum->scripted.effect_id == effect_label)
	{
		scripted_effect_datum->scripted.scale = scale;
	}
}
