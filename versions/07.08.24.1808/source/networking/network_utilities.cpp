/*
NETWORK_UTILITIES.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "game/game_globals.h"
#include "game/multiplayer_definitions.h"
#include "game/players.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/random_math.h"
#include "memory/bitstream.h"
#include "memory/static_arrays.h"
#include "networking/network_event.h"
#include "networking/network_globals.h"
#include "networking/network_statistics.h"
#include "networking/network_utilities.h"
#include "networking/tools/network_debug_dump.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_text.h"
#include "saved_games/player_profile.h"
#include "scenario/scenario.h"
#include "shell/shell.h"
#include "shell/shell_xbox.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"

#include <stdlib.h>

/* ---------- constants */

enum
{
	k_bandwidth_profiler_period_msec = 2000,
#if defined(TAG_BUILD)
	k_network_local_executable_type = _network_executable_type_tags,
#elif defined(DEBUG)
	k_network_local_executable_type = _network_executable_type_debug,
#else
	k_network_local_executable_type = _network_executable_type_profile,
#endif
};

/* ---------- macros */

#define THIS_FILE "..\\networking\\network_utilities.cpp"

/* ---------- types */

struct s_bandwidth_profiler_globals
{
	c_network_time_statistics bandwidth[k_bandwidth_usage_type_count];
	e_bandwidth_usage_type current_type;
	long current_bits;
	bool pop_expected;
};

struct s_bandwidth_profiler_element
{
	e_bandwidth_usage_type usage_type;
	real bandwidth_kbps;
};

/* ---------- prototypes */

#ifdef _XBOX
extern "C" int __stdcall XSetNicknameW(wchar_t const *lpwszNickname, int bPreserveCase);
#endif

static int __cdecl bandwidth_qsort_compare(void const *p1, void const *p2);

/* ---------- globals */

static char const *k_bandwidth_usage_type_names[k_bandwidth_usage_type_count] =
{
	"control:motion",
	"control:prediction",
	"message",
	"sim:event",
	"sim:entity:creation",
	"sim:entity:update",
	"sim:entity:break_surf",
	"sim:entity:statborg",
	"sim:entity:game_engine",
	"sim:entity:player",
	"sim:entity:objects",
	"sim:entity:obj:unit",
	"sim:entity:obj:item",
	"sim:entity:obj:generic",
	"sim:entity:obj:vehicle",
	"sim:entity:obj:projectile",
	"sim:entity:obj:weapon",
	"sim:entity:obj:turret",
	"sim:entity:obj:device",
};

char const *k_network_executable_type_strings[k_network_executable_type_count] =
{
	"tags",
	"symbols",
	"debug",
	"profile",
	"release",
};

bool g_bandwidth_profiler = false;
bool g_bandwidth_profiler_initialized = false;
s_bandwidth_profiler_globals g_bandwidth_profiler_globals;

/* ---------- public code */

bool network_get_random_player_name(
	wchar_t *name,
	long name_length)
{
	bool success = false;
	s_game_globals *globals = scenario_get_game_globals();
	if (globals != NULL && globals->multiplayer_globals.index != NONE)
	{
		s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, globals->multiplayer_globals.index);
		match_assert(THIS_FILE, 95, multiplayer_globals);

		if (multiplayer_globals->universal.count > 0)
		{
			s_multiplayer_universal_globals_definition *multiplayer_universal = TAG_BLOCK_GET_ELEMENT(&multiplayer_globals->universal, 0, s_multiplayer_universal_globals_definition);
			match_assert(THIS_FILE, 100, multiplayer_universal);

			if (multiplayer_universal->random_names.index != NONE)
			{
				long const k_name_count = 100;
				long name_index = _random_range(get_local_random_seed_address(), NULL, THIS_FILE, 105, 0, k_name_count);
				string_id string = string_id_number(name_index);
				c_static_wchar_string<512> random_name;
				string_list_get_normal_string(multiplayer_universal->random_names.index, string, &random_name);
				ustrnzcpy(name, random_name, name_length);
				success = true;
			}
		}
	}

	return success;
}

