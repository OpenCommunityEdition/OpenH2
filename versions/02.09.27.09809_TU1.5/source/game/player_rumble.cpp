/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "game/player_rumble.h"
#include "game/players.h"
#include "input/input_xbox.h"
#include "interface/user_interface_controller.h"
#include "main/main.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/damage_effect_definitions.h"
#include "saved_games/game_state.h"
#include "simulation/simulation.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\game\\player_rumble.cpp"

enum
{
	k_maximum_rumble_impulses = 8
};

/* ---------- types */

struct rumble_data
{
	word left_frequency;
	word right_frequency;
};

struct player_rumble_impulse
{
	long damage_response_index;
	long class_index;
	real rumble_scale;
};

struct player_rumble_datum
{
	player_rumble_impulse impulse[k_maximum_rumble_impulses];
	real time_elapsed[k_maximum_rumble_impulses];
	real left_frequency_continuous;
	real right_frequency_continuous;
};

struct scripted_rumble_datum
{
	real left_frequency;
	real right_frequency;
	real scale;
};

struct rumble_global_data
{
	player_rumble_datum player_rumble_data[k_number_of_users];
	scripted_rumble_datum scripted_rumble;
};

/* ---------- prototypes */

player_rumble_datum *rumble_get(long user_index);
static rumble_data rumble_calculate(player_rumble_datum *datum);

/* ---------- globals */

static rumble_global_data *rumble_globals;

/* ---------- public code */

void rumble_initialize(void)
{
	rumble_globals = (rumble_global_data *)game_state_malloc("rumble", NULL, sizeof(rumble_global_data));
}

void rumble_dispose(void)
{
}

void rumble_initialize_for_new_map(void)
{
	csmemset(rumble_globals, 0, sizeof(rumble_global_data));

	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		player_rumble_datum *datum = &rumble_globals->player_rumble_data[user_index];

		for (long impulse_index = 0; impulse_index < k_maximum_rumble_impulses; impulse_index++)
		{
			datum->impulse[impulse_index].damage_response_index = NONE;
			datum->impulse[impulse_index].class_index = NONE;
			datum->impulse[impulse_index].rumble_scale = 1.0f;
		}
	}
}

void rumble_dispose_from_old_map(void)
{
	rumble_clear_all_now();
}

void rumble_player_clear_scripted_effect(void)
{
	rumble_globals->scripted_rumble.scale = 0.0f;
	rumble_globals->scripted_rumble.left_frequency = 0.0f;
	rumble_globals->scripted_rumble.right_frequency = 0.0f;
}

void rumble_player_set_scripted_values(real left, real right)
{
	rumble_globals->scripted_rumble.left_frequency = left;
	rumble_globals->scripted_rumble.right_frequency = right;
}

void rumble_player_set_scripted_scale(real scale)
{
	rumble_globals->scripted_rumble.scale = scale;
}

void rumble_update(real dt)
{
	bool vibration_updated[k_number_of_controllers];

	csmemset(vibration_updated, 0, sizeof(vibration_updated));

	if (main_time_halted() || simulation_starting_up())
	{
	}
	else
	{
		for (long user_index = 0; user_index < k_number_of_users; user_index++)
		{
			player_rumble_datum *rumble_datum = rumble_get(user_index);
			rumble_data vibration = rumble_calculate(rumble_datum);
			long player_index = player_index_from_user_index(user_index);

			for (long impulse_index = 0; impulse_index < k_maximum_rumble_impulses; impulse_index++)
			{
				rumble_datum->time_elapsed[impulse_index] += dt;
			}

			if (player_index != NONE)
			{
#ifdef OPENH2_NATIVE
				/* port: only send feedback while the user and controller still belong to this player. */
				player_datum *player = (player_datum *)datum_try_and_get_unsafe(player_data, player_index);
				if (!player || player->user_index != user_index || !VALID_INDEX(player->controller_index, k_number_of_controllers) ||
					player_index_from_controller_index(player->controller_index) != player_index)
					continue;
#else
				player_datum *player = player_get(player_index);
#endif

				if (player->controller_index != NONE && user_interface_controller_get_rumble_enabled(player->controller_index))
				{
					input_set_gamepad_rumbler_state((short)player->controller_index, vibration.left_frequency, vibration.right_frequency);
					match_assert(THIS_FILE, 186, player->controller_index>=0 && player->controller_index<k_number_of_controllers);
					vibration_updated[player->controller_index] = true;
				}
			}
		}
	}

	for (long controller_index = 0; controller_index < k_number_of_controllers; controller_index++)
	{
		if (!vibration_updated[controller_index])
		{
			input_set_gamepad_rumbler_state((short)controller_index, 0, 0);
		}
	}
}

inline player_rumble_datum *rumble_get(long user_index)
{
	match_assert(THIS_FILE, 68, rumble_globals);
	match_assert(THIS_FILE, 69, user_index>=0 && user_index<k_number_of_users);

	return &rumble_globals->player_rumble_data[user_index];
}

