/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "game/game_engine_util.h"
#include "game/game_globals.h"
#include "game/players.h"
#include "input/controllers.h"
#include "input/input_abstraction.h"
#include "main/licensing.h"
#include "math/random_math.h"
#include "saved_games/game_variant.h"
#include "saved_games/player_profile.h"
#include "saved_games/saved_game_files.h"
#include "scenario/scenario.h"
#include "tag_files/files.h"
#include "tag_files/tag_groups.h"
#include "text/unicode.h"

#include <stdlib.h>
#include <wchar.h>

/* ---------- constants */

/* sapien compiles this file itself, with its full path and /ZI (see match_line_base) */
#ifdef SAPIEN_BUILD
#define THIS_FILE "e:\\h2v\\main\\source\\saved_games\\player_profile.cpp"
#else
#define THIS_FILE "..\\saved_games\\player_profile.cpp"
#endif

enum
{
	k_default_profiles_count = 1,
	k_maximum_command_line_profile_name_length = 128,
	k_number_of_new_profile_colors = 16
};

/* ---------- prototypes */

void build_default_search(s_player_profile_search *search);
static void build_default_profile(s_player_profile *profile, long default_player_profile_index);
static bool player_profile_read(long player_profile_index, s_player_profile *profile);
static void player_profile_fixup(s_player_profile *profile);
static bool player_profile_write(long player_profile_index, s_player_profile *profile);

/* ---------- code */

void player_profiles_initialize(void)
{
}

void player_profiles_dispose(void)
{
}

void build_default_search(s_player_profile_search *search)
{
	match_line_base(64);
	s_game_variant default_variant;
	word profile_count;
	long profile_indices[101];

	match_assert(THIS_FILE, __LINE__Var + 1, search);

	csmemset(search, 0, sizeof(*search));
	search->gametype = _player_profile_search_gametype_all;
	search->specific_variant = false;
	build_default_game_variant(&default_variant, _game_variant_type_slayer);
	wcscpy_s(search->game_variant_name, NUMBEROF(search->game_variant_name), default_variant.name);
	profile_count = NUMBEROF(profile_indices);
	game_variants_enumerate_available_to_controller(_controller0, _saved_game_file_type_game_variant_slayer, &profile_count, profile_indices);
	search->game_variant_index = profile_indices[0];
	search->map_id = _map_id_none;
	search->max_players = 16;
}

void build_default_controls(s_player_profile *profile)
{
	gamepad_input_preferences temp_preferences;

	input_abstraction_get_default_preferences(&temp_preferences, 0, 0, 0, false);
	input_abstraction_preferences_to_controller_settings(&temp_preferences, &profile->controller_settings);
}

void player_profiles_enumerate_available_to_controller(e_controller_index controller_index, word *profile_count, long *const profile_indices, bool include_defaults)
{
	saved_game_files_enumerate_available_to_controller(controller_index, _saved_game_file_type_player_profile, profile_count, profile_indices, include_defaults);
}

long player_profile_new(e_controller_index controller_index, wchar_t *const new_profile_name)
{
	match_line_base(121);
	long player_profile_index = create_enumerated_saved_game_file(_saved_game_file_type_player_profile, controller_index, new_profile_name);

	if (player_profile_index != NONE)
	{
		s_player_profile profile;

		build_default_profile(&profile, 0);
		profile.flags.clear();
		profile.controller_settings.flags.set(_controller_settings_flag_invert_dual_wield, true);
		profile.appearance.change_color_index[_object_change_color_primary].set_raw_value(_random(get_local_random_seed_address(), NULL, THIS_FILE, __LINE__Var + 13) % k_number_of_new_profile_colors);
		profile.appearance.change_color_index[_object_change_color_secondary].set_raw_value(_random(get_local_random_seed_address(), NULL, THIS_FILE, __LINE__Var + 14) % k_number_of_new_profile_colors);
		profile.appearance.change_color_index[_object_change_color_tertiary].set_raw_value(_random(get_local_random_seed_address(), NULL, THIS_FILE, __LINE__Var + 15) % k_number_of_new_profile_colors);
		profile.appearance.change_color_index[_object_change_color_quaternary].set_raw_value(_random(get_local_random_seed_address(), NULL, THIS_FILE, __LINE__Var + 16) % k_number_of_new_profile_colors);
		profile.appearance.emblem_info.foreground_emblem_index = _random(get_local_random_seed_address(), NULL, THIS_FILE, __LINE__Var + 18) % k_number_of_foreground_emblems;
		profile.appearance.emblem_info.background_emblem_index = _random(get_local_random_seed_address(), NULL, THIS_FILE, __LINE__Var + 19) % k_number_of_background_emblems;
		ustrnzcpy(profile.name, new_profile_name, k_maximum_player_profile_name_length);
		profile.completed_solo_levels.set_all(_map_id_none);
		build_default_search(&profile.search);
		build_default_controls(&profile);

		if (player_profile_write(player_profile_index, &profile))
		{
		}
		else
		{
			error(_error_silent, "failed to open newly created player profile");
			delete_enumerated_saved_game_file(player_profile_index);
			player_profile_index = NONE;
		}
	}
	else
	{
		error(_error_silent, "failed to create new player profile");
	}

	return player_profile_index;
}