bool network_get_unique_player_name(
	wchar_t *name,
	long name_length,
	wchar_t const *preferred_name,
	long existing_name_count,
	wchar_t const **existing_names)
{
	long const k_find_name_attempts = 100;
	long attempts = 0;
	bool name_found = false;
	long player_index;

	match_assert(THIS_FILE, 133, name);
	match_assert(THIS_FILE, 134, name_length>0);
	match_assert(THIS_FILE, 135, existing_name_count>=0 && existing_name_count<=k_maximum_players);
	match_assert(THIS_FILE, 136, existing_names);

	ustrnzcpy(name, L"", name_length);

	do
	{
		if (attempts == 0 && preferred_name != NULL && ustrlen(preferred_name) > 0)
		{
			ustrnzcpy(name, preferred_name, name_length);
		}
		else
		{
			bool random_name_available = network_get_random_player_name(name, name_length);
			if (!random_name_available)
			{
				NETWORK_EVENT(_network_event_level_error, ("utility: network_get_unique_player_name couldn't generate a random player name"));
				break;
			}
		}

		name_found = true;
		for (player_index = 0; player_index < existing_name_count; player_index++)
		{
			match_assert(THIS_FILE, 162, existing_names[player_index]!=NULL);
			if (ustrcmp(existing_names[player_index], name) == 0)
			{
				name_found = false;
				break;
			}
		}

		if (!name_found)
		{
			attempts++;
			if (attempts >= k_find_name_attempts)
			{
				NETWORK_EVENT(_network_event_level_error, ("utility: network_get_unique_player_name couldn't find a unique random player name after 100 attempts"));
				break;
			}
		}
	} while (!name_found);

	return name_found;
}

long network_get_unique_player_color(
	long desired_color,
	long existing_color_count,
	long const *existing_colors)
{
	long const k_find_color_attempts = 100;
	long const k_find_good_color_attempts = 10;
	long player_color = NONE;
	long attempts = 0;
	bool unique;

	match_assert(THIS_FILE, 198, existing_color_count>=0 && existing_color_count<=k_maximum_players);
	match_assert(THIS_FILE, 199, existing_colors);

	do
	{
		if (attempts == 0 && desired_color >= 0 && desired_color < player_profile_number_of_available_primary_colors())
		{
			player_color = desired_color;
		}
		else if (attempts <= k_find_good_color_attempts)
		{
			player_color = player_profile_get_random_good_color();
		}
		else
		{
			player_color = player_profile_get_random_color();
		}

		unique = true;
		for (long player_index = 0; player_index < existing_color_count; player_index++)
		{
			if (existing_colors[player_index] == player_color)
			{
				unique = false;
				break;
			}
		}

		attempts++;
	} while (!unique && attempts < k_find_color_attempts);

	if (!unique)
	{
		NETWORK_EVENT(_network_event_level_error, ("utility: network_get_unique_player_color couldn't find a unique random player color after 100 attempts"));
	}

	/* an original bug: this was meant to be player_color, which the caller never gets */
	return unique;
}

real_rgb_color network_get_team_color(
	short team_index)
{
	s_game_globals *globals = scenario_get_game_globals();
	real_rgb_color team_color = *global_real_rgb_pink;

	if (globals->multiplayer_globals.index != NONE)
	{
		s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, globals->multiplayer_globals.index);
		match_assert(THIS_FILE, 250, multiplayer_globals);

		s_multiplayer_universal_globals_definition *universal_data = TAG_BLOCK_GET_ELEMENT(&multiplayer_globals->universal, 0, s_multiplayer_universal_globals_definition);
		match_assert(THIS_FILE, 252, universal_data);

		if (team_index >= 0 && team_index < universal_data->team_colors.count)
		{
			team_color = *TAG_BLOCK_GET_ELEMENT(&universal_data->team_colors, team_index, real_rgb_color);
		}
	}

	return team_color;
}

