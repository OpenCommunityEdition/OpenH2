/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "interface/user_interface.h"
#include "interface/user_interface_multiplayer_game_settings_group.h"
#include "interface/user_interface_widget_group.h"
#include "main/console.h"
#include "math/real_math.h"
#include "saved_games/game_variant.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "text/text_group.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\interface\\user_interface_multiplayer_game_settings_group.cpp"

#ifdef TAG_BUILD
enum
{
	k_maximum_text_value_pairs_new_per_block = 32,
	k_maximum_text_value_pair_blocks = 32,
	k_maximum_game_setting_blocks = 40,
	k_number_of_editable_game_variant_parameters = k_number_of_game_variant_parameters,
	k_maximum_default_variants = 100
};
#endif

enum e_variant_parameter_type
{
	_variant_parameter_type_word_flag = 0,
	_variant_parameter_type_long_flag,
	_variant_parameter_type_bool,
	_variant_parameter_type_byte,
	_variant_parameter_type_short,
	_variant_parameter_type_long,
	_variant_parameter_type_real,
	k_number_of_variant_parameter_types
};

/* ---------- types */

struct s_text_value_pair_tag_reference
{
	tag_reference definition;
};

union u_variant_conversion_factor
{
	long flag_bit;
	real scale;
};

typedef void (*variant_parameter_type_and_offset_function)(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor);

/* ---------- prototypes */

#ifdef TAG_BUILD
static char *text_value_pair_reference_block_format(long tag_index, tag_block *block, long element_index, char *string, long size);
#endif

/* ---------- tag definitions */

#ifdef TAG_BUILD

static TAG_REFERENCE_DEFINITION(text_value_pair_value_pairs_reference, TEXT_VALUE_PAIR_DEFINITION_TAG);
extern tag_reference_definition global_multilingual_unicode_string_list_reference;
extern tag_reference_definition global_user_interface_screen_widget_reference;

TAG_ENUM(variant_setting_edit_reference_setting_category_enum, k_number_of_game_engine_settings)
{
	"match-ctf",
	"match-slayer",
	"match-oddball",
	"match-king",
	"match-race",
	"match-headhunter",
	"match-juggernaut",
	"match-territories",
	"match-assault",
	"players",
	"OBSOLETE",
	"vehicles",
	"equipment",
	"game-ctf",
	"game-slayer",
	"game-oddball",
	"game-king",
	"game-race",
	"game-headhunter",
	"game-juggernaut",
	"game-territories",
	"game-assault",
	"quick options-ctf",
	"quick options-slayer",
	"quick options-oddball",
	"quick options-king",
	"quick options-race",
	"quick options-headhunter",
	"quick options-juggernaut",
	"quick options-territories",
	"quick options-assault",
	"team-ctf",
	"team-slayer",
	"team-oddball",
	"team-king",
	"team-race",
	"team-headhunter",
	"team-juggernaut",
	"team-territories",
	"team-assault"
};

TAG_ENUM(text_value_pair_definition_parameter_enum, k_number_of_game_variant_parameters)
{
	"match round setting",
	"match ctf score to win",
	"match slayer score to win round",
	"match oddball score to win round",
	"match king score to win round",
	"match race score to win round",
	"match headhunter score to win round",
	"match juggernaut score to win round",
	"match territories score to win round",
	"match assault score to win round",
	"match round time limit",
	"match rounds reset map",
	"match tie resolution",
	"match observers",
	"match join in progress",
	"maximum players",
	"lives per round",
	"respawn time",
	"suicide penalty",
	"shields",
	"motion sensor",
	"invisibility",
	"team changing",
	"team scoring",
	"friendly fire",
	"team respawn setting",
	"betrayal respawn penalty",
	"team killer management",
	"slayer bonus points",
	"slayer suicide point loss",
	"slayer death point loss",
	"headhunter moving head bin",
	"headhunter point multiplier",
	"headhunter suicide point loss",
	"headhunter death point loss",
	"headhunter uncontested bin",
	"headhunter speed with heads",
	"headhunter max heads carried",
	"king uncontested hill",
	"king team time multiplier",
	"king moving hill",
	"king extra damage on hill",
	"king dmg resistance on hill",
	"oddball ball spawn count",
	"oddball ball hit damage",
	"oddball speed with ball",
	"oddball driving gunning with ball",
	"oddball waypoint to ball",
	"race random track",
	"race uncontested flag",
	"ctf game type",
	"ctf sudden death",
	"ctf flag may be returned",
	"ctf flag at home to score",
	"ctf flag reset time",
	"ctf speed with flag",
	"ctf flag hit damage",
	"ctf driving gunning with flag",
	"ctf waypoint to own flag",
	"assault game type",
	"assault sudden death",
	"assault detonation time",
	"assault bomb at home to score",
	"assault arming time",
	"assault speed with bomb",
	"assault bomb hit damage",
	"assault driving gunning with bomb",
	"assault waypoint to own bomb",
	"juggernaut betrayal point loss",
	"juggernaut juggy extra damage",
	"juggernaut juggy infinite ammo",
	"juggernaut juggy overshields",
	"juggernaut juggy active camo",
	"juggernaut juggy motion sensor",
	"territories territory count",
	"veh. respawn",
	"veh. primary light land",
	"veh. secondary light land",
	"veh. primary heavy land",
	"veh. primary flying",
	"veh. secondary heavy land",
	"veh. primary turret",
	"veh. secondary turret",
	"equip. weapons on map",
	"equip. overshields on map",
	"equip. active camo on map",
	"equip. grenades on map",
	"equip. weapon respawn times",
	"equip. starting grenades",
	"equip. primary starting equipment",
	"UNS. max. living players",
	"UNS. teams enabled",
	"UNS. assault bomb may be returned",
	"UNS. max. teams",
	"UNS. equip. secondary starting equipment",
	"UNS. assault fuse time",
	"UNS. juggy movement",
	"UNS. sticky fuse",
	"UNS. terr. contest time",
	"UNS. terr. control time",
	"UNS. oddb. carr. invis",
	"UNS. king invis in hill",
	"UNS. ball carr. dmg. resis.",
	"UNS. king dmg. res. in hill",
	"UNS. players ex. dmg",
	"UNS. players dmg. resis.",
	"UNS. ctf carr. dmg. resis.",
	"UNS. ctf carr. invis.",
	"UNS. juggy dmg. resis.",
	"UNS. bomb carr. dmg. resis.",
	"UNS. bomb carr. invis.",
	"UNS. force even teams"
};