bool player_profile_get(long player_profile_index, s_player_profile *profile)
{
	match_line_base(173);
	bool success = true;

	match_assert(THIS_FILE, __LINE__Var + 3, profile);

	/* the protection against copies: without a license the profile sometimes cannot be read */
	if (rand() % 20 < 4)
	{
#ifndef TAG_BUILD
		licensing_start_sound_thread();
#endif
		licensing_update();
		if (licensing_get(_licsec_unlicensed))
		{
			if (rand() % 100 < 20)
			{
				success = false;
			}
			player_set_unlicensed(0);
		}
#ifndef TAG_BUILD
		licensing_stop_sound_thread();
#endif
	}

	if (success)
	{
		if (player_profile_index == NONE)
		{
			build_default_profile(profile, 0);
			success = true;
		}
		else
		{
			success = player_profile_read(player_profile_index, profile);
		}
	}

	return success;
}

bool player_profile_get_by_name(wchar_t const *saved_game_file_name, s_player_profile *profile, long *out_player_profile_index)
{
	match_line_base(225);
	bool result = false;
	long profile_indices[k_maximum_enumerated_saved_game_files_any_type_per_memory_unit];
	word number_of_profiles = k_maximum_enumerated_saved_game_files_any_type_per_memory_unit;
	bool include_defaults = true;

	match_assert(THIS_FILE, __LINE__Var + 6, saved_game_file_name!=NULL);

	if (out_player_profile_index)
	{
		*out_player_profile_index = NONE;
	}

	if (*saved_game_file_name)
	{
		player_profiles_enumerate_available_to_controller(k_any_controller, &number_of_profiles, profile_indices, include_defaults);

		for (long index = 0; index < number_of_profiles; index++)
		{
			wchar_t name_buffer[k_saved_game_file_display_name_length];
			wchar_t *name = saved_game_file_get_display_name(profile_indices[index], name_buffer);

			if (ustricmp(name, saved_game_file_name) == 0)
			{
				result = true;

				if (profile)
				{
					result = player_profile_get(profile_indices[index], profile);
				}

				if (result && out_player_profile_index)
				{
					*out_player_profile_index = profile_indices[index];
				}

				break;
			}
		}
	}
	else if (profile)
	{
		build_default_profile(profile, 0);
		result = true;
	}

	return result;
}

bool player_profile_save_blocking(long player_profile_index, s_player_profile *profile)
{
	match_line_base(279);
	match_assert(THIS_FILE, __LINE__Var + 3, profile);

	bool success = player_profile_index != NONE ? player_profile_write(player_profile_index, profile) : false;

	return success;
}

bool player_profile_save_nonblocking(long player_profile_index, s_player_profile *profile, s_saved_game_io_completion *in_out_io_completion)
{
	match_line_base(292);
	match_assert(THIS_FILE, __LINE__Var + 3, profile);
	match_assert(THIS_FILE, __LINE__Var + 4, in_out_io_completion);

	bool success = player_profile_index != NONE ? saved_game_file_write_nonblocking(player_profile_index, profile->name, profile, sizeof(s_player_profile), in_out_io_completion) : false;

	return success;
}

real_argb_color player_profile_get_argb_color(long index)
{
	real_argb_color _argb_color;
	real_rgb_color _rgb_color = player_profile_get_rgb_color(index);

	_argb_color.alpha = 1.0f;
	_argb_color.rgb = _rgb_color;

	return _argb_color;
}

long player_profile_number_of_available_primary_colors(void)
{
	long number_of_colors = 1;

	if (global_scenario_try_and_get())
	{
		s_game_globals *globals = scenario_get_game_globals();

		if (globals->profile_colors.count > 0)
		{
			number_of_colors = globals->profile_colors.count;
		}
	}

	number_of_colors = PIN(number_of_colors, 0, k_player_color_index_count - 1);

	return number_of_colors;
}

