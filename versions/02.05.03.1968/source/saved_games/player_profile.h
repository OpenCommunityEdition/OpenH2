#ifndef __PLAYER_PROFILE_H__
#define __PLAYER_PROFILE_H__
#pragma once

/* ---------- headers */

#include "game/campaign.h"
#include "input/controllers.h"
#include "math/color_math.h"
#include "memory/static_arrays.h"
#include "objects/object_constants.h"

/* ---------- constants */

enum
{
	k_maximum_player_profile_name_length = 12,
	k_player_profile_single_player_level_count = 16,
	k_number_of_default_profiles = 2,

	k_default_look_sensitivity = 3
};

/* player_profile.flags; the high byte is the index of a default profile */
enum e_profile_flags
{
	_profile_is_default_bit = 0,
	k_profile_flags_count
};

/* ---------- forward declarations */

struct player_profile;

/* ---------- types */

struct s_controller_settings
{
	byte button_preset;                           /* e_button_preset */
	byte joystick_preset;                         /* e_joystick_preset */
	byte look_sensitivity;
	bool invert_look;
	bool vibration_disabled;
	bool flight_stick_aircraft_controls;
	bool autocenter;
	bool ingame_help_disabled;
};

struct player_profile
{
	wchar_t player_name[k_maximum_player_profile_name_length];
	short primary_color_index;
	word flags;                                   /* e_profile_flags */
	char single_player_map_flags[k_player_profile_single_player_level_count];
	short last_single_player_map_played;
	s_controller_settings controller_settings;
};

/* ---------- prototypes */

void player_profiles_initialize(void);
void player_profiles_dispose(void);
void player_profiles_enumerate_available_to_controller(char controller_index, word *profile_count, long *const profile_indices, bool include_default_profiles);
long player_profile_new(char controller_index, wchar_t *const name);
void player_profile_delete(long player_profile_index);
bool player_profile_get(long player_profile_index, player_profile *profile);
void player_profile_save(long player_profile_index, player_profile *profile);
real_argb_color player_profile_get_argb_color(long index);
word player_profile_number_of_available_primary_colors(void);
real_rgb_color player_profile_get_rgb_color(long index);
long player_profile_get_random_good_color(void);
long player_profile_get_random_color(void);
void player_profile_save_last_level_played(char controller_index, long level);
void player_profile_save_level_completed(char controller_index, long level, long difficulty);
void player_profile_get_highest_completed_solo_level(player_profile *profile, short *level, short *difficulty);
void player_profile_create_from_command_line(char const *name, short look_sensitivity, short primary_color_index, bool invert_look);

#endif // __PLAYER_PROFILE_H__