void network_get_player_colors(
	short team_index,
	bool observer,
	s_player_appearance const *appearance,
	real_rgb_color change_colors[4])
{
	change_colors[0] = player_profile_get_rgb_color(appearance->change_color_index[_object_change_color_primary]);
	change_colors[1] = player_profile_get_rgb_color(appearance->change_color_index[_object_change_color_secondary]);
	change_colors[2] = player_profile_get_rgb_color(appearance->change_color_index[_object_change_color_tertiary]);
	change_colors[3] = player_profile_get_rgb_color(appearance->change_color_index[_object_change_color_quaternary]);

	if (observer)
	{
		change_colors[0] = *global_real_rgb_white;
		change_colors[1] = *global_real_rgb_white;
	}
	else if (team_index != NONE)
	{
		change_colors[0] = network_get_team_color(team_index);
		change_colors[1] = player_profile_get_rgb_color(appearance->change_color_index[_object_change_color_primary]);
	}
}

void network_set_machine_name_ascii(
	char const *name)
{
	wchar_t machine_name[16];

	match_assert(THIS_FILE, 297, name);

	/* the name is converted and then not used */
	ascii_string_to_wchar_string(name, machine_name, NUMBEROF(machine_name));
}

void network_set_machine_name(
	wchar_t const *name)
{
#ifdef _XBOX
	if (!XSetNicknameW(name, 1))
	{
		NETWORK_EVENT(_network_event_level_error, ("utility: XSetNickname() failed inside network_set_machine_name"));
	}
#else
	NETWORK_EVENT(_network_event_level_error, ("utility: network_set_machine_name not supported on pc"));
#endif
}

bool network_get_machine_name(
	wchar_t *name,
	long name_length)
{
	bool success = false;
	char system_identifier[256];

	if (shell_get_system_identifier(system_identifier, sizeof(system_identifier)) && system_identifier[0] != '\0')
	{
		ascii_string_to_wchar_string(system_identifier, name, name_length);
		success = true;
	}

	return success;
}

void network_remote_reporting_initialize(
	void)
{
	char const *title_string = shell_get_target();
	char const *build_identifier_string = BUILD_STRING "__" BUILD_CONFIGURATION;
	char system_identifier_string[160];

	if (!shell_get_system_identifier(system_identifier_string, sizeof(system_identifier_string)))
	{
		csstrnzcpy(system_identifier_string, "unknown_system", sizeof(system_identifier_string));
	}

	netdebug_initialize(title_string, build_identifier_string, system_identifier_string);
}

void network_remote_reporting_dispose(
	void)
{
	netdebug_dispose();
}

void network_get_build_identifiers(
	long *executable_type,
	long *executable_version,
	long *compatible_version)
{
	match_assert(THIS_FILE, 383, executable_type);
	match_assert(THIS_FILE, 384, executable_version);
	match_assert(THIS_FILE, 385, compatible_version);

	if (network_globals.ignore_version_checking)
	{
		*executable_type = _network_executable_type_symbols;
		*executable_version = NONE;
		*compatible_version = NONE;
	}
	else
	{
		*executable_type = k_network_local_executable_type;
		*executable_version = BUILD_NUMBER;
		*compatible_version = BUILD_NUMBER;
	}
}

bool network_build_is_compatible(
	long executable_type,
	long executable_version,
	long compatible_version)
{
	bool compatible = true;
	long local_executable_type;
	long local_executable_version;
	long local_compatible_version;

	network_get_build_identifiers(&local_executable_type, &local_executable_version, &local_compatible_version);

	compatible = compatible && executable_type == local_executable_type;
	compatible = compatible && executable_version >= local_compatible_version;
	compatible = compatible && local_executable_version >= compatible_version;

	return compatible;
}

/* new in 2007, the name is ours */
bool network_executable_type_is_compatible(
	long executable_type)
{
	bool compatible = true;
	long local_executable_type;
	long local_executable_version;
	long local_compatible_version;

	network_get_build_identifiers(&local_executable_type, &local_executable_version, &local_compatible_version);

	compatible = compatible && executable_type == local_executable_type;

	return compatible;
}

char const *network_describe_executable_type(
	long executable_type)
{
	char const *description = "<unknown>";

	if (executable_type >= 0 && executable_type < k_network_executable_type_count)
	{
		description = k_network_executable_type_strings[executable_type];
	}

	return description;
}