real_rgb_color player_profile_get_rgb_color(long index)
{
	real_rgb_color color = *global_real_rgb_white;

	if (global_scenario_try_and_get())
	{
		s_game_globals *globals = scenario_get_game_globals();

		if (index < 0 || index >= globals->profile_colors.count)
		{
			/* not in the game globals */
		}
		else
		{
			color = *TAG_BLOCK_GET_ELEMENT(&globals->profile_colors, index, real_rgb_color);
		}
	}

	return color;
}

long player_profile_get_random_good_color(void)
{
	match_line_base(359);
	long result = _random_range(get_local_random_seed_address(), NULL, THIS_FILE, __LINE__Var + 1, 0, 3);

	return result;
}

long player_profile_get_random_color(void)
{
	match_line_base(368);
	long result = 0;

	if (global_scenario_try_and_get())
	{
		s_game_globals *globals = scenario_get_game_globals();

		result = _random_range(get_local_random_seed_address(), NULL, THIS_FILE, __LINE__Var + 7, 0, (short)globals->profile_colors.count);
	}

	return result;
}

void player_profile_get_highest_completed_solo_level(s_player_profile const *profile, e_map_id *out_map_id, e_campaign_difficulty_level *out_difficulty)
{
	match_line_base(385);
	match_assert(THIS_FILE, __LINE__Var + 1, profile && out_map_id && out_difficulty);

	*out_map_id = _map_id_none;
	*out_difficulty = _campaign_difficulty_level_normal;

	for (e_campaign_difficulty_level difficulty = _campaign_difficulty_level_easy; difficulty < k_campaign_difficulty_levels_count; ++difficulty)
	{
		if (profile->completed_solo_levels[difficulty] != _map_id_none &&
			levels_get_ui_campaign_map(_campaign_id_default, profile->completed_solo_levels[difficulty]) &&
			*out_map_id <= profile->completed_solo_levels[difficulty])
		{
			*out_map_id = profile->completed_solo_levels[difficulty];
			*out_difficulty = difficulty;
		}
	}
}

void player_profile_create_from_command_line(char const *name, short foreground_emblem_index, short background_emblem_index, bool alternate_foreground_channel_off, bool flip_foreground, bool flip_background)
{
	wchar_t name_buffer[k_maximum_command_line_profile_name_length];
	long profile_index;

	usnzprintf(name_buffer, k_maximum_command_line_profile_name_length, L"%hs", name);
	profile_index = player_profile_new(_controller0, name_buffer);

	if (profile_index != NONE)
	{
		s_player_profile profile;

		if (player_profile_get(profile_index, &profile))
		{
			profile.appearance.emblem_info.foreground_emblem_index = (byte)foreground_emblem_index;
			profile.appearance.emblem_info.background_emblem_index = (byte)background_emblem_index;
			profile.appearance.emblem_info.flags.set(_emblem_info_flag_alternate_foreground_channel_off, alternate_foreground_channel_off);
			profile.appearance.emblem_info.flags.set(_emblem_info_flag_flip_foreground, flip_foreground);
			profile.appearance.emblem_info.flags.set(_emblem_info_flag_flip_background, flip_background);
			player_profile_save_blocking(profile_index, &profile);
		}
		else
		{
			error(_error_silent, "failed to retrieve newly created player profile");
		}
	}
	else
	{
		error(_error_silent, "failed to create player profile");
	}
}

void player_profile_create_and_corrupt_from_command_line(char const *name)
{
	wchar_t name_buffer[k_maximum_command_line_profile_name_length];
	long profile_index;

	usnzprintf(name_buffer, k_maximum_command_line_profile_name_length, L"%hs", name);
	profile_index = player_profile_new(_controller0, name_buffer);

	if (profile_index != NONE)
	{
		s_player_profile profile;

		if (player_profile_get(profile_index, &profile))
		{
			bool result;

			/* Half a file of garbage. */
			((long *)&profile)[0] = NONE;

			for (long index = 1; index < sizeof(profile) / 2 / sizeof(long); index++)
			{
				((long *)&profile)[index] = 'spoo';
			}

			s_file_reference file;

			result = saved_game_file_open(&file, profile_index) &&
				file_write(&file, sizeof(profile) / 2, &profile) &&
				file_set_eof(&file, sizeof(profile) / 2) &&
				file_close(&file);
		}
		else
		{
			error(_error_silent, "failed to retrieve newly created player profile");
		}
	}
	else
	{
		error(_error_silent, "failed to create player profile");
	}
}

