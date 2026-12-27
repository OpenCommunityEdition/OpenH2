/* ---------- headers */

#include "entry_profiles.inc"
#include "cache/physical_memory_map.h"
#include "cseries/async.h"
#include "files/dvd.h"
#include "files/player_storage.h"
#include "files/utility_drive.h"
#include "input/input.h"
#include "main/game_preferences.h"
#include "saved_games/saved_game_files_async_windows.h"
#include "tag_files/string_ids.h"
#include "text/text_group.h"

#include <new>
#include <stdio.h>
#include <stdlib.h>

/* ---------- constants */

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "profile line %d failed: %s\n", __LINE__, #test); exit(1); } } while (0)

static_assert(sizeof(s_player_profile) == 0x1E0);
static_assert(__builtin_offsetof(s_player_profile, name) == 8);
static_assert(__builtin_offsetof(s_player_profile, controller_settings) == 0xFC);
static_assert(__builtin_offsetof(s_player_profile, appearance) == 0x118);

/* ---------- code */

/* The blocking caller idles sound on the waiting thread. There is no
   game tick or live mixer in the isolated shell. */
static SDL_ThreadID waiting_thread;

void sound_idle(void)
{
	CHECK(waiting_thread == SDL_GetCurrentThreadID());
}

/* Supply the menu's string IDs only. The actual localized prefixes and
   separator come from sep27. */
bool multilingual_unicode_string_list_test_string(long tag, string_id id)
{
	CHECK(tag == 0 && SDL_getenv("OPENH2_TEST_PROFILE_WRITES"));
	static string_id const strings[] = {
		_string_id_player_profile_display_name, _string_id_slayer_display_name, _string_id_koth_display_name,
		_string_id_race_display_name, _string_id_oddball_display_name, _string_id_juggernaut_display_name,
		_string_id_headhunter_display_name, _string_id_ctf_display_name, _string_id_assault_display_name,
		_string_id_territories_display_name, _string_id_playlist_display_name, _string_id_default_player_profile_name
	};
	for (string_id entry : strings)
		if (id == entry)
			return true;
	return false;
}
char const *string_id_get_string_const(string_id) { abort(); }
void error(e_error_category, e_error_priority, char const *, ...) { abort(); }

void random_seed_debug(unsigned long *seed, char const *type, char const *, char const *, unsigned long)
{
	CHECK(seed == get_local_random_seed_address() && !strcmp(type, "random"));
}

static bool fail_publication;

bool host_private_file_publish(char const *name, void const *data, size_t size, bool replace)
{
	if (fail_publication)
	{
		fail_publication = false;
		return false;
	}
	return private_file_publish(name, data, size, replace);
}

/* Compare every byte that Shipping writes, including the unused fields. */
static void check_profile(s_player_profile const *profile, wchar_t const *name)
{
	s_player_profile expected = {};
	expected.flags.set(_profile_flag_guest, true);
	memcpy(expected.name, name, ustrlen(name) * sizeof(wchar_t));
	expected.controller_settings.look_sensitivity = 3;
	expected.appearance.change_color_index[0].set_raw_value(10);
	expected.appearance.change_color_index[3].set_raw_value(10);
	CHECK(!memcmp(profile, &expected, sizeof(expected)));
}

/* Freeing a block releases its pages. Popping the stage restores the budget. */
static void check_menu_allocation_failure(void)
{
	physical_memory_stage_push(_memory_stage_map_configuration);
	void *pressure = _physical_memory_malloc(_memory_stage_map_configuration, "test",
		physical_memory_get_remaining(), 0, __FILE__, __LINE__);
	CHECK(pressure);
	physical_memory_free(pressure);
	CHECK(!physical_memory_get_remaining());
	try
	{
		saved_game_files_memory_initialize(_map_memory_configuration_multiplayer);
		CHECK(false);
	}
	catch (std::bad_alloc const &)
	{
		saved_game_files_memory_dispose();
	}
	physical_memory_stage_pop(_memory_stage_map_configuration);
}