void bandwidth_profiler_record_push(
	e_bandwidth_usage_type usage_type,
	c_bitstream *bitstream)
{
	match_assert(THIS_FILE, 483, bitstream);

	if (!g_bandwidth_profiler_initialized)
	{
		for (long type_index = 0; type_index < k_bandwidth_usage_type_count; type_index++)
		{
			g_bandwidth_profiler_globals.bandwidth[type_index].initialize(k_bandwidth_profiler_period_msec);
		}
		g_bandwidth_profiler_globals.pop_expected = false;
		g_bandwidth_profiler_initialized = true;
	}

	if (bitstream->reading() && !bitstream->read_only_for_consistency())
	{
		match_assert(THIS_FILE, 498, !g_bandwidth_profiler_globals.pop_expected);
		g_bandwidth_profiler_globals.current_type = usage_type;
		g_bandwidth_profiler_globals.current_bits = bitstream->get_current_bit_position();
		g_bandwidth_profiler_globals.pop_expected = true;
	}
}

void bandwidth_profiler_record_pop(
	e_bandwidth_usage_type usage_type,
	c_bitstream *bitstream)
{
	match_assert(THIS_FILE, 512, bitstream);

	if (g_bandwidth_profiler_initialized && bitstream->reading() && !bitstream->read_only_for_consistency())
	{
		match_assert(THIS_FILE, 518, g_bandwidth_profiler_globals.pop_expected);
		match_assert(THIS_FILE, 519, g_bandwidth_profiler_globals.current_type == usage_type);
		match_assert(THIS_FILE, 520, (bitstream->get_current_bit_position() - g_bandwidth_profiler_globals.current_bits) >= 0);
		g_bandwidth_profiler_globals.bandwidth[usage_type].add_event(bitstream->get_current_bit_position() - g_bandwidth_profiler_globals.current_bits);
		g_bandwidth_profiler_globals.pop_expected = false;
	}
}

void bandwidth_profiler_render(
	void)
{
	if (g_bandwidth_profiler_initialized && g_bandwidth_profiler)
	{
		c_static_string<1024> temp_string;
		rectangle2d bounds = { 0 };
		short tab_stop = 320;

		draw_string_reset_state();
		draw_string_set_tab_stops(&tab_stop, 1);
		rasterizer_get_screen_bounds(&bounds);
		bounds.x0 += 50;
		bounds.y0 = 130;

		s_bandwidth_profiler_element entries[k_bandwidth_usage_type_count];
		for (long usage_type = 0; usage_type < k_bandwidth_usage_type_count; usage_type++)
		{
			entries[usage_type].usage_type = (e_bandwidth_usage_type)usage_type;
			entries[usage_type].bandwidth_kbps = g_bandwidth_profiler_globals.bandwidth[usage_type].average_values_per_second() / 1024.0f;
		}

		qsort(entries, k_bandwidth_usage_type_count, sizeof(s_bandwidth_profiler_element), bandwidth_qsort_compare);

		for (long index = 0; index < k_bandwidth_usage_type_count; index++)
		{
			e_bandwidth_usage_type type_index = entries[index].usage_type;
			real kbps = entries[index].bandwidth_kbps;
			temp_string.append_print("%s :|t%4.2fkbps|n", k_bandwidth_usage_type_names[type_index], kbps);
		}

		rasterizer_draw_string_lite(&bounds, temp_string.get_string());
		draw_string_reset_state();
	}
}

/* ---------- private code */

static int __cdecl bandwidth_qsort_compare(
	void const *p1,
	void const *p2)
{
	int result = 0;
	s_bandwidth_profiler_element const *tp1 = (s_bandwidth_profiler_element const *)p1;
	s_bandwidth_profiler_element const *tp2 = (s_bandwidth_profiler_element const *)p2;

	if (tp1->bandwidth_kbps >= tp2->bandwidth_kbps)
	{
		result = -1;
	}
	else
	{
		result = 1;
	}

	return result;
}
