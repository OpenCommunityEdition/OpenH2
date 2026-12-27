#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "game/game_engine_util.h"
#include "game/game_globals.h"
#include "game/players.h"
#include "input/controllers.h"
#include "input/input_abstraction.h"
#include "input/input_preset_options.h"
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

#undef memset

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\saved_games\\player_profile.cpp"

enum
{
	k_default_profiles_count = 1,
	k_maximum_command_line_profile_name_length = 128,
	k_number_of_new_profile_colors = 16
};

/* ---------- prototypes */

bool saved_game_file_write_nonblocking(long saved_game_file_index, wchar_t const *new_display_name, void *buffer, long size, s_saved_game_io_completion *in_out_completion, bool autosave);

void build_default_search(s_player_profile_search *search);
static void build_default_profile(s_player_profile *profile, long default_player_profile_index);
bool player_profile_read(long player_profile_index, s_player_profile *profile);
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
	s_game_variant default_variant;
	word profile_count;
	long profile_indices[101];

	match_assert(THIS_FILE, 62, search);

	memset(search, 0, sizeof(*search));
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

	s_input_preset_options options;
	options.swap = false;
	options.mode = 0;

	input_abstraction_get_default_preferences(&temp_preferences, 0, 0, 0, &options, 0, false);
	input_abstraction_preferences_to_controller_settings(&temp_preferences, &profile->controller_settings);
}

void player_profiles_enumerate_available_to_controller(e_controller_index controller_index, word *profile_count, long *const profile_indices, bool include_defaults)
{
	saved_game_files_enumerate_available_to_controller(controller_index, _saved_game_file_type_player_profile, profile_count, profile_indices, include_defaults);
}

long player_profile_new(e_controller_index controller_index, wchar_t *const new_profile_name)
{
	long player_profile_index = create_enumerated_saved_game_file(_saved_game_file_type_player_profile, controller_index, new_profile_name);

	if (player_profile_index != NONE)
	{
		s_player_profile profile;

		build_default_profile(&profile, 0);
		profile.flags.clear();
		profile.controller_settings.flags.set(_controller_settings_flag_invert_dual_wield, true);
		profile.appearance.change_color_index[_object_change_color_primary].set_raw_value(_random(get_local_random_seed_address(), NULL, THIS_FILE, 132) % k_number_of_new_profile_colors);
		profile.appearance.change_color_index[_object_change_color_secondary].set_raw_value(_random(get_local_random_seed_address(), NULL, THIS_FILE, 133) % k_number_of_new_profile_colors);
		profile.appearance.change_color_index[_object_change_color_tertiary].set_raw_value(_random(get_local_random_seed_address(), NULL, THIS_FILE, 134) % k_number_of_new_profile_colors);
		profile.appearance.change_color_index[_object_change_color_quaternary].set_raw_value(_random(get_local_random_seed_address(), NULL, THIS_FILE, 135) % k_number_of_new_profile_colors);
		profile.appearance.emblem_info.foreground_emblem_index = _random(get_local_random_seed_address(), NULL, THIS_FILE, 137) % k_number_of_foreground_emblems;
		profile.appearance.emblem_info.background_emblem_index = _random(get_local_random_seed_address(), NULL, THIS_FILE, 138) % k_number_of_background_emblems;
		ustrnzcpy(profile.name, new_profile_name, k_maximum_player_profile_name_length);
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

bool player_profile_get_by_name(wchar_t const *saved_game_file_name, s_player_profile *profile, long *out_player_profile_index)
{
	bool result = false;
	long profile_indices[k_maximum_enumerated_saved_game_files_any_type_per_memory_unit];
	word number_of_profiles = k_maximum_enumerated_saved_game_files_any_type_per_memory_unit;
	bool include_defaults = true;

	match_assert(THIS_FILE, 200, saved_game_file_name!=NULL);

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
					if (profile_indices[index] == NONE)
					{
						build_default_profile(profile, 0);
						result = true;
					}
					else
					{
						result = player_profile_read(profile_indices[index], profile);
					}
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
	match_assert(THIS_FILE, 251, profile);

	bool success = player_profile_index != NONE ? player_profile_write(player_profile_index, profile) : false;

	return success;
}

bool player_profile_save_nonblocking(long player_profile_index, s_player_profile *profile, s_saved_game_io_completion *in_out_io_completion)
{
	match_assert(THIS_FILE, 264, profile);
	match_assert(THIS_FILE, 265, in_out_io_completion);

	bool success = player_profile_index != NONE ? saved_game_file_write_nonblocking(player_profile_index, profile->name, profile, sizeof(s_player_profile), in_out_io_completion, false) : false;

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
	long result = _random_range(get_local_random_seed_address(), NULL, THIS_FILE, 329, 0, 3);

	return result;
}

long player_profile_get_random_color(void)
{
	long result = 0;

	if (global_scenario_try_and_get())
	{
		s_game_globals *globals = scenario_get_game_globals();

		result = _random_range(get_local_random_seed_address(), NULL, THIS_FILE, 344, 0, (short)globals->profile_colors.count);
	}

	return result;
}

void player_profile_create_from_command_line(char const *name, short foreground_emblem_index, short background_emblem_index, bool alternate_foreground_channel_off, bool flip_foreground, bool flip_background)
{
}

void player_profile_create_and_corrupt_from_command_line(char const *name)
{
}

void player_profile_initialize_default(s_player_profile *out_profile)
{
	match_assert(THIS_FILE, 370, out_profile);

	memset(out_profile, 0, sizeof(s_player_profile));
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
	out_profile->controller_settings.unknown1C = 0;
	out_profile->controller_settings.unknown1D = k_default_look_sensitivity;
	out_profile->controller_settings.flags.clear();
	out_profile->controller_settings.unknown18 = 1.0f;
	out_profile->controller_settings.unknown14 = 1.0f;
	out_profile->unknown120C[0] = 2;
	out_profile->unknown2D8 = NONE;
	out_profile->controller_settings.button_preset = _button_preset_standard;
	out_profile->controller_settings.joystick_preset = _joystick_preset_standard;
	build_default_search(&out_profile->search);
	build_default_controls(out_profile);
}

static void build_default_profile(s_player_profile *profile, long default_player_profile_index)
{
	match_assert(THIS_FILE, 411, (profile != NULL) && (default_player_profile_index>=0) && (default_player_profile_index<k_default_profiles_count));

	memset(profile, 0, sizeof(s_player_profile));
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
	profile->controller_settings.unknown1D = k_default_look_sensitivity;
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
		match_vassert(THIS_FILE, 451, false, "unknown default profile configuration requested");
		break;
	}

	build_default_search(&profile->search);
	build_default_controls(profile);
}

static bool player_profile_write(long player_profile_index, s_player_profile *profile)
{
	bool success;

	match_assert(THIS_FILE, 523, profile!=NULL);

	success = saved_game_file_write_blocking(player_profile_index, profile->name, profile, sizeof(s_player_profile));

	return success;
}

void player_profile_get_default_appearance(s_player_appearance *out_appearance)
{
	player_appearance_initialize(out_appearance);
}
