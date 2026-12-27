/* ---------- headers */

#include "entry_profiles.inc"
#include "cache/physical_memory_map.h"
#include "input/input.h"
#include "main/game_preferences.h"
#include "saved_games/saved_game_files_async_windows.h"
#include "text/text_group.h"

#include <stdio.h>
#include <stdlib.h>

/* ---------- constants */

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "profile line %d failed: %s\n", __LINE__, #test); exit(1); } } while (0)

static_assert(sizeof(s_player_profile) == 0x1E0);
static_assert(__builtin_offsetof(s_player_profile, name) == 8);
static_assert(__builtin_offsetof(s_player_profile, controller_settings) == 0xFC);
static_assert(__builtin_offsetof(s_player_profile, appearance) == 0x118);

/* ---------- code */

/* Built-in profiles need neither a loaded string list nor a disk read. */
bool multilingual_unicode_string_list_test_string(long, string_id) { abort(); }
char const *string_id_get_string_const(string_id) { abort(); }
void error(e_error_category, e_error_priority, char const *, ...) { abort(); }
bool saved_game_async_queue_read(char const *, void *, long, bool, s_saved_game_io_completion *) { abort(); }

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

void check_player_profiles(void)
{
	char root[8];
	saved_game_files_initialize();
	CHECK(!strcmp(saved_game_files_build_ascii_memory_unit_pathname(_memory_unit_hard_drive, root, sizeof(root)), "u:\\"));
	s_player_profile profile;
	long index;
	memset(&profile, 0xA5, sizeof(profile));
	CHECK(player_profile_get_by_name(L"", &profile, &index) && index == NONE);
	check_profile(&profile, L"Guest");
	CHECK(!player_profile_get_by_name(L"Default", NULL, &index) && index == NONE);
	long remaining = physical_memory_get_remaining();
	for (long pass = 0; pass < 2; pass++)
	{
		physical_memory_stage_push(_memory_stage_map_configuration);
		saved_game_files_memory_initialize(_map_memory_configuration_multiplayer);
		CHECK(physical_memory_get_remaining() < remaining);
		saved_game_files_initialize_for_new_map();
		saved_game_files_initialize_from_main_menu(NONE);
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
		CHECK(!player_profile_get(slots[0] | (1 << 8), &profile));
		CHECK(!player_profile_get_by_name(L"Missing", &profile, &index) && index == NONE);
		saved_game_files_dispose_from_old_map();
		saved_game_files_memory_dispose();
		physical_memory_stage_pop(_memory_stage_map_configuration);
		CHECK(physical_memory_get_remaining() == remaining);
		CHECK(!player_profile_get_by_name(L"Default", NULL, &index) && index == NONE);
	}
	saved_game_files_dispose();
	puts("Verified player storage");
}
