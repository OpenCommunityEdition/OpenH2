/* ---------- headers */

#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "game/game_globals.h"
#include "main/level_definitions.h"
#include "main/levels.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "text/unicode.h"
#include "tool/import_levels.h"
#include "tool/tool.h"

#include <stdio.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE ".\\import_levels.cpp"

#define GAME_GLOBALS_NAME "globals\\globals"

enum
{
	k_maximum_patch_files = 70,
	k_maximum_campaign_levels = 20,
	k_maximum_multiplayer_levels = 50
};

/* ---------- macros */

#define GLOBALS_GET(index) ((s_game_globals *)tag_get(GAME_GLOBALS_DEFINITION_TAG, index))

/* ---------- prototypes */

void import_campaign_level(s_scenario_patch_file const *patch);
static void import_multiplayer_level(s_scenario_patch_file const *patch);
static void import_patch_file(s_file_reference *file);
static void import_patch_files(void);

/* ---------- globals */

static s_ui_levels_definition *g_ui_levels;
static s_runtime_levels_definition *g_runtime_levels;
static long g_multiplayer_level_count;
static long g_campaign_level_count;

/* ---------- code */

void import_campaign_level(s_scenario_patch_file const *patch)
{
	s_campaign_ui_level_definition *level = TAG_BLOCK_GET_ELEMENT(&g_ui_levels->campaign_levels, g_campaign_level_count, s_campaign_ui_level_definition);
	s_campaign_runtime_level_definition *runtime_level = TAG_BLOCK_GET_ELEMENT(&g_runtime_levels->campaign_levels, g_campaign_level_count, s_campaign_runtime_level_definition);
	long map_id = patch->map_id;
	long campaign_id = patch->campaign_id;
	char const *scenario_name = tag_name_strip_path(patch->scenario_file);
	tag_reference bitmap_reference;
	long bitmap_index;
	long language;

	match_assert(THIS_FILE, 198, patch->scenario_type == _scenario_type_solo);

	// without an id in the scenario it comes from the name: 03a is 301, 03b is 305
	if (map_id == 0 && strlen(scenario_name) >= 3)
	{
		char digit = scenario_name[1];
		char part = scenario_name[2];

		if (scenario_name[0] == '0' && digit >= '0' && digit <= '9' && (part == 'a' || part == 'b'))
		{
			map_id = 100 * (digit - '0') + (part == 'b' ? 5 : 1);
		}
	}

	if (campaign_id == 0)
	{
		campaign_id = 1;
	}

	bitmap_index = tag_load(BITMAP_GROUP_TAG, level->bitmap.name, FLAG(_tag_load_for_editing_bit));

	bitmap_reference = level->bitmap;
	level->campaign_id = patch->campaign_id;
	memcpy(level->description, patch->description, sizeof(level->description));
	memcpy(level->name, patch->name, sizeof(level->name));
	memcpy(level->description, patch->description, sizeof(level->description));
	level->bitmap = bitmap_reference;
	level->map_id = (e_map_id)map_id;
	level->campaign_id = (e_campaign_id)campaign_id;

	strncpy(runtime_level->scenario_file, patch->scenario_file, sizeof(runtime_level->scenario_file));
	runtime_level->campaign_id = (e_campaign_id)campaign_id;
	runtime_level->map_id = (e_map_id)map_id;

	for (language = 0; language < k_language_count; language++)
	{
		if (level->name[language][0] == '\0')
		{
			ascii_string_to_wchar_string(scenario_name, level->name[language], k_level_name_length);
		}
	}

	if (bitmap_index != NONE)
	{
		bitmap_group *bitmap_group = (struct bitmap_group *)tag_get(BITMAP_GROUP_TAG, bitmap_index);
		bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, 0, bitmap_data);
		long pixel_index = 0;

		if (bitmap->width == k_level_bitmap_width && bitmap->height == k_level_bitmap_height)
		{
			long x;
			long y;

			for (y = 0; y < k_level_bitmap_height; y++)
			{
				for (x = 0; x < k_level_bitmap_width; x++)
				{
					if (pixel_index < k_level_bitmap_width * k_level_bitmap_height)
					{
						*(unsigned long *)bitmap_2d_address(bitmap, (short)x, (short)y, 0) = patch->bitmap_pixels[0][pixel_index++];
					}
					else
					{
						error(_error_silent, "tried to write bitmap patch out of valid range");
					}
				}
			}
		}
		else
		{
			error(_error_silent, "scenario bitmap was not %d by %d", k_level_bitmap_width, k_level_bitmap_height);
		}

		tag_save(bitmap_index);
	}

	g_campaign_level_count++;
}

