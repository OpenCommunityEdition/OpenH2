/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/cseries_windows.h"
#include "game/players.h"
#include "main/main_screenshot.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "networking/tools/telnet_console.h"
#include "objects/damage.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "tag_files/tag_files.h"
#include "test/web_functions.h"
#include "text/unicode.h"
#include "units/units.h"

/* ---------- types */

struct s_test_telnet_globals
{
	bool status_enabled;
	unsigned long status_interval;
	unsigned long last_status_time;
};

struct s_multiplayer_death_info
{
	char damage_name[32];
	long killer_user_index;
	long dead_user_index;
	char killer_name[32];
	char dead_name[32];
	real_point3d killer_position;
	real_point3d dead_position;
};

/* ---------- prototypes */

static void test_telnet_output_player_position(void);

/* ---------- globals */

s_test_telnet_globals test_telnet_globals;

/* ---------- public code */

void test_web_map_snapshot(char const *name)
{
	screenshot_single_webmap(name);
}

void test_telnet_status_enable(bool enable)
{
	test_telnet_globals.status_enabled = enable;
}

void test_telnet_status_interval(long interval_milliseconds)
{
	test_telnet_globals.status_interval = interval_milliseconds;
}

void test_telnet_update(void)
{
	unsigned long time = system_milliseconds();

	if (test_telnet_globals.status_enabled
		&& test_telnet_globals.status_interval != 0
		&& time - test_telnet_globals.last_status_time >= test_telnet_globals.status_interval)
	{
		test_telnet_output_player_position();
		test_telnet_globals.last_status_time = time;
	}
}

void test_telnet_multiplayer_death(long dead_player_index, s_damage_aftermath_result_data const *result_data)
{
	if (test_telnet_globals.status_enabled && dead_player_index != NONE && result_data)
	{
		player_datum *dead_player = (player_datum *)datum_try_and_get(player_data, dead_player_index);

		if (dead_player && dead_player->unit_index != NONE)
		{
			unit_datum *killer_unit;
			s_multiplayer_death_info death_info;

			death_info.dead_user_index = dead_player->machine_user_index;
			killer_unit = NULL;

			csstrnzcpy(death_info.damage_name, "unknown", sizeof(death_info.damage_name));
			csstrnzcpy(death_info.killer_name, "unknown", sizeof(death_info.killer_name));
			csstrnzcpy(death_info.dead_name, "unknown", sizeof(death_info.dead_name));
			csmemset(&death_info.killer_position, 0, sizeof(death_info.killer_position));
			csmemset(&death_info.dead_position, 0, sizeof(death_info.dead_position));

			unit_get_body_position(dead_player->unit_index, &death_info.dead_position);
			wchar_string_to_ascii_string(dead_player->configuration.name, death_info.dead_name, sizeof(death_info.dead_name));

			killer_unit = (unit_datum *)object_try_and_get_and_verify_type(result_data->damage_owner.damage_owner_object_index, _object_mask_unit);

			if (killer_unit && killer_unit->unit.player_index != NONE)
			{
				long killer_index = killer_unit->unit.player_index;
				player_datum *killer = (player_datum *)datum_try_and_get(player_data, killer_index);

				if (killer)
				{
					death_info.killer_user_index = killer->machine_user_index;

					if (death_info.killer_user_index == dead_player_index)
					{
						death_info.killer_position = death_info.dead_position;
					}
					else if (killer->unit_index != NONE)
					{
						if (result_data->damage_definition_index != NONE)
						{
							csstrnzcpy(death_info.damage_name, tag_name_strip_path(tag_get_name(result_data->damage_definition_index)), sizeof(death_info.damage_name));
						}

						unit_get_body_position(killer->unit_index, &death_info.killer_position);
						wchar_string_to_ascii_string(killer->configuration.name, death_info.killer_name, sizeof(death_info.killer_name));
					}
				}
			}

			{
				char buffer[1024];

				csnzprintf(buffer, sizeof(buffer), "kill with %s: '%s' (%d) at %f, %f, %f killed '%s' (%d) at %f, %f, %f",
					death_info.damage_name,
					death_info.killer_name,
					death_info.killer_user_index,
					death_info.killer_position.x,
					death_info.killer_position.y,
					death_info.killer_position.z,
					death_info.dead_name,
					death_info.dead_user_index,
					death_info.dead_position.x,
					death_info.dead_position.y,
					death_info.dead_position.z);
				telnet_console_print(buffer);
			}
		}
	}
}

/* ---------- private code */

static void test_telnet_output_player_position(void)
{
	c_data_iterator<player_datum> iterator;

	iterator.begin(player_data);
	while (iterator.next())
	{
		player_datum *player = iterator.get_datum();

		if (player && player->unit_index != NONE)
		{
			real_point3d position = { 0.0f };
			char buffer[512] = { 0 };

			unit_get_body_position(player->unit_index, &position);
			csnzprintf(buffer, sizeof(buffer), "player pos %d: %f, %f, %f", player->machine_user_index, position.x, position.y, position.z);
			telnet_console_print(buffer);
		}
	}
}
