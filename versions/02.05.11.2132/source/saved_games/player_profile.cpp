/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/threads_windows.h"
#include "game/campaign.h"
#include "math/random_math.h"
#include "saved_games/player_profile.h"
#include "tag_files/files.h"
#include "saved_games/saved_game_files.h"
#include "text/unicode.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\saved_games\\player_profile.cpp"

enum
{
	NUMBER_OF_PRIMARY_COLORS = 18,
	NUMBER_OF_GOOD_PRIMARY_COLORS = 3,
	NUMBER_OF_DEFAULT_PROFILES = 2,
	NUMBER_OF_OLD_SINGLE_PLAYER_LEVELS = 10,
	k_maximum_command_line_profile_name_length = 128
};

enum
{
	_player_profile_version_halo1 = 0,
	_player_profile_version_current = 0
};

/* ---------- types */

struct player_profile_block
{
	player_profile_block()
	{
		header.file_type = _saved_game_file_type_player_profile;
		header.version = _player_profile_version_current;
	}

	saved_game_file_header header;
	player_profile profile;
};

/* The one of Halo 1. */
struct player_profile_old
{
	wchar_t player_name[k_maximum_player_profile_name_length];
	short primary_color_index;
	word flags;
	char single_player_map_flags[NUMBER_OF_OLD_SINGLE_PLAYER_LEVELS];
	short last_single_player_map_played;
	s_controller_settings controller_settings;
};

struct player_profile_write_internal_input
{
	long index;
	player_profile profile;
};

struct s_player_profile_globals
{
	player_profile default_profile;
	player_profile_write_internal_input thread_input;
	thread *thread;
	bool initialized;
};

/* ---------- prototypes */

static void player_profile_create_default_profiles_on_disk(void);
static void build_default_profile(player_profile *profile, int i);
static bool player_profile_read(long index, player_profile *profile);
static bool player_profile_write(long index, player_profile *profile);
static long player_profile_write_thread_proc(void *input);

/* ---------- globals */

static unsigned long profile_color_table[NUMBER_OF_PRIMARY_COLORS] =
{
	0xFFFFFF,
	0x000000,
	0xFE0000,
	0x0201E3,
	0x707E71,
	0xFFFF01,
	0x00FF01,
	0xFF56B9,
	0xAB10F4,
	0x01FFFF,
	0x6493ED,
	0xFF7F00,
	0x1ECC91,
	0x006401,
	0x603814,
	0xC69C6C,
	0x9D0B0E,
	0xF5999E
};

static s_player_profile_globals player_profile_globals;

/* ---------- code */

void player_profiles_initialize(void)
{
	csmemset(&player_profile_globals, 0, sizeof(player_profile_globals));
	player_profile_globals.initialized = true;
	player_profile_create_default_profiles_on_disk();
}

void player_profiles_dispose(void)
{
	if (player_profile_globals.thread)
	{
		long exit_code;

		error(_error_silent, "waiting for asynchronous player profile writes to finish...");
		while (!thread_has_exited(player_profile_globals.thread, &exit_code))
		{
		}
		dispose_thread(player_profile_globals.thread);
		player_profile_globals.thread = NULL;
	}

	csmemset(&player_profile_globals, 0, sizeof(player_profile_globals));
}

void player_profiles_enumerate_available_to_controller(char controller_index, word *profile_count, long *const profile_indices, bool include_default_profiles)
{
	saved_game_files_enumerate_available_to_controller(controller_index, _saved_game_file_type_player_profile, profile_count, profile_indices, include_default_profiles);
}