static void import_multiplayer_level(s_scenario_patch_file const *patch)
{
	s_multiplayer_ui_level_definition *level = TAG_BLOCK_GET_ELEMENT(&g_ui_levels->multiplayer_levels, g_multiplayer_level_count, s_multiplayer_ui_level_definition);
	tag_reference bitmap_reference;
	long bitmap_index;
	long language;

	match_assert(THIS_FILE, 294, patch->scenario_type == _scenario_type_multiplayer);

	bitmap_index = tag_load(BITMAP_GROUP_TAG, level->bitmap.name, FLAG(_tag_load_for_editing_bit));

	bitmap_reference = level->bitmap;
	memcpy(level->name, patch->name, sizeof(level->name));
	memcpy(level->description, patch->description, sizeof(level->description));
	level->bitmap = bitmap_reference;
	level->map_id = patch->map_id;
	level->sort_order = patch->sort_order;
	level->flags.set_unsafe(patch->flags.get_unsafe());
	memcpy(level->maximum_teams, patch->maximum_teams, sizeof(level->maximum_teams));
	level->bitmap = bitmap_reference;
	strncpy(level->scenario_file, patch->scenario_file, sizeof(level->scenario_file));

	for (language = 0; language < k_language_count; language++)
	{
		if (level->name[language][0] == '\0')
		{
			ascii_string_to_wchar_string(patch->scenario_file, level->name[language], k_level_name_length);
		}
	}

	if (bitmap_index != NONE)
	{
		bitmap_group *bitmap_group = (struct bitmap_group *)tag_get(BITMAP_GROUP_TAG, bitmap_index);
		bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, 0, bitmap_data);
		long pixel_index = 0;

		if (bitmap->width == k_level_bitmap_width && bitmap->height == k_level_bitmap_height)
		{
			long x;
			long y;

			for (y = 0; y < k_level_bitmap_height; y++)
			{
				for (x = 0; x < k_level_bitmap_width; x++)
				{
					if (pixel_index < k_level_bitmap_width * k_level_bitmap_height)
					{
						*(unsigned long *)bitmap_2d_address(bitmap, (short)x, (short)y, 0) = patch->bitmap_pixels[0][pixel_index++];
					}
					else
					{
						error(_error_silent, "tried to write bitmap patch out of valid range");
					}
				}
			}
		}
		else
		{
			// the original forgets the name of the scenario
			error(_error_silent, "scenario bitmap %s was not %d by %d", k_level_bitmap_width, k_level_bitmap_height);
		}

		tag_save(bitmap_index);
	}

	g_multiplayer_level_count++;
}

static void import_patch_file(s_file_reference *file)
{
	unsigned long error_code;

	if (file_open(file, FLAG(_permission_read_bit), &error_code))
	{
		s_scenario_patch_file patch;

		if (file_read(file, sizeof(patch), false, &patch))
		{
			if (!verify_patch_file(&patch))
			{
				char name[k_maximum_filename_length];

				error(_error_silent, "invalid patch file: %s", file_reference_get_name(file, FLAG(_name_directory_bit) | FLAG(_name_filename_bit) | FLAG(_name_extension_bit), name));
			}
			else if (patch.scenario_type == _scenario_type_solo)
			{
				import_campaign_level(&patch);
			}
			else if (patch.scenario_type == _scenario_type_multiplayer)
			{
				import_multiplayer_level(&patch);
			}
		}

		file_close(file);
	}
}

