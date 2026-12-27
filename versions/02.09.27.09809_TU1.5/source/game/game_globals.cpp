/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "game/campaign.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_globals.h"
#include "game/multiplayer_definitions.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\game\\game_globals.cpp"

enum
{
	_material_type_dirt = 0,
	_material_type_sand,
	_material_type_stone,
	_material_type_snow,
	_material_type_wood,
	_material_type_metal_hollow,
	_material_type_metal_thin,
	_material_type_metal_thick,
	_material_type_rubber,
	_material_type_glass,
	_material_type_force_field,
	_material_type_grunt,
	_material_type_hunter_armor,
	_material_type_hunter_skin,
	_material_type_elite,
	_material_type_jackal,
	_material_type_jackal_energy_shield,
	_material_type_engineer_skin,
	_material_type_engineer_force_field,
	_material_type_flood_combat_form,
	_material_type_flood_carrier_form,
	_material_type_cyborg_armor,
	_material_type_cyborg_energy_shield,
	_material_type_human_armor,
	_material_type_human_skin,
	_material_type_sentinel,
	_material_type_monitor,
	_material_type_plastic,
	_material_type_water,
	_material_type_leaves,
	_material_type_elite_energy_shield,
	_material_type_ice,
	_material_type_hunter_shield,
	NUMBER_OF_MATERIAL_TYPES
};

/* ---------- types */

struct s_game_globals_difficulty_information
{
	real game_difficulty_values[NUMBER_OF_GAME_DIFFICULTY_VALUES][k_campaign_difficulty_levels_count];
	dword unused[21];
};

/* ---------- prototypes */

char const *material_get_name(short material_type);
static real game_difficulty_get_value_by_difficulty(short value_type, short difficulty);

/* ---------- globals */

short const global_difficulty_friend_settings[NUMBER_OF_GAME_DIFFICULTY_VALUES] =
{
	_game_difficulty_friend_damage_scale,
	_game_difficulty_friend_vitality_scale,
	_game_difficulty_friend_shield_scale,
	_game_difficulty_friend_recharge_scale,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE
};

char const *global_material_type_strings[NUMBER_OF_MATERIAL_TYPES] =
{
	"dirt",
	"sand",
	"stone",
	"snow",
	"wood",
	"metal (hollow)",
	"metal (thin)",
	"metal (thick)",
	"rubber",
	"glass",
	"force field",
	"grunt",
	"hunter armor",
	"hunter skin",
	"elite",
	"jackal",
	"jackal energy shield",
	"engineer skin",
	"engineer force field",
	"flood combat form",
	"flood carrier form",
	"cyborg armor",
	"cyborg energy shield",
	"human armor",
	"human skin",
	"sentinel",
	"monitor",
	"plastic",
	"water",
	"leaves",
	"elite energy shield",
	"ice",
	"hunter shield"
};

/* ---------- code */

char const *material_get_name(short material_type)
{
	if (material_type != NONE)
	{
		match_assert(THIS_FILE, 1760, material_type>=0 && material_type<NUMBER_OF_MATERIAL_TYPES);

		return global_material_type_strings[material_type];
	}

	return "NONE";
}

real game_difficulty_get_value(short value_type)
{
	return game_difficulty_get_value_by_difficulty(value_type, game_difficulty_level_get());
}

static real game_difficulty_get_value_by_difficulty(short value_type, short difficulty)
{
	real value = 1.0f;
	s_game_globals *game_globals = scenario_get_game_globals();

	match_assert(THIS_FILE, 1777, (value_type >= 0) && (value_type < NUMBER_OF_GAME_DIFFICULTY_VALUES));

	if (game_globals)
	{
		s_game_globals_difficulty_information *information = game_globals->difficulty_information.count ? TAG_BLOCK_GET_ELEMENT(&game_globals->difficulty_information, 0, s_game_globals_difficulty_information) : NULL;

		if (information)
		{
			difficulty = PIN(difficulty, 0, k_campaign_difficulty_levels_count - 1);
			value = information->game_difficulty_values[value_type][difficulty];
		}
	}

	return value;
}

real game_difficulty_get_team_value(short value_type, short team_index)
{
	short difficulty = game_difficulty_level_get();

	if (game_is_multiplayer())
	{
		difficulty = _campaign_difficulty_level_normal;
	}
	else if (game_is_campaign() && !game_team_is_enemy(_campaign_team_player, team_index))
	{
		match_assert(THIS_FILE, 1812, (value_type >= 0) && (value_type < NUMBER_OF_GAME_DIFFICULTY_VALUES));

		if (global_difficulty_friend_settings[value_type] == NONE)
		{
			difficulty = _campaign_difficulty_level_normal;
		}
		else
		{
			value_type = global_difficulty_friend_settings[value_type];
		}
	}

	return game_difficulty_get_value_by_difficulty(value_type, difficulty);
}

long game_globals_get_weapon(s_game_globals *globals, long weapon_index)
{
	s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, globals->multiplayer_globals.index);
	s_multiplayer_runtime_globals_definition *runtime_globals = TAG_BLOCK_GET_ELEMENT(&multiplayer_globals->runtime, 0, s_multiplayer_runtime_globals_definition);
	tag_reference *weapon_selection = TAG_BLOCK_GET_ELEMENT(&runtime_globals->weapons, weapon_index, tag_reference);
	long weapon_definition_index = weapon_selection->index;

	return weapon_definition_index;
}

e_language get_map_language(void)
{
	e_language language = _language_english;
	struct scenario *scenario = global_scenario_try_and_get();

	if (scenario)
	{
		s_game_globals *globals = scenario_get_game_globals();

		if (globals->language >= 0 && globals->language < k_language_count)
		{
			language = globals->language;
		}
	}

	return language;
}