static void check_custom_profiles(long salt)
{
	long slots[8];
	word count = NUMBEROF(slots);
	/* A second update without a device change must keep the same indices. */
	saved_game_files_update();
	player_profiles_enumerate_available_to_controller(_controller2, &count, slots, true);
	CHECK(count == 7);
	for (long i = 0; i < count - 1; i++)
		CHECK(slots[i] == (salt << 22 | i << 8));
	CHECK(slots[count - 1] == (salt << 22 | 1 << 21));
	long index = NONE;
	global_preferences_get_last_used_player_profile(_controller2, &index);
	CHECK(index == slots[0]);
	CHECK(!player_profile_exists("u:\\..\\000000001\\profile"));
	CHECK(!player_profile_exists("u:\\000000000001\\profile.bak"));
	CHECK(!player_profile_exists("u:\\00000000000F\\profile"));
	CHECK(!player_profile_open("u:\\00000000000F\\profile"));

	s_player_profile profiles[2] = {};
	s_saved_game_io_completion reads[2] = {};
	CHECK(!saved_game_file_read_nonblocking(slots[0] | (1 << _saved_game_file_index_memory_unit_first_bit),
		&profiles[0], sizeof(profiles[0]), &reads[0]));
	waiting_thread = SDL_GetCurrentThreadID();
	{
		/* Hold the same lock the worker takes before invoking each callback. */
		c_dvd_lock lock;
		for (int i = 0; i < 2; i++)
		{
			CHECK(saved_game_file_read_nonblocking(slots[i], &profiles[i], sizeof(profiles[i]), &reads[i]));
			CHECK(!reads[i].done && !reads[i].success && reads[i].progress == -1.0f);
		}
		CHECK(!strcmp(reads[0].full_path, "u:\\000000000001\\profile"));
		CHECK(!strcmp(reads[1].full_path, "u:\\000000000002\\profile"));
	}
	for (int i = 1; i >= 0; i--)
	{
		async_yield_until_done(&reads[i].done, true);
		CHECK(reads[i].success && reads[i].error == _saved_game_file_error_none);
		s_player_profile expected = {};
		ustrnzcpy(expected.name, i ? L"Sierra\xD83D\xDE80" : L"\x9810\x8a2d", NUMBEROF(expected.name));
		expected.controller_settings.look_sensitivity = 5 + i;
		CHECK(!memcmp(&profiles[i], &expected, sizeof(expected)));
	}
	s_player_profile profile = {};
	CHECK(player_profile_get_by_name(L"sIeRrA\xD83D\xDE80", &profile, &index) && index == slots[1]);
	CHECK(!memcmp(&profile, &profiles[1], sizeof(profile)));
	for (int i = 2; i < 5; i++)
	{
		saved_game_files_reset_last_error();
		CHECK(!saved_game_file_read_blocking(slots[i], &profile, sizeof(profile)));
		CHECK(saved_game_files_get_last_error() == _saved_game_file_error_corrupt);
		CHECK(!memcmp(&profile, &profiles[1], sizeof(profile)));
	}
	/* An unknown dashboard prefix cannot select a language for the read. */
	CHECK(!saved_game_file_read_nonblocking(slots[5], &profile, sizeof(profile), &reads[0]));
	/* A busy profile stays visible even if the next data read must retry. */
	char const *path = "u:\\000000000001\\profile";
	FILE *held = player_profile_open(path);
	CHECK(held);
	CHECK(player_profile_exists(path));
	CHECK(!saved_game_file_read_blocking(slots[0], &profile, sizeof(profile)));
	CHECK(saved_game_files_get_last_error() == _saved_game_file_error_unknown);
	CHECK(!memcmp(&profile, &profiles[1], sizeof(profile)));
	CHECK(!fclose(held));
	saved_game_files_reset_last_error();
	CHECK(player_profile_get(slots[0], &profile) && !memcmp(&profile, &profiles[0], sizeof(profile)));
	waiting_thread = 0;
}

static void check_dashboard_change(char const *dashboard, long index, s_player_profile *profile)
{
	s_player_profile original = *profile;
	profile->controller_settings.look_sensitivity = 9;
	char *backup;
	CHECK(SDL_asprintf(&backup, "%s.backup", dashboard) > 0);
	s_saved_game_io_completion write = {};
	{
		c_dvd_lock lock;
		CHECK(player_profile_save_nonblocking(index, profile, &write));
		CHECK(SDL_RenamePath(dashboard, backup));
	}
	async_yield_until_done(&write.done, true);
	CHECK(!write.success && write.error == _saved_game_file_error_unknown);
	wchar_t other[] = L"Profile: Other";
	CHECK(private_file_publish(dashboard, other, sizeof(other), false));
	CHECK(!player_profile_save_blocking(index, profile));
	CHECK(saved_game_files_get_last_error() == _saved_game_file_error_corrupt);
	CHECK(SDL_RenamePath(backup, dashboard));
	SDL_free(backup);
	CHECK(player_profile_get(index, profile) && !memcmp(profile, &original, sizeof(original)));
	CHECK(player_profile_save_blocking(index, profile));
}