TAG_FLAGS(text_value_pair_reference_flags, 1)
{
	"default setting"
};

TAG_BLOCK(text_value_pair_reference_block, k_maximum_text_value_pairs_new_per_block, sizeof(s_text_value_pair_reference_new), NULL, text_value_pair_reference_block_format, NULL)
{
	{ _field_long_flags, "flags", &text_value_pair_reference_flags },
	{ _field_long_integer, "value" },
	{ _field_string_id, "label string id" },
	FIELD_TERMINATOR
};

TAG_GROUP(text_value_pair_definition, TEXT_VALUE_PAIR_DEFINITION_TAG, 1, sizeof(s_text_value_pair_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL)
{
	{ _field_long_enum, "parameter", &text_value_pair_definition_parameter_enum },
	FIELD_PAD(4),
	{ _field_tag_reference, "string list", &global_multilingual_unicode_string_list_reference },
	{ _field_string_id, "title text" },
	{ _field_string_id, "header text" },
	{ _field_string_id, "description text" },
	{ _field_block, "text value pairs", &text_value_pair_reference_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(text_value_pair_block, k_maximum_text_value_pair_blocks, sizeof(s_text_value_pair_tag_reference), NULL, NULL, NULL)
{
	{ _field_tag_reference, "value pairs^", &text_value_pair_value_pairs_reference },
	FIELD_TERMINATOR
};

TAG_BLOCK(null_block, 0, 0, NULL, NULL, NULL)
{
	FIELD_TERMINATOR
};

TAG_BLOCK(variant_setting_edit_reference_block, k_maximum_game_setting_blocks, sizeof(s_variant_setting_edit_reference), NULL, NULL, NULL)
{
	{ _field_long_enum, "setting category^", &variant_setting_edit_reference_setting_category_enum },
	FIELD_PAD(4),
	{ _field_block, "options", &text_value_pair_block },
	{ _field_block, "", &null_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(default_variant_settings_block, k_number_of_editable_game_variant_parameters, sizeof(s_default_variant_setting), NULL, NULL, NULL)
{
	{ _field_long_enum, "setting category^", &text_value_pair_definition_parameter_enum },
	{ _field_long_integer, "value" },
	FIELD_TERMINATOR
};

TAG_ENUM(default_variants_variant_type_enum, k_game_variant_type_count)
{
	"slayer",
	"oddball",
	"juggernaut",
	"king",
	"ctf",
	"invasion",
	"territories"
};

TAG_BLOCK(default_variants_block, k_maximum_default_variants, sizeof(s_default_variant_definition), NULL, NULL, NULL)
{
	{ _field_string_id, "variant name^" },
	{ _field_long_enum, "variant type", &default_variants_variant_type_enum },
	{ _field_block, "settings", &default_variant_settings_block },
	{ _field_char_integer, "description index" },
	FIELD_PAD(3),
	FIELD_TERMINATOR
};

TAG_STRUCT(create_new_variant_struct, 'cnvs', "", sizeof(s_default_variant_definition))
{
	{ _field_string_id, "" },
	{ _field_long_enum, "", &default_variants_variant_type_enum },
	{ _field_block, "settings", &default_variant_settings_block },
	{ _field_char_integer, "" },
	FIELD_PAD(3),
	FIELD_TERMINATOR
};

TAG_GROUP(multiplayer_variant_settings_interface_definition, MULTIPLAYER_VARIANT_SETTINGS_INTERFACE_DEFINITION_TAG, 1, sizeof(s_multiplayer_variant_settings_interface_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL)
{
	{ _field_tag_reference, "", &global_user_interface_screen_widget_reference },
	{ _field_tag_reference, "", &global_user_interface_screen_widget_reference },
	{ _field_tag_reference, "", &global_user_interface_screen_widget_reference },
	{ _field_block, "game engine settings", &variant_setting_edit_reference_block },
	{ _field_tag_reference, "default variant strings", &global_multilingual_unicode_string_list_reference },
	{ _field_block, "default variants", &default_variants_block },
	FIELD_EXPLANATION("create new slayer variant", ""),
	{ _field_struct, "", &create_new_variant_struct },
	FIELD_EXPLANATION("create new king of the hill variant", ""),
	{ _field_struct, "", &create_new_variant_struct },
	FIELD_CUSTOM('hide'),
	{ _field_struct, "", &create_new_variant_struct },
	FIELD_CUSTOM('edih'),
	FIELD_EXPLANATION("create new oddball variant", ""),
	{ _field_struct, "", &create_new_variant_struct },
	FIELD_EXPLANATION("create new juggernaut variant", ""),
	{ _field_struct, "", &create_new_variant_struct },
	FIELD_CUSTOM('hide'),
	{ _field_struct, "", &create_new_variant_struct },
	FIELD_CUSTOM('edih'),
	FIELD_EXPLANATION("create new capture the flag variant", ""),
	{ _field_struct, "", &create_new_variant_struct },
	FIELD_EXPLANATION("create new assault variant", ""),
	{ _field_struct, "", &create_new_variant_struct },
	FIELD_EXPLANATION("create new territories variant", ""),
	{ _field_struct, "", &create_new_variant_struct },
	FIELD_CUSTOM('hide'),
	{ _field_array_start, "unused_create_new_variants", (void *)7 },
	{ _field_struct, "", &create_new_variant_struct },
	FIELD_ARRAY_END,
	FIELD_CUSTOM('edih'),
	FIELD_TERMINATOR
};

#endif // TAG_BUILD

/* ---------- code */

#ifdef TAG_BUILD
static char *text_value_pair_reference_block_format(long tag_index, tag_block *block, long element_index, char *string, long size)
{
	s_text_value_pair_reference_new const *pair = TAG_BLOCK_GET_ELEMENT(block, element_index, s_text_value_pair_reference_new);

	csnzprintf(
		string,
		size,
		"%d: %s%s",
		pair->value,
		string_id_get_string_const(pair->text),
		TEST_BIT(pair->flags, _default_setting_bit) ? " (default)" : "");

	return string;
}
#endif

s_text_value_pair_definition const *get_text_value_pair_definition(e_game_variant_parameter parameter)
{
	s_text_value_pair_definition const *definition = NULL;
	s_multiplayer_variant_settings_interface_definition const *settings_interface = get_multiplayer_variant_settings_interface_definition();

	if (settings_interface != NULL)
	{
		for (long setting_index = 0; setting_index < settings_interface->game_engine_settings.count && definition == NULL; setting_index++)
		{
			s_variant_setting_edit_reference const *setting =
				(s_variant_setting_edit_reference const *)settings_interface->game_engine_settings.address + setting_index;

			for (long option_index = 0; option_index < setting->editing_options.count && definition == NULL; option_index++)
			{
				tag_reference const *option_reference =
					(tag_reference const *)setting->editing_options.address + option_index;

				if (option_reference->index != NONE)
				{
					s_text_value_pair_definition const *option_definition =
						(s_text_value_pair_definition const *)tag_get(TEXT_VALUE_PAIR_DEFINITION_TAG, option_reference->index);

					if (option_definition->parameter == parameter)
					{
						definition = option_definition;
					}
				}
			}
		}
	}

	return definition;
}

s_variant_setting_edit_reference const *get_variant_setting_edit_reference(e_game_engine_setting setting)
{
	s_variant_setting_edit_reference const *reference = NULL;
	s_multiplayer_variant_settings_interface_definition const *settings_interface = get_multiplayer_variant_settings_interface_definition();

	if (settings_interface != NULL)
	{
		for (long setting_index = 0; setting_index < settings_interface->game_engine_settings.count && reference == NULL; setting_index++)
		{
			s_variant_setting_edit_reference const *current_setting =
				(s_variant_setting_edit_reference const *)settings_interface->game_engine_settings.address + setting_index;

			if (current_setting->setting == setting)
			{
				reference = current_setting;
			}
		}
	}

	return reference;
}

s_multiplayer_variant_settings_interface_definition const *get_multiplayer_variant_settings_interface_definition(void)
{
	s_user_interface_tag_globals const *globals;
	s_multiplayer_variant_settings_interface_definition const *definition = NULL;

	globals = user_interface_tag_globals_try_and_get();
	if (globals != NULL && globals->multiplayer_variant_settings_interface.index != NONE)
	{
		definition = (s_multiplayer_variant_settings_interface_definition const *)tag_get(
			MULTIPLAYER_VARIANT_SETTINGS_INTERFACE_DEFINITION_TAG,
			globals->multiplayer_variant_settings_interface.index);
	}

	return definition;
}

s_text_value_pair_reference_new const *get_text_value_pair_by_index(s_text_value_pair_definition const *definition, short index)
{
	match_assert(THIS_FILE, 475, definition!=NULL);

	s_text_value_pair_reference_new const *pair;
	if (index >= 0 && index < definition->text_value_pairs.count)
	{
		pair = (s_text_value_pair_reference_new const *)definition->text_value_pairs.address + index;
	}
	else
	{
		pair = NULL;
	}

	return pair;
}

s_text_value_pair_reference_new const *get_text_value_pair_by_value(s_text_value_pair_definition const *definition, long value)
{
	s_text_value_pair_reference_new const *pair = NULL;

	match_assert(THIS_FILE, 494, definition!=NULL);

	for (long index = 0; index < definition->text_value_pairs.count && pair == NULL; index++)
	{
		s_text_value_pair_reference_new const *current_pair =
			(s_text_value_pair_reference_new const *)definition->text_value_pairs.address + index;

		if (current_pair->value == value)
		{
			pair = current_pair;
		}
	}

	return pair;
}

s_text_value_pair_reference_new const *get_default_text_value_pair(s_text_value_pair_definition const *definition)
{
	match_assert(THIS_FILE, 513, definition!=NULL);

	s_text_value_pair_reference_new const *default_pair =
		(s_text_value_pair_reference_new const *)definition->text_value_pairs.address;

	for (long index = 0; index < definition->text_value_pairs.count; index++)
	{
		s_text_value_pair_reference_new const *current_pair =
			(s_text_value_pair_reference_new const *)definition->text_value_pairs.address + index;

		if (TEST_BIT(current_pair->flags, _default_setting_bit))
		{
			default_pair = current_pair;
			break;
		}
	}

	return default_pair;
}

static void round_setting_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long;
	*offset = (char *)&variant.round_setting - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

static void score_to_win_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long;
	*offset = (char *)&variant.score_to_win_round - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

static void round_time_limit_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long;
	*offset = (char *)&variant.round_time_limit - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

static void rounds_reset_map_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_rounds_reset_map_bit;
}

static void tie_resolution_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_tie_resolution_bit;
}

static void observers_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_observers_bit;
}

static void join_in_progress_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long;
	*offset = (char *)&variant.join_in_progress - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

static void max_players_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long;
	*offset = (char *)&variant.maximum_players - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

static void max_living_players_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long;
	*offset = (char *)&variant.maximum_living_players - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

static void lives_per_round_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long;
	*offset = (char *)&variant.lives_per_round - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

static void respawn_time_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long;
	*offset = (char *)&variant.respawn_time - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

static void suicide_penalty_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long;
	*offset = (char *)&variant.suicide_penalty - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

static void shield_setting_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long;
	*offset = (char *)&variant.shield_setting - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

static void motion_sensor_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_motion_sensor_bit;
}

static void invisibility_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_invisibility_bit;
}

static void team_changing_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_team_changing_bit;
}

