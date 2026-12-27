/* ---------- headers */

#include "cseries/cseries.h"
#ifdef TAG_BUILD
#include "bitmaps/bitmap_group.h"
#endif
#include "main/level_definitions.h"

/* ---------- constants */

#define THIS_FILE "..\\main\\level_definitions.cpp"

#ifdef TAG_BUILD

enum
{
	k_maximum_number_of_campaigns = 4,
	k_maximum_number_of_campaign_maps = 20,
	k_maximum_number_of_multiplayer_maps = 50
};

#endif // TAG_BUILD

/* ---------- globals */

char const *k_scenario_built_in_patch_file_path = "data\\scenarios\\patch_files\\";

#ifdef TAG_BUILD

TAG_BLOCK(ui_campaign_block, k_maximum_number_of_campaigns, sizeof(s_campaign_definition), NULL, NULL, NULL)
{
	{ _field_long_integer, "campaign id" },
	FIELD_SKIP(sizeof(wchar_t) * k_language_count * k_level_name_length),
	FIELD_SKIP(sizeof(wchar_t) * k_language_count * k_level_description_length),
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(global_ui_campaign_level_block, k_maximum_number_of_campaign_maps, sizeof(s_campaign_ui_level_definition), NULL, NULL, NULL)
{
	{ _field_long_integer, "campaign id" },
	{ _field_long_integer, "map id" },
	{ _field_tag_reference, "bitmap", &global_bitmap_reference },
	FIELD_SKIP(sizeof(wchar_t) * k_language_count * k_level_name_length),
	FIELD_SKIP(sizeof(wchar_t) * k_language_count * k_level_description_length),
	FIELD_TERMINATOR
};

/* no field uses it */
TAG_ENUM(level_game_engine_enum, k_level_game_engine_count)
{
	"none",
	"ctf",
	"slayer",
	"oddball",
	"king",
	"race",
	"headhunter",
	"juggernaut",
	"territories",
	"assault",
	"stub 10",
	"stub 11",
	"stub 12",
	"stub 13",
	"stub 14",
	"stub 15"
};

TAG_FLAGS(multiplayer_ui_level_flags, k_multiplayer_ui_level_bit_count)
{
	"unlockable"
};

GLOBAL_TAG_BLOCK(global_ui_multiplayer_level_block, k_maximum_number_of_multiplayer_maps, sizeof(s_multiplayer_ui_level_definition), NULL, NULL, NULL)
{
	{ _field_long_integer, "map id" },
	{ _field_tag_reference, "bitmap", &global_bitmap_reference },
	FIELD_SKIP(sizeof(wchar_t) * k_language_count * k_level_name_length),
	FIELD_SKIP(sizeof(wchar_t) * k_language_count * k_level_description_length),
	{ _field_long_string, "path" },
	{ _field_long_integer, "sort order" },
	{ _field_byte_flags, "flags", &multiplayer_ui_level_flags },
	FIELD_PAD(3),
	{ _field_char_integer, "max teams none" },
	{ _field_char_integer, "max teams ctf" },
	{ _field_char_integer, "max teams slayer" },
	{ _field_char_integer, "max teams oddball" },
	{ _field_char_integer, "max teams king" },
	{ _field_char_integer, "max teams race" },
	{ _field_char_integer, "max teams head hunter" },
	{ _field_char_integer, "max teams juggernaut" },
	{ _field_char_integer, "max teams territories" },
	{ _field_char_integer, "max teams assault" },
	{ _field_char_integer, "max teams 10 stub" },
	{ _field_char_integer, "max teams 11 stub" },
	{ _field_char_integer, "max teams 12 stub" },
	{ _field_char_integer, "max teams 13 stub" },
	{ _field_char_integer, "max teams 14 stub" },
	{ _field_char_integer, "max teams 15 stub" },
	FIELD_TERMINATOR
};

TAG_BLOCK(runtime_campaign_level_block, k_maximum_number_of_campaign_maps, sizeof(s_campaign_runtime_level_definition), NULL, NULL, NULL)
{
	{ _field_long_integer, "campaign id" },
	{ _field_long_integer, "map id" },
	{ _field_long_string, "path" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(ui_levels_definition_block, 1, sizeof(struct s_ui_levels_definition), NULL, NULL, NULL)
{
	{ _field_block, "campaigns", &ui_campaign_block },
	{ _field_block, "campaign levels", &global_ui_campaign_level_block },
	{ _field_block, "multiplayer levels", &global_ui_multiplayer_level_block },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(runtime_levels_definition_block, 1, sizeof(struct s_runtime_levels_definition), NULL, NULL, NULL)
{
	{ _field_block, "campaign levels", &runtime_campaign_level_block },
	FIELD_TERMINATOR
};

#endif // TAG_BUILD

/* ---------- public code */

wchar_t const *campaign_ui_level_definition_get_name(s_campaign_ui_level_definition const *level_definition)
{
	match_assert(THIS_FILE, 258, level_definition);

	return level_definition->name[get_current_language()];
}

wchar_t const *campaign_ui_level_definition_get_description(s_campaign_ui_level_definition const *level_definition)
{
	match_assert(THIS_FILE, 265, level_definition);

	return level_definition->description[get_current_language()];
}

wchar_t const *multiplayer_ui_level_definition_get_name(s_multiplayer_ui_level_definition const *level_definition)
{
	match_assert(THIS_FILE, 272, level_definition);

	return level_definition->name[get_current_language()];
}

wchar_t const *multiplayer_ui_level_definition_get_description(s_multiplayer_ui_level_definition const *level_definition)
{
	match_assert(THIS_FILE, 279, level_definition);

	return level_definition->description[get_current_language()];
}

wchar_t const *multiplayer_map_level_definition_get_name(s_multiplayer_map_level_definition const *level_definition)
{
	match_assert(THIS_FILE, 286, level_definition);

	return level_definition->name[get_current_language()];
}

wchar_t const *multiplayer_map_level_definition_get_description(s_multiplayer_map_level_definition const *level_definition)
{
	match_assert(THIS_FILE, 293, level_definition);

	return level_definition->description[get_current_language()];
}