static void check_profile_writes(long pass)
{
	static bool created;
	static s_player_profile expected;
	wchar_t name[] = L"Orion\xD83D\xDE80";
	waiting_thread = SDL_GetCurrentThreadID();
	long index;
	s_player_profile profile = {};
	if (char const *dashboard = SDL_getenv("OPENH2_TEST_PROFILE_DASHBOARD"))
	{
		CHECK(player_profile_get_by_name(name, &profile, &index));
		check_dashboard_change(dashboard, index, &profile);
		waiting_thread = 0;
		return;
	}
	if (char const *dashboard = SDL_getenv("OPENH2_TEST_DAMAGED_PROFILE"))
	{
		CHECK(player_profile_get_by_name(name, NULL, &index));
		ustrnzcpy(profile.name, name, NUMBEROF(profile.name));
		CHECK(!player_profile_save_blocking(index, &profile));
		CHECK(saved_game_files_get_last_error() == _saved_game_file_error_corrupt);
		CHECK(!private_file_publish(dashboard, "duplicate", sizeof("duplicate"), false));
		FILE *held = private_file_open_read(dashboard);
		CHECK(held);
		CHECK(!saved_game_file_name_unique(_saved_game_file_type_player_profile, name));
		CHECK(player_profile_new(_controller0, name) == NONE);
		CHECK(!fclose(held));
		waiting_thread = 0;
		return;
	}
	if (!created)
	{
		CHECK(!pass);
		random_math_initialize();
		wchar_t too_long[] = L"12345678901234567";
		CHECK(player_profile_new(_controller0, too_long) == NONE);
		fail_publication = true;
		CHECK(player_profile_new(_controller0, name) == NONE && !fail_publication);
		CHECK(!player_profile_get_by_name(name, NULL, &index));
		CHECK(saved_game_file_name_unique(_saved_game_file_type_player_profile, name));
		set_local_random_seed(12345);
		index = player_profile_new(_controller0, name);
		CHECK(index == (123 << 22) && get_local_random_seed() == 483019191);
		CHECK(!saved_game_file_name_unique(_saved_game_file_type_player_profile, name));
		CHECK(player_profile_new(_controller1, name) == NONE);
		CHECK(saved_game_files_get_last_error() == _saved_game_file_error_unknown);
		CHECK(player_profile_get(index, &expected));
		ustrnzcpy(profile.name, name, NUMBEROF(profile.name));
		profile.controller_settings.look_sensitivity = 3;
		long colors[] = { 9, 12, 12, 9 };
		for (int i = 0; i < NUMBEROF(colors); i++)
			profile.appearance.change_color_index[i].set_raw_value(colors[i]);
		profile.appearance.emblem_info.foreground_emblem_index = 55;
		profile.appearance.emblem_info.background_emblem_index = 10;
		profile.completed_solo_levels.set_all(_map_id_none);
		CHECK(!memcmp(&profile, &expected, sizeof(profile)));

		expected.controller_settings.look_sensitivity = 6;
		CHECK(player_profile_save_blocking(index, &expected));
		CHECK(player_profile_get(index, &profile) && !memcmp(&profile, &expected, sizeof(profile)));
		fail_publication = true;
		profile.controller_settings.look_sensitivity = 9;
		CHECK(!player_profile_save_blocking(index, &profile) && !fail_publication);
		CHECK(saved_game_files_get_last_error() == _saved_game_file_error_need_more_space);
		CHECK(player_profile_get(index, &profile) && !memcmp(&profile, &expected, sizeof(profile)));
		s_saved_game_io_completion writes[2] = {};
		CHECK(!player_profile_save_nonblocking(NONE, &profile, writes));
		CHECK(!player_profile_save_nonblocking(index | 0x80000000UL, &profile, writes));
		CHECK(!player_profile_save_nonblocking(index | (1 << 21), &profile, writes));
		CHECK(!player_profile_save_nonblocking(index ^ (1 << 22), &profile, writes));
		profile.name[0] = L'X';
		CHECK(!player_profile_save_nonblocking(index, &profile, writes));
		profile = expected;
		profile.controller_settings.look_sensitivity = 7;
		expected.controller_settings.look_sensitivity = 8;
		{
			c_dvd_lock lock;
			CHECK(player_profile_save_nonblocking(index, &profile, &writes[0]));
			CHECK(player_profile_save_nonblocking(index, &expected, &writes[1]));
			for (auto const &write : writes)
				CHECK(!write.done && !write.success && !write.cancel && write.progress == -1.0f);
		}
		for (int i = 1; i >= 0; i--)
		{
			async_yield_until_done(&writes[i].done, true);
			CHECK(writes[i].success && writes[i].error == _saved_game_file_error_none);
		}
		created = true;
	}
	CHECK(player_profile_get_by_name(name, &profile, &index));
	CHECK(index == ((123 + pass) << 22) && !memcmp(&profile, &expected, sizeof(profile)));
	waiting_thread = 0;
}