static void team_scoring_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long;
	*offset = (char *)&variant.team_score_setting - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

static void respawn_setting_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long;
	*offset = (char *)&variant.team_respawn_setting - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

static void friendly_fire_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_friendly_fire_bit;
}

static void betrayal_penalty_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long;
	*offset = (char *)&variant.betrayal_penalty - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

static void players_extra_damage_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_players_extra_damage_bit;
}

static void players_damage_resistant_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_players_damage_resistant_bit;
}

static void force_even_teams_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_force_even_teams_bit;
}

static void slayer_bonus_points_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.slayer.flags - (char *)&variant;
	conversion_factor->flag_bit = _slayer_variant_bonus_points_bit;
}

static void slayer_suicide_point_loss_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.slayer.flags - (char *)&variant;
	conversion_factor->flag_bit = _slayer_variant_suicide_point_loss_bit;
}

static void slayer_death_point_loss_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.slayer.flags - (char *)&variant;
	conversion_factor->flag_bit = _slayer_variant_death_point_loss_bit;
}

static void ctf_game_type_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long;
	*offset = (char *)&variant.game_engine_variant.ctf.game_type - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

static void ctf_sudden_death_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.ctf.flags - (char *)&variant;
	conversion_factor->flag_bit = _ctf_variant_sudden_death_bit;
}