void player_profile_initialize_default(s_player_profile *out_profile)
{
	match_line_base(499);
	match_assert(THIS_FILE, __LINE__Var + 1, out_profile);

	csmemset(out_profile, 0, sizeof(s_player_profile));
	out_profile->version = 1;
	out_profile->appearance.change_color_index[_object_change_color_primary] = k_default_primary_color;
	out_profile->appearance.change_color_index[_object_change_color_secondary] = k_default_secondary_color;
	out_profile->appearance.change_color_index[_object_change_color_tertiary] = k_default_tertiary_color;
	out_profile->appearance.change_color_index[_object_change_color_quaternary] = k_default_quaternary_color;
	out_profile->appearance.emblem_info.foreground_emblem_index = 0;
	out_profile->appearance.emblem_info.background_emblem_index = 0;
	out_profile->flags.set(_profile_flag_guest, true);
	out_profile->controller_settings.look_sensitivity = k_default_look_sensitivity;
	out_profile->controller_settings.mouse_look_sensitivity = k_default_look_sensitivity;
	out_profile->controller_settings.flags.clear();
	out_profile->controller_settings.button_preset = _button_preset_standard;
	out_profile->controller_settings.joystick_preset = _joystick_preset_standard;
	build_default_search(&out_profile->search);
	build_default_controls(out_profile);
}

static void build_default_profile(s_player_profile *profile, long default_player_profile_index)
{
	match_line_base(534);
	match_assert(THIS_FILE, __LINE__Var + 1, (profile != NULL) && (default_player_profile_index>=0) && (default_player_profile_index<k_default_profiles_count));

	csmemset(profile, 0, sizeof(s_player_profile));
	profile->version = 1;
	ustrnzcpy(profile->name, L"Guest", k_maximum_player_profile_name_length);
	profile->appearance.change_color_index[_object_change_color_primary] = k_default_primary_color;
	profile->appearance.change_color_index[_object_change_color_secondary] = k_default_secondary_color;
	profile->appearance.change_color_index[_object_change_color_tertiary] = k_default_tertiary_color;
	profile->appearance.change_color_index[_object_change_color_quaternary] = k_default_quaternary_color;
	profile->appearance.emblem_info.foreground_emblem_index = 0;
	profile->appearance.emblem_info.background_emblem_index = 0;
	profile->flags.set(_profile_flag_guest, true);
	profile->controller_settings.look_sensitivity = k_default_look_sensitivity;
	profile->controller_settings.mouse_look_sensitivity = k_default_look_sensitivity;
	profile->controller_settings.flags.clear();
	build_default_search(&profile->search);

	switch (default_player_profile_index)
	{
	case 0:
		profile->controller_settings.button_preset = _button_preset_standard;
		profile->controller_settings.joystick_preset = _joystick_preset_standard;
		break;

	case 1:
		profile->controller_settings.button_preset = _button_preset_standard;
		profile->controller_settings.joystick_preset = _joystick_preset_standard;
		profile->controller_settings.flags.set(_controller_settings_flag_invert_look, true);
		profile->controller_settings.flags.set(_controller_settings_flag_mouse_invert_look, true);
		break;

	default:
		match_vassert(THIS_FILE, __LINE__Var + 42, false, "unknown default profile configuration requested");
		break;
	}

	build_default_search(&profile->search);
	build_default_controls(profile);
}

static bool player_profile_read(long player_profile_index, s_player_profile *profile)
{
	match_line_base(609);
	s_player_profile temp_profile;
	bool success;

	match_assert(THIS_FILE, __LINE__Var + 4, profile!=NULL);

	success = saved_game_file_read_blocking(player_profile_index, &temp_profile, sizeof(s_player_profile));

	if (success)
	{
		*profile = temp_profile;
	}

	player_profile_fixup(profile);

	return success;
}

static void player_profile_fixup(s_player_profile *profile)
{
	match_line_base(588);
	match_assert(THIS_FILE, __LINE__Var + 1, profile != NULL);

	profile->name[k_maximum_player_profile_name_length - 1] = L'\0';

	if (!profile->subtitle_setting.in_range())
	{
		profile->subtitle_setting = _subtitle_setting_automatic;
	}

	if (!player_appearance_valid(&profile->appearance))
	{
		player_appearance_initialize(&profile->appearance);
	}
}

static bool player_profile_write(long player_profile_index, s_player_profile *profile)
{
	match_line_base(629);
	bool success;

	match_assert(THIS_FILE, __LINE__Var + 3, profile!=NULL);

	success = saved_game_file_write_blocking(player_profile_index, profile->name, profile, sizeof(s_player_profile));

	return success;
}

void player_profile_get_default_appearance(s_player_appearance *out_appearance)
{
	player_appearance_initialize(out_appearance);
}