void check_player_profiles(bool bad_name)
{
	char root[8];
	saved_game_files_initialize();
	CHECK(!strcmp(saved_game_files_build_ascii_memory_unit_pathname(_memory_unit_hard_drive, root, sizeof(root)), "u:\\"));
	CHECK(!ustricmp(L"\x9810\x8a2dZ", L"\x9810\x8a2dz"));
	CHECK(ustricmp(L"\x00C9", L"\x00E9") == -32);
	s_player_profile profile;
	long index;
	memset(&profile, 0xA5, sizeof(profile));
	CHECK(player_profile_get_by_name(L"", &profile, &index) && index == NONE);
	check_profile(&profile, L"Guest");
	CHECK(!player_profile_get_by_name(L"Default", NULL, &index) && index == NONE);
	long remaining = physical_memory_get_remaining();
	check_menu_allocation_failure();
	CHECK(physical_memory_get_remaining() == remaining);
	for (long pass = 0; pass < 2; pass++)
	{
		physical_memory_stage_push(_memory_stage_map_configuration);
		saved_game_files_memory_initialize(_map_memory_configuration_multiplayer);
		CHECK(remaining - physical_memory_get_remaining() == physical_memory_round_up_allocation_size(0x6BF00));
		saved_game_files_initialize_for_new_map();
		bool writing = SDL_getenv("OPENH2_TEST_PROFILE_WRITES") != NULL;
		if (writing && !pass)
		{
			wchar_t name[] = L"Outside menu";
			CHECK(player_profile_new(_controller0, name) == NONE);
			CHECK(saved_game_files_get_last_error() == _saved_game_file_error_unknown);
		}
		saved_game_files_initialize_from_main_menu(writing ? 0 : NONE);
		long slots[2] = { NONE, NONE };
		word count = NUMBEROF(slots);
		player_profiles_enumerate_available_to_controller(_controller1, &count, slots, false);
		CHECK(!count && slots[0] == NONE);
		count = NUMBEROF(slots);
		player_profiles_enumerate_available_to_controller(_controller1, &count, slots, true);
		CHECK(count == 1 && slots[0] == ((123 + pass) << 22 | 1 << 21) && slots[1] == NONE);
		memset(&profile, 0xA5, sizeof(profile));
		CHECK(player_profile_get_by_name(L"Default", &profile, &index) && index == slots[0]);
		check_profile(&profile, L"Default");
		index = NONE;
		global_preferences_get_last_used_player_profile(_controller1, &index);
		CHECK(index == slots[0]);
		if (bad_name)
		{
			global_preferences_get_last_used_player_profile(_controller0, &index);
			CHECK(index == NONE);
		}
		CHECK(!player_profile_get(slots[0] | (1 << 8), &profile));
		CHECK(!player_profile_get_by_name(L"Missing", &profile, &index) && index == NONE);
		saved_game_files_make_up_to_date();
		if (writing)
			check_profile_writes(pass);
		else if (SDL_getenv("OPENH2_PLAYER_ROOT"))
			check_custom_profiles(123 + pass);
		else
		{
			count = NUMBEROF(slots);
			player_profiles_enumerate_available_to_controller(_controller1, &count, slots, false);
			CHECK(!count);
		}
		saved_game_files_dispose_from_old_map();
		saved_game_files_memory_dispose();
		physical_memory_stage_pop(_memory_stage_map_configuration);
		CHECK(physical_memory_get_remaining() == remaining);
		CHECK(!player_profile_get_by_name(L"Default", NULL, &index) && index == NONE);
	}
	saved_game_files_dispose();
	puts("Verified player storage");
}