static void ctf_flag_may_be_returned_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.ctf.flags - (char *)&variant;
	conversion_factor->flag_bit = _ctf_variant_flag_may_be_returned_bit;
}

static void ctf_flag_at_home_to_score_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.ctf.flags - (char *)&variant;
	conversion_factor->flag_bit = _ctf_variant_flag_at_home_to_score_bit;
}

static void ctf_flag_reset_time_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long;
	*offset = (char *)&variant.game_engine_variant.ctf.flag_reset_time - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

static void ctf_speed_with_flag_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long;
	*offset = (char *)&variant.game_engine_variant.ctf.speed_with_flag - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

static void ctf_flag_hit_damage_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long;
	*offset = (char *)&variant.game_engine_variant.ctf.flag_hit_damage - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

static void ctf_driving_gunning_with_flag_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.ctf.flags - (char *)&variant;
	conversion_factor->flag_bit = _ctf_variant_driving_gunning_with_flag_bit;
}

static void ctf_waypoint_to_own_flag_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long;
	*offset = (char *)&variant.game_engine_variant.ctf.waypoint_to_own_flag - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

static void ctf_carrier_damage_resistant_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.ctf.flags - (char *)&variant;
	conversion_factor->flag_bit = _ctf_variant_carrier_damage_resistant_bit;
}

