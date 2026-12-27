/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/observer.h"
#include "cseries/cseries_errors.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_globals.h"
#include "game/players.h"
#include "hs/hs.h"
#include "input/input.h"
#include "interface/terminal.h"
#include "items/weapon_definitions.h"
#include "main/console.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"

#include <stdio.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\game\\cheats.cpp"

#ifdef _XBOX
#define CHEATS_FILE_PATH "d:\\cheats.txt"
#else // _XBOX
#define CHEATS_FILE_PATH "cheats.txt"
#endif // _XBOX

enum
{
	MAXIMUM_CHEAT_STRING_LENGTH = 200,
	MAXIMUM_CHEAT_REFERENCES = 16
};

/* ---------- prototypes */

static void cheat_objects(s_game_globals_tag_reference const *references, short name_count);
static long cheat_player_index(void);

/* ---------- globals */

cheat_globals cheat;
static char cheat_strings[NUMBER_OF_GAMEPAD_BUTTONS][MAXIMUM_CHEAT_STRING_LENGTH];

/* ---------- code */

void cheats_initialize(void)
{
	csmemset(cheat_strings, 0, sizeof(cheat_strings));
}

void cheats_dispose(void)
{
}

void cheats_initialize_for_new_map(void)
{
	cheats_load();
}

void cheats_dispose_from_old_map(void)
{
}

bool cheats_process_gamepad(long user_index, gamepad_state const *gamepad)
{
	bool inhibit_input = false;

	if (cheat.controller_enabled && gamepad && user_index != NONE && !game_is_networked() && gamepad->button_frames[_gamepad_binary_button_back] > 0)
	{
		inhibit_input = true;

		for (long button_index = 0; button_index < NUMBER_OF_GAMEPAD_BUTTONS; button_index++)
		{
			if (cheat_strings[button_index][0] && gamepad->button_frames[button_index] == 1)
			{
				console_printf(cheat_strings[button_index]);

				if (!hs_compile_and_evaluate(cheat_strings[button_index], true))
				{
					cheat_strings[button_index][0] = '\0';
				}
			}
		}
	}

	return inhibit_input;
}

void cheats_load(void)
{
	FILE *cheat_file = fopen(CHEATS_FILE_PATH, "r");

	if (cheat_file)
	{
		short button_index;

		for (button_index = 0; button_index < NUMBER_OF_GAMEPAD_BUTTONS; button_index++)
		{
			char filebuf[MAXIMUM_CHEAT_STRING_LENGTH];

			if (fgets(filebuf, sizeof(filebuf) - 1, cheat_file))
			{
				char *token = strtok_debug(filebuf, "\r\n\t;");

				if (token == filebuf)
				{
					if (button_index == _gamepad_binary_button_back || button_index == _gamepad_binary_button_start)
					{
						error(_error_silent, "Cannot execute cheats attached to the back or start button");
					}
					else
					{
						csstrnzcpy(cheat_strings[button_index], token, sizeof(cheat_strings[button_index]));
					}
				}
			}
			else
			{
				break;
			}
		}

		fclose(cheat_file);
	}
}

void cheat_all_weapons(void)
{
	s_game_globals *game_globals = scenario_get_game_globals();
	s_game_globals_tag_reference *references = game_globals->weapon_list.count ? TAG_BLOCK_GET_ELEMENT(&game_globals->weapon_list, 0, s_game_globals_tag_reference) : NULL;

	if (references)
	{
		cheat_objects(game_globals->weapon_list.count ? TAG_BLOCK_GET_ELEMENT(&game_globals->weapon_list, 0, s_game_globals_tag_reference) : NULL, (short)game_globals->weapon_list.count);
	}
	else
	{
		long weapon_definition_index = NONE;
		short weapon_count = 0;
		s_game_globals_tag_reference weapon_references[MAXIMUM_CHEAT_REFERENCES];
		tag_iterator iterator;

		tag_iterator_new(&iterator, WEAPON_DEFINITION_TAG);

		while ((weapon_definition_index = tag_iterator_next(&iterator)) != NONE && weapon_count < NUMBEROF(weapon_references))
		{
			weapon_references[weapon_count++].reference.index = weapon_definition_index;
		}

		cheat_objects(weapon_references, weapon_count);
	}
}

void cheat_all_powerups(void)
{
	s_game_globals *game_globals = scenario_get_game_globals();

	cheat_objects(game_globals->cheat_powerups.count ? TAG_BLOCK_GET_ELEMENT(&game_globals->cheat_powerups, 0, s_game_globals_tag_reference) : NULL, (short)game_globals->cheat_powerups.count);
}