long player_profile_new(char controller_index, wchar_t *const name)
{
	file_reference profile_file;
	long player_profile_index = create_enumerated_saved_game_file(_saved_game_file_type_player_profile, controller_index, name);

	if (player_profile_index != NONE)
	{
		if (saved_game_file_open(&profile_file, player_profile_index))
		{
			player_profile_block block;

			build_default_profile(&block.profile, 0);
			block.profile.flags = 0;
			ustrnzcpy(block.profile.player_name, name, NUMBEROF(block.profile.player_name));

			error(_error_silent, "### DEBUG unlocking all campaign levels for newly created profile");
			for (long level = 0; level < k_player_profile_single_player_level_count; level++)
			{
				for (long difficulty = 0; difficulty < k_campaign_difficulty_levels_count; difficulty++)
				{
					SET_FLAG(block.profile.single_player_map_flags[level], difficulty, true);
				}
			}

			if (saved_game_file_generate_checksum_for_buffer(block.header.checksummed_data(), sizeof(block.profile), block.header.checksum)
				&& file_set_position(&profile_file, 0, false)
				&& file_write(&profile_file, sizeof(block), &block))
			{
			}
			else
			{
				error(_error_silent, "failed to initialize newly created player profile");
				delete_enumerated_saved_game_file(player_profile_index);
				player_profile_index = NONE;
			}

			saved_game_file_close(&profile_file, player_profile_index);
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

void player_profile_delete(long player_profile_index)
{
	if (player_profile_index != NONE && !delete_enumerated_saved_game_file(player_profile_index))
	{
		error(_error_silent, "player_profile_delete() failed (profile index= #0x%lX)", player_profile_index);
	}
}

bool player_profile_get(long player_profile_index, player_profile *profile)
{
	bool success = false;

	match_assert(THIS_FILE, 208, profile);

	if (player_profile_index == NONE)
	{
		csmemcpy(profile, &player_profile_globals.default_profile, sizeof(*profile));
	}
	else
	{
		success = player_profile_read(player_profile_index, profile);
	}

	return success;
}

void player_profile_save(long player_profile_index, player_profile *profile)
{
	match_assert(THIS_FILE, 227, profile);

	if (player_profile_index == NONE)
	{
	}
	else
	{
		player_profile_write(player_profile_index, profile);
	}
}

real_argb_color player_profile_get_argb_color(long index)
{
	real_rgb_color _rgb_color = player_profile_get_rgb_color(index);
	real_argb_color _argb_color;

	_argb_color.alpha = 1.0f;
	_argb_color.rgb = _rgb_color;

	return _argb_color;
}

word player_profile_number_of_available_primary_colors(void)
{
	return NUMBER_OF_PRIMARY_COLORS;
}

real_rgb_color player_profile_get_rgb_color(long index)
{
	real_rgb_color color;
	real scale;
	long pixel32;

	index = MIN(NUMBER_OF_PRIMARY_COLORS - 1, index);
	index = MAX(0, index);

	scale = 1.0f / 255.0f;
	pixel32 = profile_color_table[index];
	color.red = ((pixel32 >> 16) & 0xFF) * scale;
	color.green = ((pixel32 >> 8) & 0xFF) * scale;
	color.blue = (pixel32 & 0xFF) * scale;

	return color;
}

long player_profile_get_random_good_color(void)
{
	long result = _random_range(get_global_local_random_seed_address(), THIS_FILE, 331, 0, NUMBER_OF_GOOD_PRIMARY_COLORS);

	return result;
}

long player_profile_get_random_color(void)
{
	long result = _random_range(get_global_local_random_seed_address(), THIS_FILE, 338, 0, NUMBER_OF_PRIMARY_COLORS - 1);

	return result;
}

void player_profile_save_last_level_played(char controller_index, long level)
{
	error(_error_silent, "disabled for halo2");
}

void player_profile_save_level_completed(char controller_index, long level, long difficulty)
{
	error(_error_silent, "disabled for halo2");
}

void player_profile_get_highest_completed_solo_level(player_profile *profile, short *level, short *difficulty)
{
	long level_index;

	match_assert(THIS_FILE, 420, profile && level && difficulty);

	*level = NONE;
	*difficulty = _campaign_difficulty_level_normal;

	for (level_index = 0; level_index < k_player_profile_single_player_level_count; level_index++)
	{
		if (profile->single_player_map_flags[level_index])
		{
			if (profile->single_player_map_flags[level_index] & FLAG(_campaign_difficulty_level_impossible))
			{
				*level = (short)level_index;
				*difficulty = _campaign_difficulty_level_impossible;
			}
			else if (profile->single_player_map_flags[level_index] & FLAG(_campaign_difficulty_level_hard))
			{
				*level = (short)level_index;
				*difficulty = _campaign_difficulty_level_hard;
			}
			else if (profile->single_player_map_flags[level_index] & FLAG(_campaign_difficulty_level_normal))
			{
				*level = (short)level_index;
				*difficulty = _campaign_difficulty_level_normal;
			}
			else if (profile->single_player_map_flags[level_index] & FLAG(_campaign_difficulty_level_easy))
			{
				*level = (short)level_index;
				*difficulty = _campaign_difficulty_level_easy;
			}
		}
	}
}

void player_profile_create_from_command_line(char const *name, short look_sensitivity, short primary_color_index, bool invert_look)
{
	wchar_t name_buffer[k_maximum_command_line_profile_name_length];
	long profile_index;

	usnzprintf(name_buffer, k_maximum_command_line_profile_name_length, L"%hs", name);
	profile_index = player_profile_new(0, name_buffer);
	if (profile_index != NONE)
	{
		player_profile profile;

		if (player_profile_get(profile_index, &profile))
		{
			profile.primary_color_index = PIN(primary_color_index, 0, NUMBER_OF_PRIMARY_COLORS - 1);
			profile.controller_settings.look_sensitivity = PIN(look_sensitivity, 1, 10);
			profile.controller_settings.invert_look = invert_look;
			player_profile_save(profile_index, &profile);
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

static void player_profile_create_default_profiles_on_disk(void)
{
	for (long i = 0; i < NUMBER_OF_DEFAULT_PROFILES; i++)
	{
		char full_path[256];
		file_reference file;
		player_profile_block block;
		bool built = true;
		bool success = false;
		unsigned long error_code = 0;

		build_default_profile(&block.profile, i);
		_snprintf(full_path, sizeof(full_path) - 1, DEFAULT_PLAYER_PROFILE_PATH_FORMAT, i);

		if (file_reference_create_from_path(&file, full_path, false)
			&& built
			&& saved_game_file_generate_checksum_for_buffer(block.header.checksummed_data(), sizeof(block.profile), block.header.checksum)
			&& file_create(&file)
			&& file_open(&file, FLAG(_permission_write_bit), &error_code))
		{
			success = file_set_position(&file, 0, false) && file_write(&file, sizeof(block), &block);
			file_close(&file);
		}
	}
}

static void build_default_profile(player_profile *profile, int i)
{
	match_assert(THIS_FILE, 535, (profile != NULL) && (i>=0) && (i<NUMBER_OF_DEFAULT_PROFILES));

	csmemset(profile, 0, sizeof(*profile));
	usnzprintf(profile->player_name, NUMBEROF(profile->player_name), L"Default #%d", i);
	profile->primary_color_index = NONE;
	profile->flags |= FLAG(_profile_is_default_bit);
	profile->flags |= (i << CHAR_BITS) & 0xFF00;
	profile->controller_settings.look_sensitivity = k_default_look_sensitivity;
	profile->controller_settings.invert_look = false;
	profile->controller_settings.flight_stick_aircraft_controls = false;
	profile->controller_settings.vibration_disabled = false;
	profile->last_single_player_map_played = 0;

	switch (i)
	{
	case 0:
		profile->controller_settings.button_preset = 0;
		profile->controller_settings.joystick_preset = 0;
		break;
	case 1:
		profile->controller_settings.button_preset = 0;
		profile->controller_settings.joystick_preset = 0;
		profile->controller_settings.invert_look = true;
		break;
	default:
		match_vassert(THIS_FILE, 562, false, "unknown default profile configuration requested");
		break;
	}
}

static bool player_profile_read(long index, player_profile *profile)
{
	bool success = false;
	file_reference profile_file;

	match_assert(THIS_FILE, 577, profile);

	if (player_profile_globals.thread)
	{
		long exit_code;

		error(_error_silent, "waiting for asynchronous player profile io to finish...");
		while (!thread_has_exited(player_profile_globals.thread, &exit_code))
		{
		}
		dispose_thread(player_profile_globals.thread);
		player_profile_globals.thread = NULL;
	}

	if (saved_game_file_index_checksum_valid(index))
	{
		if (saved_game_files_take_mutex())
		{
			if (saved_game_file_open(&profile_file, index))
			{
				player_profile_block block;

				if (file_read(&profile_file, sizeof(block.header), false, &block.header))
				{
					if (block.header.version == _player_profile_version_current)
					{
						success = file_read(&profile_file, sizeof(block.profile), false, &block.profile);
						if (success)
						{
							*profile = block.profile;
						}
					}
					else
					{
						switch (block.header.version)
						{
						case _player_profile_version_halo1:
							{
								player_profile_old old_profile;

								success = file_read(&profile_file, sizeof(old_profile), false, &old_profile);
								if (success)
								{
									long level;

									ustrnzcpy(block.profile.player_name, old_profile.player_name, NUMBEROF(block.profile.player_name));
									block.profile.primary_color_index = 0;
									block.profile.flags = 0;
									for (level = 0; level < NUMBER_OF_OLD_SINGLE_PLAYER_LEVELS; level++)
									{
										block.profile.single_player_map_flags[level] = FLAG(_campaign_difficulty_level_easy) | FLAG(_campaign_difficulty_level_normal) | FLAG(_campaign_difficulty_level_hard);
									}
									block.profile.last_single_player_map_played = old_profile.last_single_player_map_played;
									block.profile.controller_settings.button_preset = old_profile.controller_settings.button_preset;
									block.profile.controller_settings.joystick_preset = old_profile.controller_settings.joystick_preset;
									block.profile.controller_settings.look_sensitivity = old_profile.controller_settings.look_sensitivity;
									block.profile.controller_settings.invert_look = old_profile.controller_settings.invert_look;
									block.profile.controller_settings.vibration_disabled = old_profile.controller_settings.vibration_disabled;
									block.profile.controller_settings.flight_stick_aircraft_controls = old_profile.controller_settings.flight_stick_aircraft_controls;
									block.profile.controller_settings.autocenter = old_profile.controller_settings.autocenter;
									*profile = block.profile;
								}
							}
							break;
						default:
							error(_error_silent, "unknown/unhandled player profile version");
							break;
						}
					}
				}

				saved_game_file_close(&profile_file, index);
			}
			else
			{
				error(_error_silent, "failed to open player profile file");
			}

			saved_game_files_release_mutex();
		}
		else
		{
			error(_error_silent, "failed to get saved game files mutex; perhaps another operation is in progress?");
		}
	}
	else
	{
		player_profile sanitized_profile;

		error(_error_silent, "checksum failed on player profile file, sanitizing memory resident version...");
		build_default_profile(&sanitized_profile, 0);
		sanitized_profile.flags = 0;
		ustrnzcpy(sanitized_profile.player_name, saved_game_file_get_display_name(index), NUMBEROF(sanitized_profile.player_name));
		csmemcpy(profile, &sanitized_profile, sizeof(*profile));
		success = true;
	}

	return success;
}

static bool player_profile_write(long index, player_profile *profile)
{
	bool success;

	match_assert(THIS_FILE, 725, profile);

	if (player_profile_globals.thread)
	{
		long exit_code;

		error(_error_silent, "waiting for asynchronous player profile io to finish...");
		while (!thread_has_exited(player_profile_globals.thread, &exit_code))
		{
		}
		dispose_thread(player_profile_globals.thread);
		player_profile_globals.thread = NULL;
	}

	player_profile_globals.thread_input.index = index;
	csmemcpy(&player_profile_globals.thread_input.profile, profile, sizeof(*profile));
	player_profile_globals.thread = create_thread(player_profile_write_thread_proc, &player_profile_globals.thread_input, 0);
	success = player_profile_globals.thread != NULL;

	return success;
}

static long player_profile_write_thread_proc(void *input)
{
	match_assert(THIS_FILE, 751, input);

	if (saved_game_files_take_mutex())
	{
		bool delete_profile = false;
		player_profile_write_internal_input *profile_data = (player_profile_write_internal_input *)input;
		long index = profile_data->index;
		file_reference profile_file;

		if (saved_game_file_open(&profile_file, index))
		{
			player_profile_block block;

			block.profile = profile_data->profile;
			if (saved_game_file_generate_checksum_for_buffer(block.header.checksummed_data(), sizeof(block.profile), block.header.checksum)
				&& file_set_position(&profile_file, 0, false)
				&& file_write(&profile_file, sizeof(block), &block))
			{
			}
			else
			{
				error(_error_silent, "failed to write player profile to file");
				delete_profile = true;
			}

			if (saved_game_file_close(&profile_file, index)
				&& !synchronize_metadata_display_name_with_profile_name(index, block.profile.player_name))
			{
				error(_error_silent, "metadata name may not match game display name");
			}
		}

		if (delete_profile)
		{
			delete_enumerated_saved_game_file(index);
		}

		saved_game_files_release_mutex();
	}

	return 0;
}