static void ctf_carrier_invisible_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.ctf.flags - (char *)&variant;
	conversion_factor->flag_bit = _ctf_variant_carrier_invisible_bit;
}

static void assault_disarm_time_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_short;
	*offset = (char *)&variant.game_engine_variant.ctf.bomb_arming_time - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

static void assault_fuse_time_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_short;
	*offset = (char *)&variant.game_engine_variant.ctf.bomb_fuse_time - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

static void assault_sticky_fuse_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.ctf.flags - (char *)&variant;
	conversion_factor->flag_bit = _ctf_variant_sticky_arming_bit;
}

static void oddball_ball_spawn_count_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_short;
	*offset = (char *)&variant.game_engine_variant.oddball.ball_count - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

static void oddball_ball_hit_damage_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_short;
	*offset = (char *)&variant.game_engine_variant.oddball.ball_hit_damage - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

static void oddball_speed_with_ball_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_short;
	*offset = (char *)&variant.game_engine_variant.oddball.speed_with_ball - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

static void oddball_driving_gunning_with_ball_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.oddball.flags - (char *)&variant;
	conversion_factor->flag_bit = _oddball_variant_driving_gunning_with_ball_bit;
}

static void oddball_waypoint_to_ball_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_short;
	*offset = (char *)&variant.game_engine_variant.oddball.waypoint_to_ball - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

static void oddball_carrier_invis_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.oddball.flags - (char *)&variant;
	conversion_factor->flag_bit = _oddball_variant_carrier_invisible_bit;
}

static void oddball_carrier_resistant_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.oddball.flags - (char *)&variant;
	conversion_factor->flag_bit = _oddball_variant_carrier_damage_resistant_bit;
}

static void king_uncontested_hill_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.king.flags - (char *)&variant;
	conversion_factor->flag_bit = _king_variant_uncontested_hill_bit;
}

static void king_team_time_multiplier_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.king.flags - (char *)&variant;
	conversion_factor->flag_bit = _king_variant_team_time_multiplier_bit;
}

static void king_moving_hill_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_short;
	*offset = (char *)&variant.game_engine_variant.king.hill_move_time - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

static void king_extra_damage_on_hill_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.king.flags - (char *)&variant;
	conversion_factor->flag_bit = _king_variant_extra_damage_on_hill_bit;
}

static void king_extra_shields_on_hill_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.king.flags - (char *)&variant;
	conversion_factor->flag_bit = _king_variant_damage_resistant_on_hill_bit;
}

static void king_invis_in_hill_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.king.flags - (char *)&variant;
	conversion_factor->flag_bit = _king_variant_invisible_on_hill_bit;
}

static void king_resistant_in_hill_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.king.flags - (char *)&variant;
	conversion_factor->flag_bit = _king_variant_damage_resistant_on_hill_bit;
}

static void juggernaut_betrayal_point_loss_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.juggernaut.flags - (char *)&variant;
	conversion_factor->flag_bit = _juggernaut_variant_betrayal_point_loss_bit;
}

static void juggernaut_juggy_extra_damage_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.juggernaut.flags - (char *)&variant;
	conversion_factor->flag_bit = _juggernaut_variant_extra_damage_bit;
}

static void juggernaut_juggy_infinite_ammo_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.juggernaut.flags - (char *)&variant;
	conversion_factor->flag_bit = _juggernaut_variant_infinite_ammo_bit;
}

