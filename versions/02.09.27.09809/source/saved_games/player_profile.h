#ifndef __PLAYER_PROFILE_H__
#define __PLAYER_PROFILE_H__
#pragma once

/* ---------- headers */

#include "game/campaign.h"
#include "game/player_training.h"
#include "input/controllers.h"
#include "main/levels.h"
#include "math/color_math.h"
#include "memory/static_arrays.h"
#include "objects/object_constants.h"

/* ---------- constants */

enum
{
	k_maximum_player_profile_name_length = 32,
	k_player_profile_gamertag_length = 16,

	k_number_of_foreground_emblems = 64,
	k_number_of_background_emblems = 32,

	k_default_look_sensitivity = 3
};

enum e_player_color_index
{
	_player_color_none = NONE,
	_player_color_first = 0,
	_player_color_00 = _player_color_first,
	_player_color_01,
	_player_color_02,
	_player_color_03,
	_player_color_04,
	_player_color_05,
	_player_color_06,
	_player_color_07,
	_player_color_08,
	_player_color_09,
	_player_color_10,
	_player_color_11,
	_player_color_12,
	_player_color_13,
	_player_color_14,
	_player_color_15,
	_player_color_16,
	_player_color_17,
	k_player_color_index_count,

	k_default_primary_color = _player_color_10,
	k_default_secondary_color = _player_color_00,
	k_default_tertiary_color = _player_color_00,
	k_default_quaternary_color = _player_color_10
};

enum e_player_character_type
{
	_player_character_type_none = NONE,
	_player_character_type_masterchief = 0,
	_player_character_type_dervish,
	_player_character_type_spartan,
	_player_character_type_elite,
	k_player_character_type_count
};

/* s_emblem_info.flags */
enum e_emblem_info_flags
{
	_emblem_info_flag_alternate_foreground_channel_off = 0,
	_emblem_info_flag_flip_foreground,
	_emblem_info_flag_flip_background,
	_emblem_info_flag_always_visible,
	k_emblem_info_flags_count
};

/* s_controller_settings.flags */
enum e_controller_settings_flags
{
	_controller_settings_flag_invert_look = 0,
	_controller_settings_flag_vibration_disabled,
	_controller_settings_flag_flight_invert_look,
	_controller_settings_flag_autolevel,
	k_controller_settings_flags_count = 5
};

/* s_player_profile.flags */
enum e_profile_flags
{
	_profile_flag_guest = 0,
	_profile_flag_saved_a_solo_level,
	k_profile_flags_count
};

enum e_subtitle_setting
{
	_subtitle_setting_automatic = 0,
	_subtitle_setting_enabled,
	_subtitle_setting_disabled,
	k_subtitle_setting_count
};

enum e_voice_mask
{
	_voice_mask_none = 0,
	_voice_mask_anonymous,
	k_voice_mask_count
};

enum e_voice_output_setting
{
	_voice_output_setting_default = 0,
	_voice_output_setting_speakers,
	_voice_output_setting_headset,
	_voice_output_setting_disabled,
	k_voice_output_setting_count
};

/* ---------- forward declarations */

enum e_network_game_hopper;
struct s_saved_game_io_completion;

/* ---------- types */

typedef c_enum<e_player_color_index, char, _player_color_none, k_player_color_index_count> c_player_color_index;
typedef c_enum<e_player_character_type, char, _player_character_type_none, k_player_character_type_count> c_player_character_type;

struct s_emblem_info
{
	byte foreground_emblem_index;
	byte background_emblem_index;
	c_flags_no_init<e_emblem_info_flags, byte, k_emblem_info_flags_count> flags;
	byte pad3;
};

struct s_player_appearance
{
	c_player_color_index change_color_index[k_object_change_color_count];
	c_player_character_type player_character_type;
	s_emblem_info emblem_info;
	byte unknown9;                                /* no array: the functions with one of these on the stack have no security cookie */
	byte unknownA;
	byte unknownB;
	long unknownC;
};

struct s_controller_settings
{
	c_flags_no_init<e_controller_settings_flags, unsigned long, k_controller_settings_flags_count> flags;
	byte button_preset;                           /* e_button_preset */
	byte joystick_preset;                         /* e_joystick_preset */
	byte look_sensitivity;
	byte unknown7[13];
};

struct s_player_profile
{
	byte unknown0[4];
	c_flags_no_init<e_profile_flags, unsigned long, k_profile_flags_count> flags;
	wchar_t name[k_maximum_player_profile_name_length];
	char last_used_gamertag[k_player_profile_gamertag_length];
	byte unknown58[4];
	e_map_id last_campaign_level;
	byte unknown60[132];
	e_network_game_hopper last_used_hopper;
	byte unknownE8[4];
	c_static_array<e_map_id, k_campaign_difficulty_levels_count> completed_solo_levels;
	s_controller_settings controller_settings;
	byte unknown110[8];
	s_player_appearance appearance;
	s_player_training_profile_data training_profile_data;
	e_voice_mask voice_mask;
	e_voice_output_setting voice_output_setting;
	bool appear_offline;
	c_enum<e_subtitle_setting, byte, _subtitle_setting_automatic, k_subtitle_setting_count> subtitle_setting;
	byte unknown152[142];
};

/* ---------- prototypes */

void player_profiles_initialize(void);
void player_profiles_dispose(void);
void player_profiles_enumerate_available_to_controller(e_controller_index controller_index, word *profile_count, long *const profile_indices, bool include_defaults);
long player_profile_new(e_controller_index controller_index, wchar_t *const new_profile_name);
bool player_profile_get(long player_profile_index, s_player_profile *profile);
bool player_profile_get_by_name(wchar_t const *saved_game_file_name, s_player_profile *profile, long *out_player_profile_index);
bool player_profile_save_blocking(long player_profile_index, s_player_profile *profile);
bool player_profile_save_nonblocking(long player_profile_index, s_player_profile *profile, s_saved_game_io_completion *in_out_io_completion);
real_argb_color player_profile_get_argb_color(long index);
long player_profile_number_of_available_primary_colors(void);
real_rgb_color player_profile_get_rgb_color(long index);
long player_profile_get_random_good_color(void);
long player_profile_get_random_color(void);
void player_profile_get_highest_completed_solo_level(s_player_profile const *profile, e_map_id *out_map_id, e_campaign_difficulty_level *out_difficulty);
void player_profile_create_from_command_line(char const *name, short foreground_emblem_index, short background_emblem_index, bool alternate_foreground_channel_off, bool flip_foreground, bool flip_background);
void player_profile_create_and_corrupt_from_command_line(char const *name);
void player_profile_initialize_default(s_player_profile *out_profile);
void player_profile_get_default_appearance(s_player_appearance *out_appearance);

#endif // __PLAYER_PROFILE_H__
