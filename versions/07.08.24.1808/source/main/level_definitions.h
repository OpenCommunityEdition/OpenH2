#ifndef __LEVEL_DEFINITIONS_H__
#define __LEVEL_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "main/levels.h"
#include "memory/static_arrays.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	k_level_path_length = 256,
	k_level_name_length = 32,
	k_level_description_length = 128,
	k_level_game_engine_count = 16,

	k_level_bitmap_width = 220,
	k_level_bitmap_height = 207,

	k_scenario_patch_file_version = 3
};

enum e_multiplayer_ui_level_bit
{
	_multiplayer_ui_level_requires_unlock_bit = 0,
	k_multiplayer_ui_level_bit_count
};

/* ---------- forward declarations */

struct bitmap_data;

/* ---------- types */

typedef c_flags<e_multiplayer_ui_level_bit, byte, k_multiplayer_ui_level_bit_count> c_multiplayer_ui_level_flags;

struct s_campaign_definition
{
	e_campaign_id campaign_id;
	wchar_t name[k_language_count][k_level_name_length];
	wchar_t description[k_language_count][k_level_description_length];
};

struct s_campaign_ui_level_definition
{
	e_campaign_id campaign_id;
	e_map_id map_id;
	tag_reference bitmap;
	wchar_t name[k_language_count][k_level_name_length];
	wchar_t description[k_language_count][k_level_description_length];
};

struct s_campaign_runtime_level_definition
{
	e_campaign_id campaign_id;
	e_map_id map_id;
	char scenario_file[k_level_path_length];
};

struct s_multiplayer_ui_level_definition
{
	e_map_id map_id;
	tag_reference bitmap;
	wchar_t name[k_language_count][k_level_name_length];
	wchar_t description[k_language_count][k_level_description_length];
	char scenario_file[k_level_path_length];
	long sort_order;
	c_multiplayer_ui_level_flags flags;
	byte padC51[3];
	byte maximum_teams[k_level_game_engine_count];
};

/* what levels_get_multiplayer_level_from_map_id copies from the descriptor of a map in the user's folder; the name is ours */
struct s_multiplayer_map_level_definition
{
	bitmap_data *bitmap; /* the screens show it, but levels_get_multiplayer_level_from_map_id leaves it NULL */
	wchar_t name[k_language_count][k_level_name_length];
	wchar_t description[k_language_count][k_level_description_length];
	char scenario_file[k_level_path_length]; /* gets the first half of a wide path */
	long sort_order;
	byte maximum_teams[k_level_game_engine_count];
};

struct s_ui_levels_definition
{
	/* s_campaign_definition */
	tag_block campaigns;

	/* s_campaign_ui_level_definition */
	tag_block campaign_levels;

	/* s_multiplayer_ui_level_definition */
	tag_block multiplayer_levels;
};

struct s_runtime_levels_definition
{
	/* s_campaign_runtime_level_definition */
	tag_block campaign_levels;
};

/* A file of patches begins with this in version 3. */
struct s_scenario_patch_file_header
{
	long version;
	long patch_count;
};

/* What a downloaded map adds to the level definitions, with the pixels of its bitmap. */
struct s_scenario_patch_file
{
	long version;
	unsigned long checksum;
	e_scenario_type scenario_type;
	char scenario_file[k_level_path_length];
	long unknown10C; /* new in 2007 */
	e_map_id map_id;
	e_campaign_id campaign_id;
	wchar_t name[k_language_count][k_level_name_length];
	wchar_t description[k_language_count][k_level_description_length];
	long sort_order;
	c_multiplayer_ui_level_flags flags;
	byte padC59[3];
	byte maximum_teams[k_level_game_engine_count];
	unsigned long bitmap_pixels[k_level_bitmap_height][k_level_bitmap_width];
};

/* ---------- prototypes */

wchar_t const *campaign_ui_level_definition_get_name(s_campaign_ui_level_definition const *definition);
wchar_t const *campaign_ui_level_definition_get_description(s_campaign_ui_level_definition const *definition);
wchar_t const *multiplayer_ui_level_definition_get_name(s_multiplayer_ui_level_definition const *definition);
wchar_t const *multiplayer_ui_level_definition_get_description(s_multiplayer_ui_level_definition const *definition);
wchar_t const *multiplayer_map_level_definition_get_name(s_multiplayer_map_level_definition const *definition);
wchar_t const *multiplayer_map_level_definition_get_description(s_multiplayer_map_level_definition const *definition);

/* ---------- globals */

extern char const *k_scenario_built_in_patch_file_path;

#endif // __LEVEL_DEFINITIONS_H__