static void juggernaut_juggy_overshields_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.juggernaut.flags - (char *)&variant;
	conversion_factor->flag_bit = _juggernaut_variant_overshields_bit;
}

static void juggernaut_juggy_active_camo_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.juggernaut.flags - (char *)&variant;
	conversion_factor->flag_bit = _juggernaut_variant_active_camo_bit;
}

static void juggernaut_juggy_motion_sensory_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.juggernaut.flags - (char *)&variant;
	conversion_factor->flag_bit = _juggernaut_variant_motion_sensor_bit;
}

static void juggernaut_juggy_movement_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_short;
	*offset = (char *)&variant.game_engine_variant.juggernaut.juggernaut_movement_speed - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

static void juggernaut_damage_resistant_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_variant.juggernaut.flags - (char *)&variant;
	conversion_factor->flag_bit = _juggernaut_variant_damage_resistant_bit;
}

static void territories_territory_count_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_short;
	*offset = (char *)&variant.game_engine_variant.territories.territory_count - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

static void territories_contest_time_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_short;
	*offset = (char *)&variant.game_engine_variant.territories.territory_contest_time - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

static void territories_control_time_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_short;
	*offset = (char *)&variant.game_engine_variant.territories.territory_capture_time - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

static void vehicle_respawn_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_byte;
	*offset = (char *)&variant.vehicle_respawn_setting - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

static void vehicle_primary_light_land_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_byte;
	*offset = (char *)&variant.primary_light_land_vehicle - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

static void vehicle_secondary_light_land_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_byte;
	*offset = (char *)&variant.secondary_light_land_vehicle - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

static void vehicle_primary_heavy_land_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_byte;
	*offset = (char *)&variant.primary_heavy_land_vehicle - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

static void vehicle_primary_flying_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_byte;
	*offset = (char *)&variant.primary_flying_vehicle - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

static void vehicle_secondary_heavy_land_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_byte;
	*offset = (char *)&variant.secondary_heavy_land_vehicle - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

static void vehicle_primary_turret_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_byte;
	*offset = (char *)&variant.primary_turret_vehicle - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

static void vehicle_secondary_turret_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_byte;
	*offset = (char *)&variant.secondary_turret_vehicle - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

static void equipment_weapons_on_map_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_byte;
	*offset = (char *)&variant.weapon_set - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

static void equipment_overshields_on_map_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_overshields_on_map_bit;
}

static void equipment_active_camo_on_map_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_active_camo_on_map_bit;
}

static void equipment_grenades_on_map_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_grenades_on_map_bit;
}

static void equipment_weapon_respawn_times_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_byte;
	*offset = (char *)&variant.weapon_respawn_setting - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

static void equipment_starting_grenades_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_starting_grenades_bit;
}

static void equipment_starting_equipment_primary_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_byte;
	*offset = (char *)&variant.starting_equipment_primary - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

static void equipment_starting_equipment_secondary_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_byte;
	*offset = (char *)&variant.starting_equipment_secondary - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

static void teams_enabled_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long_flag;
	*offset = (char *)&variant.game_engine_flags - (char *)&variant;
	conversion_factor->flag_bit = _game_engine_teams_enabled_bit;
}

static void max_teams_type_and_offset_function(
	e_variant_parameter_type *type,
	long *offset,
	u_variant_conversion_factor *conversion_factor)
{
	s_game_variant variant;
	*type = _variant_parameter_type_long;
	*offset = (char *)&variant.maximum_allowable_teams - (char *)&variant;
	conversion_factor->scale = 1.0f;
}

