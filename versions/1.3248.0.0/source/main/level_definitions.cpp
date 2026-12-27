#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_globals.h"
#include "main/level_definitions.h"
#include "scenario/scenario.h"
#include <stddef.h>

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\main\\level_definitions.cpp"

struct s_halo_guid;

long legacy_map_id_from_guid(s_halo_guid const &map);

/* ---------- public code */

wchar_t const *campaign_ui_level_definition_get_name(s_campaign_ui_level_definition const *level_definition)
{
	match_assert(THIS_FILE, 161, level_definition);

	return level_definition->name[get_current_language()];
}

wchar_t const *campaign_ui_level_definition_get_description(s_campaign_ui_level_definition const *level_definition)
{
	match_assert(THIS_FILE, 168, level_definition);

	return level_definition->description[get_current_language()];
}

wchar_t const *multiplayer_ui_level_definition_get_name(s_multiplayer_ui_level_definition const *level_definition)
{
	match_assert(THIS_FILE, 175, level_definition);

	return level_definition->name[get_current_language()];
}

wchar_t const *multiplayer_ui_level_definition_get_description(s_multiplayer_ui_level_definition const *level_definition)
{
	match_assert(THIS_FILE, 182, level_definition);

	return level_definition->description[get_current_language()];
}

wchar_t const *multiplayer_map_level_definition_get_name(s_multiplayer_map_level_definition const *level_definition)
{
	match_assert(THIS_FILE, 189, level_definition);

	return level_definition->name[get_current_language()];
}

wchar_t const *multiplayer_map_level_definition_get_description(s_multiplayer_map_level_definition const *level_definition)
{
	match_assert(THIS_FILE, 196, level_definition);

	return level_definition->description[get_current_language()];
}

s_ui_levels_definition *ui_get_level_definitions(void)
{
	s_ui_levels_definition *result = NULL;
	s_game_globals *game_globals = scenario_get_game_globals();

	if (game_globals != NULL)
	{
		result = GAME_GLOBALS_GET_BLOCK_ELEMENT(game_globals, ui_levels, 0, s_ui_levels_definition);
	}

	return result;
}

s_runtime_levels_definition const *runtime_get_level_definitions(void)
{
	s_runtime_levels_definition const *result = NULL;
	scenario *scenario = global_scenario_try_and_get();

	if (scenario != NULL)
	{
		s_game_globals *game_globals = scenario_get_game_globals();

		if (game_globals != NULL)
		{
			result = GAME_GLOBALS_GET_BLOCK_ELEMENT(game_globals, runtime_levels, 0, s_runtime_levels_definition const);
		}
	}

	return result;
}

s_campaign_definition const *ui_global_get_campaign(long campaign_index)
{
	s_ui_levels_definition *ui_level_definitions = ui_get_level_definitions();
	s_campaign_definition const *result = NULL;

	if (ui_level_definitions != NULL && ui_level_definitions->campaigns.count > 0)
	{
		result = TAG_BLOCK_GET_ELEMENT(&ui_level_definitions->campaigns, campaign_index, s_campaign_definition);
	}

	return result;
}

s_campaign_ui_level_definition const *ui_global_get_campaign_level(long level_index)
{
	s_ui_levels_definition *ui_level_definitions = ui_get_level_definitions();
	s_campaign_ui_level_definition const *result = NULL;

	if (ui_level_definitions != NULL && ui_level_definitions->campaign_levels.count > 0)
	{
		result = TAG_BLOCK_GET_ELEMENT(&ui_level_definitions->campaign_levels, level_index, s_campaign_ui_level_definition);
	}

	return result;
}

s_multiplayer_ui_level_definition *ui_global_get_multiplayer_level(long level_index)
{
	s_ui_levels_definition *ui_level_definitions = ui_get_level_definitions();
	s_multiplayer_ui_level_definition *result = NULL;

	if (ui_level_definitions != NULL && ui_level_definitions->multiplayer_levels.count > 0)
	{
		result = TAG_BLOCK_GET_ELEMENT(&ui_level_definitions->multiplayer_levels, level_index, s_multiplayer_ui_level_definition);
	}

	return result;
}

s_campaign_runtime_level_definition *runtime_global_get_campaign_level(long level_index)
{
	s_runtime_levels_definition const *runtime_level_definitions = runtime_get_level_definitions();
	s_campaign_runtime_level_definition *result = NULL;

	if (runtime_level_definitions != NULL && runtime_level_definitions->campaign_levels.count > 0)
	{
		result = TAG_BLOCK_GET_ELEMENT(&runtime_level_definitions->campaign_levels, level_index, s_campaign_runtime_level_definition);
	}

	return result;
}

s_campaign_ui_level_definition const *levels_get_ui_campaign_map(s_halo_guid const &campaign_id, s_halo_guid const &map)
{
	s_ui_levels_definition *ui_level_definitions = ui_get_level_definitions();
	e_map_id map_id = (e_map_id)legacy_map_id_from_guid(map);
	s_campaign_ui_level_definition const *result = NULL;

	if (ui_level_definitions != NULL)
	{
		for (long i = 0; i < ui_level_definitions->campaign_levels.count; i++)
		{
			s_campaign_ui_level_definition const *level = ui_global_get_campaign_level(i);

			match_assert(THIS_FILE, 315, level);

			if (level->map_id == map_id)
			{
				result = level;
				break;
			}
		}
	}

	return result;
}