void rumble_player_impulse(long user_index, long damage_response_index, long class_index, real scale)
{
	if (damage_response_index != NONE && class_index != NONE)
	{
		player_rumble_datum *rumble_datum = rumble_get(user_index);
		long replaced_impulse_index = 0;
		real largest_timestamp = rumble_datum->time_elapsed[0];

		for (unsigned long impulse_index = 1; impulse_index < NUMBEROF(rumble_datum->time_elapsed); impulse_index++)
		{
			if (rumble_datum->time_elapsed[impulse_index] > largest_timestamp)
			{
				replaced_impulse_index = impulse_index;
				largest_timestamp = rumble_datum->time_elapsed[impulse_index];
			}
		}

		rumble_datum->impulse[replaced_impulse_index].damage_response_index = damage_response_index;
		rumble_datum->impulse[replaced_impulse_index].class_index = class_index;
		rumble_datum->impulse[replaced_impulse_index].rumble_scale = scale;
		rumble_datum->time_elapsed[replaced_impulse_index] = 0.0f;
	}
}

void rumble_player_clear(long user_index)
{
	player_rumble_datum *rumble_datum = rumble_get(user_index);

	csmemset(rumble_datum, 0, sizeof(player_rumble_datum));

	for (long impulse_index = 0; impulse_index < k_maximum_rumble_impulses; impulse_index++)
	{
		rumble_datum->impulse[impulse_index].damage_response_index = NONE;
		rumble_datum->impulse[impulse_index].class_index = NONE;
		rumble_datum->impulse[impulse_index].rumble_scale = 1.0f;
	}
}

void rumble_clear_all_now(void)
{
	csmemset(rumble_globals, 0, sizeof(rumble_global_data));

	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		player_rumble_datum *datum = &rumble_globals->player_rumble_data[user_index];

		for (long impulse_index = 0; impulse_index < k_maximum_rumble_impulses; impulse_index++)
		{
			datum->impulse[impulse_index].damage_response_index = NONE;
			datum->impulse[impulse_index].class_index = NONE;
			datum->impulse[impulse_index].rumble_scale = 1.0f;
		}
	}

	for (long gamepad_index = 0; gamepad_index < k_number_of_controllers; gamepad_index++)
	{
		input_set_gamepad_rumbler_state((short)gamepad_index, 0, 0);
	}
}

void rumble_player_continuous(long user_index, real low_frequency_strength, real high_frequency_strength)
{
	player_rumble_datum *rumble_datum = rumble_get(user_index);

	rumble_datum->left_frequency_continuous = low_frequency_strength;
	rumble_datum->right_frequency_continuous = high_frequency_strength;
}

/* ---------- private code */

static rumble_data rumble_calculate(player_rumble_datum *datum)
{
	rumble_data result;
	real magnitudes[NUMBER_OF_RUMBLE_FREQUENCIES];

	magnitudes[_rumble_frequency_low] = datum->left_frequency_continuous;
	magnitudes[_rumble_frequency_high] = datum->right_frequency_continuous;

	for (long impulse_index = 0; impulse_index < k_maximum_rumble_impulses; impulse_index++)
	{
		if (datum->impulse[impulse_index].damage_response_index != NONE && datum->impulse[impulse_index].class_index != NONE)
		{
			s_damage_effect_definition *damage_effect_definition = damage_effect_definition_get(datum->impulse[impulse_index].damage_response_index);
			real time_elapsed = datum->time_elapsed[impulse_index];

			if (datum->impulse[impulse_index].class_index >= 0 && datum->impulse[impulse_index].class_index < damage_effect_definition->player_responses.count)
			{
				s_damage_effect_player_response_definition *rumble = TAG_BLOCK_GET_ELEMENT(&damage_effect_definition->player_responses, datum->impulse[impulse_index].class_index, s_damage_effect_player_response_definition);

				for (long frequency_index = 0; frequency_index < NUMBER_OF_RUMBLE_FREQUENCIES; frequency_index++)
				{
					s_rumble_frequency_definition *frequency = &rumble->rumble.rumble_frequencies[frequency_index];

					if (frequency->time_period_in_seconds > time_elapsed)
					{
						magnitudes[frequency_index] += datum->impulse[impulse_index].rumble_scale * frequency->rumble_function.evaluate(PIN(time_elapsed / frequency->time_period_in_seconds, 0.0f, 1.0f), 1.0f);
					}
				}
			}
		}
	}

	if (rumble_globals->scripted_rumble.scale != 0.0f)
	{
		magnitudes[_rumble_frequency_low] += rumble_globals->scripted_rumble.left_frequency * rumble_globals->scripted_rumble.scale;
		magnitudes[_rumble_frequency_high] += rumble_globals->scripted_rumble.right_frequency * rumble_globals->scripted_rumble.scale;
	}

	result.left_frequency = (word)real_to_long_round(PIN(magnitudes[_rumble_frequency_low] * UNSIGNED_SHORT_MAX, 0.0f, UNSIGNED_SHORT_MAX));
	result.right_frequency = (word)real_to_long_round(PIN(magnitudes[_rumble_frequency_high] * UNSIGNED_SHORT_MAX, 0.0f, UNSIGNED_SHORT_MAX));

	return result;
}