static variant_parameter_type_and_offset_function g_variant_parameter_type_and_offset_functions[k_number_of_game_variant_parameters] =
{
	round_setting_type_and_offset_function,
	score_to_win_type_and_offset_function,
	score_to_win_type_and_offset_function,
	score_to_win_type_and_offset_function,
	score_to_win_type_and_offset_function,
	score_to_win_type_and_offset_function,
	score_to_win_type_and_offset_function,
	score_to_win_type_and_offset_function,
	score_to_win_type_and_offset_function,
	score_to_win_type_and_offset_function,
	round_time_limit_type_and_offset_function,
	rounds_reset_map_type_and_offset_function,
	tie_resolution_type_and_offset_function,
	observers_type_and_offset_function,
	join_in_progress_type_and_offset_function,
	max_players_type_and_offset_function,
	lives_per_round_type_and_offset_function,
	respawn_time_type_and_offset_function,
	suicide_penalty_type_and_offset_function,
	shield_setting_type_and_offset_function,
	motion_sensor_type_and_offset_function,
	invisibility_type_and_offset_function,
	team_changing_type_and_offset_function,
	team_scoring_type_and_offset_function,
	friendly_fire_type_and_offset_function,
	respawn_setting_type_and_offset_function,
	betrayal_penalty_type_and_offset_function,
	NULL,
	slayer_bonus_points_type_and_offset_function,
	slayer_suicide_point_loss_type_and_offset_function,
	slayer_death_point_loss_type_and_offset_function,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	king_uncontested_hill_type_and_offset_function,
	king_team_time_multiplier_type_and_offset_function,
	king_moving_hill_type_and_offset_function,
	king_extra_damage_on_hill_type_and_offset_function,
	king_extra_shields_on_hill_type_and_offset_function,
	oddball_ball_spawn_count_type_and_offset_function,
	oddball_ball_hit_damage_type_and_offset_function,
	oddball_speed_with_ball_type_and_offset_function,
	oddball_driving_gunning_with_ball_type_and_offset_function,
	oddball_waypoint_to_ball_type_and_offset_function,
	NULL,
	NULL,
	ctf_game_type_type_and_offset_function,
	ctf_sudden_death_type_and_offset_function,
	ctf_flag_may_be_returned_type_and_offset_function,
	ctf_flag_at_home_to_score_type_and_offset_function,
	ctf_flag_reset_time_type_and_offset_function,
	ctf_speed_with_flag_type_and_offset_function,
	ctf_flag_hit_damage_type_and_offset_function,
	ctf_driving_gunning_with_flag_type_and_offset_function,
	ctf_waypoint_to_own_flag_type_and_offset_function,
	ctf_game_type_type_and_offset_function,
	ctf_sudden_death_type_and_offset_function,
	ctf_flag_reset_time_type_and_offset_function,
	ctf_flag_at_home_to_score_type_and_offset_function,
	assault_disarm_time_type_and_offset_function,
	ctf_speed_with_flag_type_and_offset_function,
	ctf_flag_hit_damage_type_and_offset_function,
	ctf_driving_gunning_with_flag_type_and_offset_function,
	ctf_waypoint_to_own_flag_type_and_offset_function,
	juggernaut_betrayal_point_loss_type_and_offset_function,
	juggernaut_juggy_extra_damage_type_and_offset_function,
	juggernaut_juggy_infinite_ammo_type_and_offset_function,
	juggernaut_juggy_overshields_type_and_offset_function,
	juggernaut_juggy_active_camo_type_and_offset_function,
	juggernaut_juggy_motion_sensory_type_and_offset_function,
	territories_territory_count_type_and_offset_function,
	vehicle_respawn_type_and_offset_function,
	vehicle_primary_light_land_type_and_offset_function,
	vehicle_secondary_light_land_type_and_offset_function,
	vehicle_primary_heavy_land_type_and_offset_function,
	vehicle_primary_flying_type_and_offset_function,
	vehicle_secondary_heavy_land_type_and_offset_function,
	vehicle_primary_turret_type_and_offset_function,
	vehicle_secondary_turret_type_and_offset_function,
	equipment_weapons_on_map_type_and_offset_function,
	equipment_overshields_on_map_type_and_offset_function,
	equipment_active_camo_on_map_type_and_offset_function,
	equipment_grenades_on_map_type_and_offset_function,
	equipment_weapon_respawn_times_type_and_offset_function,
	equipment_starting_grenades_type_and_offset_function,
	equipment_starting_equipment_primary_type_and_offset_function,
	max_living_players_type_and_offset_function,
	teams_enabled_type_and_offset_function,
	ctf_flag_may_be_returned_type_and_offset_function,
	max_teams_type_and_offset_function,
	equipment_starting_equipment_secondary_type_and_offset_function,
	assault_fuse_time_type_and_offset_function,
	juggernaut_juggy_movement_type_and_offset_function,
	assault_sticky_fuse_type_and_offset_function,
	territories_contest_time_type_and_offset_function,
	territories_control_time_type_and_offset_function,
	oddball_carrier_invis_type_and_offset_function,
	king_invis_in_hill_type_and_offset_function,
	oddball_carrier_resistant_type_and_offset_function,
	king_resistant_in_hill_type_and_offset_function,
	players_extra_damage_type_and_offset_function,
	players_damage_resistant_type_and_offset_function,
	ctf_carrier_damage_resistant_type_and_offset_function,
	ctf_carrier_invisible_type_and_offset_function,
	juggernaut_damage_resistant_type_and_offset_function,
	ctf_carrier_damage_resistant_type_and_offset_function,
	ctf_carrier_invisible_type_and_offset_function,
	force_even_teams_type_and_offset_function,
};