void cheat_all_vehicles(void)
{
	s_game_globals *game_globals = scenario_get_game_globals();

	if (game_globals->multiplayer_information.count)
	{
		cheat_objects((s_game_globals_tag_reference *)TAG_BLOCK_GET_ELEMENT(&game_globals->multiplayer_information, 0, s_game_globals_multiplayer_information)->vehicles.address, (short)TAG_BLOCK_GET_ELEMENT(&game_globals->multiplayer_information, 0, s_game_globals_multiplayer_information)->vehicles.count);
	}
	else
	{
		tag_iterator iterator;
		s_game_globals_tag_reference vehicle_references[MAXIMUM_CHEAT_REFERENCES];
		long vehicle_definition_index = NONE;
		short vehicle_count = 0;

		tag_iterator_new(&iterator, VEHICLE_DEFINITION_TAG);

		while ((vehicle_definition_index = tag_iterator_next(&iterator)) != NONE && vehicle_count < NUMBEROF(vehicle_references))
		{
			unit_definition *vehicle_definition = (unit_definition *)tag_get(VEHICLE_DEFINITION_TAG, vehicle_definition_index);

			if (vehicle_definition->unit.powered_seats.count > 0)
			{
				char const *tag_name = tag_get_name(vehicle_definition_index);

				vehicle_references[vehicle_count++].reference.index = vehicle_definition_index;
			}
		}

		cheat_objects(vehicle_references, vehicle_count);
	}
}

void cheat_teleport_to_camera(void)
{
	long user_index = players_first_active_user();

	if (user_index != NONE)
	{
		observer_result const *result = observer_get_camera(user_index);

		match_assert(THIS_FILE, 249, result);

		if (result->location.cluster_index != NONE)
		{
			long unit_index = players_user_is_active(user_index) ? player_get(player_index_from_user_index(user_index))->unit_index : NONE;

			if (unit_index != NONE)
			{
				long object_index = object_get_ultimate_parent(unit_index);

				object_set_position(object_index, &result->position, NULL, NULL);
			}
		}
		else
		{
			terminal_printf(global_real_argb_orange, "Camera is outside BSP... cannot initiate teleportation...");
		}
	}
}

void cheat_active_camouflage(void)
{
	cheat_active_camouflage_by_user(players_first_active_user());
}

void cheat_active_camouflage_by_user(long user_index)
{
	if (user_index >= 0 && user_index < k_number_of_users)
	{
		long unit_index = players_user_is_active(user_index) ? player_get(player_index_from_user_index(user_index))->unit_index : NONE;

		if (unit_index != NONE)
		{
			unit_datum *unit = unit_get(unit_index);

			unit->unit.active_camouflage = 1.0f;

			if (TEST_FLAG(unit->unit.flags, _unit_active_camouflaged_bit))
			{
				SET_FLAG(unit->unit.flags, _unit_super_camouflaged_bit, true);
			}

			SET_FLAG(unit->unit.flags, _unit_active_camouflaged_bit, true);
		}
	}
}

/* ---------- private code */

static void cheat_objects(s_game_globals_tag_reference const *references, short name_count)
{
	real const placed_height = 0.8f;
	real placed_radius = 0.0f;
	long player_index = cheat_player_index();
	short name_index;

	for (name_index = 0; name_index < name_count; name_index++)
	{
		long definition_index = references[name_index].reference.index;

		if (definition_index != NONE)
		{
			object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, definition_index);

			placed_radius = MAX(placed_radius, object_definition->object.bounding_radius + 1.5f);
		}
	}

	if (player_index != NONE)
	{
		player_datum *player = player_get(player_index);
		real_point3d origin;
		real_vector3d forward;
		real_vector3d up;

		object_get_origin(player->unit_index, &origin);
		object_get_orientation(player->unit_index, &forward, &up);

		for (name_index = 0; name_index < name_count; name_index++)
		{
			long definition_index = references[name_index].reference.index;

			if (definition_index != NONE)
			{
				object_placement_data data;
				real angle = arctangent(forward.i, forward.j) + name_index * (2.0f * _pi) / name_count;

				object_placement_data_new(&data, definition_index, NONE);
				data.position.x = origin.x + cosine(angle) * placed_radius;
				data.position.y = origin.y + sine(angle) * placed_radius;
				data.position.z = origin.z + placed_height;
				data.forward = forward;
				data.up = up;

				object_new(&data);
			}
		}
	}
}

static long cheat_player_index(void)
{
	long result_index = NONE;
	c_data_iterator<player_datum> player_iterator;

	player_iterator.begin(player_data);

	while (player_iterator.next())
	{
		player_datum *player = player_iterator.get_datum();

		if (player->unit_index != NONE)
		{
			result_index = player_iterator.get_index();
			break;
		}
	}

	return result_index;
}