static void import_patch_files(void)
{
	s_file_reference directory;
	s_file_reference files[k_maximum_patch_files];
	long file_count;
	long file_index;

	file_reference_create_from_path(&directory, k_scenario_built_in_patch_file_path, true);
	file_count = find_files(0, &directory, k_maximum_patch_files, files);

	for (file_index = 0; file_index < file_count; file_index++)
	{
		import_patch_file(&files[file_index]);
	}
}

void import_levels(char **arguments)
{
	long globals_index = tag_load(GAME_GLOBALS_DEFINITION_TAG, GAME_GLOBALS_NAME, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_without_children_bit));

	if (globals_index != NONE && tool_can_save_tag(globals_index, true))
	{
		s_ui_levels_definition *ui_levels;
		s_runtime_levels_definition *runtime_levels;
		bool success = tag_block_resize(&GLOBALS_GET(globals_index)->runtime_levels, 0) &&
			tag_block_resize(&GLOBALS_GET(globals_index)->runtime_levels, 1);

		if (GLOBALS_GET(globals_index)->ui_levels.count == 0)
		{
			success = success && tag_block_resize(&GLOBALS_GET(globals_index)->ui_levels, 1);
		}

		if (success)
		{
			long level_index;

			ui_levels = GLOBALS_GET(globals_index)->ui_levels.count ? TAG_BLOCK_GET_ELEMENT(&GLOBALS_GET(globals_index)->ui_levels, 0, s_ui_levels_definition) : NULL;
			runtime_levels = GLOBALS_GET(globals_index)->runtime_levels.count ? TAG_BLOCK_GET_ELEMENT(&GLOBALS_GET(globals_index)->runtime_levels, 0, s_runtime_levels_definition) : NULL;

			if (tag_block_resize(&ui_levels->campaign_levels, 0) &&
				tag_block_resize(&ui_levels->multiplayer_levels, 0) &&
				tag_block_resize(&runtime_levels->campaign_levels, 0) &&
				tag_block_resize(&ui_levels->campaign_levels, k_maximum_campaign_levels) &&
				tag_block_resize(&ui_levels->multiplayer_levels, k_maximum_multiplayer_levels))
			{
				tag_block_resize(&runtime_levels->campaign_levels, k_maximum_campaign_levels);
			}

			for (level_index = 0; level_index < ui_levels->campaign_levels.count; level_index++)
			{
				s_campaign_ui_level_definition *level = TAG_BLOCK_GET_ELEMENT(&ui_levels->campaign_levels, level_index, s_campaign_ui_level_definition);

				level->map_id = (e_map_id)NONE;
				level->campaign_id = (e_campaign_id)NONE;

				{
					c_static_string<256> bitmap_name;

					bitmap_name.print("ui\\code_global_bitmaps\\campaign%d", level_index);
					tag_reference_set(&level->bitmap, BITMAP_GROUP_TAG, bitmap_name.get_string());
				}
			}

			for (level_index = 0; level_index < runtime_levels->campaign_levels.count; level_index++)
			{
				s_campaign_runtime_level_definition *level = TAG_BLOCK_GET_ELEMENT(&runtime_levels->campaign_levels, level_index, s_campaign_runtime_level_definition);

				level->map_id = (e_map_id)NONE;
				level->campaign_id = (e_campaign_id)NONE;
			}

			for (level_index = 0; level_index < ui_levels->multiplayer_levels.count; level_index++)
			{
				s_multiplayer_ui_level_definition *level = TAG_BLOCK_GET_ELEMENT(&ui_levels->multiplayer_levels, level_index, s_multiplayer_ui_level_definition);

				level->map_id = (e_map_id)NONE;

				{
					c_static_string<256> bitmap_name;

					bitmap_name.print("ui\\code_global_bitmaps\\multiplayer%d", level_index);
					tag_reference_set(&level->bitmap, BITMAP_GROUP_TAG, bitmap_name.get_string());
				}
			}

			g_runtime_levels = runtime_levels;
			g_ui_levels = ui_levels;
			import_patch_files();

			tag_save(globals_index);
			printf("success! game globals saved!\n");
		}
		else
		{
			error(_error_silent, "couldn't allocate level data");
		}
	}
	else
	{
		error(_error_silent, "unable to save game globals '%s'", GAME_GLOBALS_NAME);
	}
}