void set_variant_parameter_value_from_text_value_pair_value(
	s_game_variant *variant,
	e_game_variant_parameter parameter,
	long text_value_pair_value)
{
	variant_parameter_type_and_offset_function function =
		(parameter >= 0 && parameter < k_number_of_game_variant_parameters)
			? g_variant_parameter_type_and_offset_functions[parameter]
			: NULL;

	if (variant != NULL && function != NULL)
	{
		e_variant_parameter_type parameter_type;
		long offset;
		u_variant_conversion_factor conversion_factor;

		function(&parameter_type, &offset, &conversion_factor);
		match_vassert(THIS_FILE, 852, offset >= 0 && offset < sizeof(s_game_variant), "bad offset to variant parameter!");

		switch (parameter_type)
		{
		case _variant_parameter_type_word_flag:
			SET_FLAG(*(short *)((byte *)variant + offset), conversion_factor.flag_bit, (bool)(text_value_pair_value != 0));
			break;

		case _variant_parameter_type_long_flag:
			SET_FLAG(*(long *)((byte *)variant + offset), conversion_factor.flag_bit, (bool)(text_value_pair_value != 0));
			break;

		case _variant_parameter_type_bool:
			*(byte *)((byte *)variant + offset) = (text_value_pair_value != 0);
			break;

		case _variant_parameter_type_byte:
			{
				match_vassert(THIS_FILE, 877, conversion_factor.scale != 0.0f, "bad conversion factor for variant parameter");
				long scale = real_to_long_round(1.0f / conversion_factor.scale);
				*((byte *)variant + offset) = (byte)(scale * text_value_pair_value);
			}
			break;

		case _variant_parameter_type_short:
			{
				match_vassert(THIS_FILE, 885, conversion_factor.scale != 0.0f, "bad conversion factor for variant parameter");
				long scale = real_to_long_round(1.0f / conversion_factor.scale);
				*(short *)((byte *)variant + offset) = (short)(scale * text_value_pair_value);
			}
			break;

		case _variant_parameter_type_long:
			{
				match_vassert(THIS_FILE, 893, conversion_factor.scale != 0.0f, "bad conversion factor for variant parameter");
				long scale = real_to_long_round(1.0f / conversion_factor.scale);
				*(long *)((byte *)variant + offset) = scale * text_value_pair_value;
			}
			break;

		case _variant_parameter_type_real:
			{
				match_vassert(THIS_FILE, 901, conversion_factor.scale != 0.0f, "bad conversion factor for variant parameter");
				real scale = 1.0f / conversion_factor.scale;
				*(real *)((byte *)variant + offset) = (real)text_value_pair_value * scale;
			}
			break;
		}
	}
	else
	{
		console_printf("there is no code to set variant parameter #%d!", parameter);
	}
}

long get_text_value_pair_value_from_variant_parameter_value(
	s_game_variant const *variant,
	e_game_variant_parameter parameter)
{
	long value = 0;
	variant_parameter_type_and_offset_function function =
		(parameter >= 0 && parameter < k_number_of_game_variant_parameters)
			? g_variant_parameter_type_and_offset_functions[parameter]
			: NULL;

	if (function != NULL && variant != NULL)
	{
		e_variant_parameter_type parameter_type;
		long offset;
		u_variant_conversion_factor conversion_factor;

		function(&parameter_type, &offset, &conversion_factor);
		match_vassert(THIS_FILE, 936, offset >= 0 && offset < sizeof(s_game_variant), "bad offset to variant parameter!");

		switch (parameter_type)
		{
		case _variant_parameter_type_word_flag:
			value = TEST_FLAG(*(short const *)((byte const *)variant + offset), conversion_factor.flag_bit);
			break;

		case _variant_parameter_type_long_flag:
			value = TEST_FLAG(*(long const *)((byte const *)variant + offset), conversion_factor.flag_bit);
			break;

		case _variant_parameter_type_bool:
			value = (long)(bool)(*(byte const *)((byte const *)variant + offset) != 0);
			break;

		case _variant_parameter_type_byte:
			value = real_to_long_round((real)(*((byte const *)variant + offset)) * conversion_factor.scale);
			break;

		case _variant_parameter_type_short:
			match_vassert(THIS_FILE, 965, conversion_factor.scale != 0.0f, "bad conversion factor for variant parameter");
			value = real_to_long_round((real)(*(short const *)((byte const *)variant + offset)) * conversion_factor.scale);
			break;

		case _variant_parameter_type_long:
			match_vassert(THIS_FILE, 972, conversion_factor.scale != 0.0f, "bad conversion factor for variant parameter");
			value = real_to_long_round((real)(*(long const *)((byte const *)variant + offset)) * conversion_factor.scale);
			break;

		case _variant_parameter_type_real:
			match_vassert(THIS_FILE, 979, conversion_factor.scale != 0.0f, "bad conversion factor for variant parameter");
			value = real_to_long_round((*(real const *)((byte const *)variant + offset)) * conversion_factor.scale);
			break;
		}
	}
#ifdef DEBUG
	else
	{
		static e_game_variant_parameter last_missing_parameter = _game_variant_parameter_none;
		if (parameter != last_missing_parameter)
		{
			console_printf("there is no code to set variant parameter #%d!", parameter);
			last_missing_parameter = parameter;
		}
	}
#endif

	return value;
}
