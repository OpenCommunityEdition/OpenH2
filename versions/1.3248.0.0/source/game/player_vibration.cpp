#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\player_vibration.cpp"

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

/* ---------- globals */

static rumble_global_data *vibration_globals;

/* ---------- public code */

void rumble_player_clear_scripted_effect(void)
{
	vibration_globals->scripted_rumble.scale = 0.0f;
	vibration_globals->scripted_rumble.left_frequency = 0.0f;
	vibration_globals->scripted_rumble.right_frequency = 0.0f;
}

void rumble_player_set_scripted_values(real left, real right)
{
	vibration_globals->scripted_rumble.left_frequency = left;
	vibration_globals->scripted_rumble.right_frequency = right;
}

void rumble_player_set_scripted_scale(real scale)
{
	vibration_globals->scripted_rumble.scale = scale;
}

__declspec(noinline) inline player_rumble_datum *rumble_get(long user_index)
{
	match_assert(THIS_FILE, 74, vibration_globals);
	match_assert(THIS_FILE, 75, user_index>=0 && user_index<k_number_of_users);

	return &vibration_globals->player_rumble_data[user_index];
}

void rumble_player_continuous(long user_index, real low_frequency_strength, real high_frequency_strength)
{
	player_rumble_datum *rumble_datum = rumble_get(user_index);

	rumble_datum->left_frequency_continuous = low_frequency_strength;
	rumble_datum->right_frequency_continuous = high_frequency_strength;
}

void rumble_initialize(void)
{
	vibration_globals = (rumble_global_data *)game_state_malloc("vibration", NULL, sizeof(rumble_global_data));
}

void rumble_dispose(void)
{
}
