/* ---------- headers */

#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "game/game_globals.h"
#include "main/level_definitions.h"
#include "main/levels.h"
#include "main/console.h"
#include "memory/static_arrays.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "text/unicode.h"
#include "tool/import_levels.h"
#include "tool/tool.h"
#include "architect/h2alang/h2alang.h"

#include <stdio.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE ".\\import_levels.cpp"

#define GAME_GLOBALS_NAME "globals\\globals"
#define COMBINED_PATCH_FILE_NAME "patch_v3.lvl"

enum
{
	k_maximum_patch_files = 70,
	k_maximum_campaign_levels = 20,
	k_maximum_multiplayer_levels = 50
};

/* ---------- macros */

#define GLOBALS_GET(index) ((s_game_globals *)tag_get(GAME_GLOBALS_DEFINITION_TAG, index))

/* ---------- inlines */

inline ENUM_POSTFIX_INCREMENT(e_language)

/* ---------- prototypes */

static void campaign_level_get_bitmap_path(c_static_string<256> *path, long level_index);
static void multiplayer_level_get_bitmap_path(c_static_string<256> *path, long level_index);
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

void import_levels(char **arguments)
{
	bool success = false;
	long globals_index = tag_load(GAME_GLOBALS_DEFINITION_TAG, GAME_GLOBALS_NAME, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_without_children_bit));

	if (globals_index != NONE && tool_can_save_tag(globals_index, true))
	{
		success = true;
		success = success && tag_block_resize(&GLOBALS_GET(globals_index)->runtime_levels, 0);
		success = success && tag_block_resize(&GLOBALS_GET(globals_index)->runtime_levels, 1);

		if (GLOBALS_GET(globals_index)->ui_levels.count == 0)
		{
			success = success && tag_block_resize(&GLOBALS_GET(globals_index)->ui_levels, 1);
		}

		if (success)
		{
			s_ui_levels_definition *ui_levels = GAME_GLOBALS_GET_BLOCK_ELEMENT(GLOBALS_GET(globals_index), ui_levels, 0, s_ui_levels_definition);
			s_runtime_levels_definition *runtime_levels = GAME_GLOBALS_GET_BLOCK_ELEMENT(GLOBALS_GET(globals_index), runtime_levels, 0, s_runtime_levels_definition);

			success = success && tag_block_resize(&ui_levels->campaign_levels, 0);
			success = success && tag_block_resize(&ui_levels->multiplayer_levels, 0);
			success = success && tag_block_resize(&runtime_levels->campaign_levels, 0);
			success = success && tag_block_resize(&ui_levels->campaign_levels, k_maximum_campaign_levels);
			success = success && tag_block_resize(&ui_levels->multiplayer_levels, k_maximum_multiplayer_levels);
			success = success && tag_block_resize(&runtime_levels->campaign_levels, k_maximum_campaign_levels);

			for (long level_index = 0; level_index < ui_levels->campaign_levels.count; level_index++)
			{
				s_campaign_ui_level_definition *level = TAG_BLOCK_GET_ELEMENT(&ui_levels->campaign_levels, level_index, s_campaign_ui_level_definition);

				level->map_id = (e_map_id)NONE;
				level->campaign_id = (e_campaign_id)NONE;

				c_static_string<256> bitmap_path;

				campaign_level_get_bitmap_path(&bitmap_path, level_index);
				tag_reference_set(&level->bitmap, BITMAP_GROUP_TAG, bitmap_path.get_string());
			}

			for (long level_index = 0; level_index < runtime_levels->campaign_levels.count; level_index++)
			{
				s_campaign_runtime_level_definition *level = TAG_BLOCK_GET_ELEMENT(&runtime_levels->campaign_levels, level_index, s_campaign_runtime_level_definition);

				level->map_id = (e_map_id)NONE;
				level->campaign_id = (e_campaign_id)NONE;
			}

			for (long level_index = 0; level_index < ui_levels->multiplayer_levels.count; level_index++)
			{
				s_multiplayer_ui_level_definition *level = TAG_BLOCK_GET_ELEMENT(&ui_levels->multiplayer_levels, level_index, s_multiplayer_ui_level_definition);

				level->map_id = (e_map_id)NONE;

				c_static_string<256> bitmap_path;

				multiplayer_level_get_bitmap_path(&bitmap_path, level_index);
				tag_reference_set(&level->bitmap, BITMAP_GROUP_TAG, bitmap_path.get_string());
			}

			g_runtime_levels = runtime_levels;
			g_ui_levels = ui_levels;
			import_patch_files();

			tag_save(globals_index);
			wprintf(c_string_resource(3056).c_str());
		}
		else
		{
			error(_error_silent, c_string_resource(3057).c_str());
		}
	}
	else
	{
		error(_error_silent, c_string_resource(3058).c_str(), c_string_converter(GAME_GLOBALS_NAME).get_wide());
	}
}

/* Puts the patches of all files of a directory into one file. Nothing calls it; the name is ours. */
void combine_patch_files(char **arguments)
{
	s_file_reference directory_reference;
	char patch_file_path[k_maximum_filename_length];
	s_file_reference patch_file_reference;
	unsigned long error_code;

	file_reference_create_from_path(&directory_reference, arguments[0], true);
	csnzprintf(patch_file_path, sizeof(patch_file_path), "%s\\" COMBINED_PATCH_FILE_NAME, arguments[0]);
	file_reference_create_from_path(&patch_file_reference, patch_file_path, false);

	if (file_create(&patch_file_reference) && file_open(&patch_file_reference, FLAG(_permission_write_bit), &error_code))
	{
		s_scenario_patch_file_header patch_header;

		patch_header.version = k_scenario_patch_file_version;
		patch_header.patch_count = 0;

		if (file_write(&patch_file_reference, sizeof(patch_header), &patch_header))
		{
			s_find_file_data file_data;
			s_file_reference found_file_reference;
			s_file_last_modification_date modification_date;

			find_files_start(&file_data, 0, &directory_reference);
			while (find_files_next(&file_data, &found_file_reference, &modification_date))
			{
				char name[k_maximum_filename_length + 1];

				file_reference_get_name(&found_file_reference, FLAG(_name_filename_bit) | FLAG(_name_extension_bit), name);
				if (strstr(name, ".lvl"))
				{
					if (strcmp(name, COMBINED_PATCH_FILE_NAME) == 0 || strcmp(name, "patch.lvl") == 0)
					{
						// not our own output
					}
					else
					{
						bool success = false; // never read
						s_scenario_patch_file_header instance_header;

						if (file_open(&found_file_reference, FLAG(_permission_read_bit), &error_code))
						{
							if (file_read(&found_file_reference, sizeof(instance_header), false, &instance_header))
							{
								if (verify_patch_file_header(&instance_header))
								{
									for (long instance_index = 0; instance_index < instance_header.patch_count; instance_index++)
									{
										s_scenario_patch_file *patch = new s_scenario_patch_file;

										// an original bug: it reads and writes the pointer, not the patch
										if (file_read(&found_file_reference, sizeof(patch), false, &patch))
										{
											if (verify_patch_file(patch))
											{
												if (patch->scenario_type == _scenario_type_solo || patch->scenario_type == _scenario_type_multiplayer)
												{
													if (file_write(&patch_file_reference, sizeof(patch), &patch))
													{
														console_printf("added patch file instance #%d from '%s'", instance_index, name);
														patch_header.patch_count++;
													}
													else
													{
														error(_error_silent, c_string_resource(3059).c_str(), instance_index, c_string_converter(name).get_wide());
													}
												}
												else
												{
													console_printf("skipping patch file instance #%d from '%s' because it is not a game level", instance_index, name);
												}
											}
											else
											{
												error(_error_silent, c_string_resource(3060).c_str(), instance_index, c_string_converter(name).get_wide());
											}
										}
										else
										{
											error(_error_silent, c_string_resource(3061).c_str(), instance_index, c_string_converter(name).get_wide());
										}

										delete patch;
									}
								}
								else
								{
									error(_error_silent, c_string_resource(3062).c_str(), c_string_converter(name).get_wide());
								}
							}
							else
							{
								error(_error_silent, c_string_resource(3063).c_str(), c_string_converter(name).get_wide());
							}

							file_close(&found_file_reference);
						}
						else
						{
							error(_error_silent, c_string_resource(3064).c_str(), c_string_converter(name).get_wide());
						}
					}
				}
			}

			if (patch_header.patch_count > 0)
			{
				if (file_set_position(&patch_file_reference, 0, false))
				{
					if (file_write(&patch_file_reference, sizeof(patch_header), &patch_header))
					{
						// done
					}
					else
					{
						error(_error_silent, c_string_resource(3065).c_str());
					}
				}
				else
				{
					error(_error_silent, c_string_resource(3066).c_str());
				}
			}
		}
		else
		{
			error(_error_silent, c_string_resource(3067).c_str());
		}

		file_close(&patch_file_reference);
	}
	else
	{
		error(_error_silent, c_string_resource(3068).c_str());
	}
}

static void campaign_level_get_bitmap_path(c_static_string<256> *path, long level_index)
{
	path->print("ui\\code_global_bitmaps\\campaign%d", level_index);
}

static void multiplayer_level_get_bitmap_path(c_static_string<256> *path, long level_index)
{
	path->print("ui\\code_global_bitmaps\\multiplayer%d", level_index);
}

static void import_patch_files(void)
{
	long maximum_file_count = k_maximum_patch_files;
	s_file_reference *files = new s_file_reference[k_maximum_patch_files];
	s_file_reference patch_directory;
	long file_count;
	bool success = true; // never read

	file_reference_create_from_path(&patch_directory, k_scenario_built_in_patch_file_path, true);
	file_count = find_files(0, &patch_directory, k_maximum_patch_files, files);

	for (long file_index = 0; file_index < file_count; file_index++)
	{
		import_patch_file(&files[file_index]);
	}

	delete[] files;
}

static void import_patch_file(s_file_reference *file)
{
	unsigned long error_code;

	if (file_open(file, FLAG(_permission_read_bit), &error_code))
	{
		s_scenario_patch_file_header patch_header;

		if (file_read(file, sizeof(patch_header), false, &patch_header))
		{
			char buffer[k_maximum_filename_length];
			bool valid = verify_patch_file_header(&patch_header);

			if (!valid)
			{
				error(_error_silent, c_string_resource(3072).c_str(), c_string_converter(file_reference_get_path(file, buffer)).get_wide());
			}
			else
			{
				// the original has the same loop twice
				for (long pass_index = 0; pass_index < patch_header.patch_count; pass_index++)
				{
					for (long instance_index = 0; instance_index < patch_header.patch_count; instance_index++)
					{
						s_scenario_patch_file *patch = new s_scenario_patch_file;

						// an original bug: it reads the pointer, not the patch
						if (file_read(file, sizeof(patch), false, &patch))
						{
							if (verify_patch_file(patch))
							{
								if (patch->scenario_type == _scenario_type_solo)
								{
									import_campaign_level(patch);
								}
								else if (patch->scenario_type == _scenario_type_multiplayer)
								{
									import_multiplayer_level(patch);
								}
							}
							else
							{
								error(_error_silent, c_string_resource(3073).c_str(), c_string_converter(file_reference_get_path(file, buffer)).get_wide(), instance_index);
								break;
							}
						}
						else
						{
							error(_error_silent, c_string_resource(3074).c_str(), c_string_converter(file_reference_get_path(file, buffer)).get_wide(), instance_index);
							break;
						}

						delete patch;
					}
				}
			}
		}

		file_close(file);
	}
}

void import_campaign_level(s_scenario_patch_file const *patch)
{
	s_campaign_ui_level_definition *level = TAG_BLOCK_GET_ELEMENT(&g_ui_levels->campaign_levels, g_campaign_level_count, s_campaign_ui_level_definition);
	s_campaign_runtime_level_definition *runtime_level = TAG_BLOCK_GET_ELEMENT(&g_runtime_levels->campaign_levels, g_campaign_level_count, s_campaign_runtime_level_definition);
	long campaign_id = patch->campaign_id;
	long map_id = patch->map_id;
	char const *scenario_name = tag_name_strip_path(patch->scenario_file);

	match_assert(THIS_FILE, 348, patch->scenario_type == _scenario_type_solo);

	// without an id in the scenario it comes from the name: 03a is 301, 03b is 305
	if (map_id == 0 && strlen(scenario_name) >= 3)
	{
		char first = scenario_name[0];
		char digit = scenario_name[1];
		char part = scenario_name[2];

		if (first == '0' && digit >= '0' && digit <= '9' && (part == 'a' || part == 'b'))
		{
			long level_id = 0;

			level_id = (digit - '0') * 100;
			level_id += part == 'b' ? 5 : 1;
			map_id = level_id;
		}
	}

	if (campaign_id == 0)
	{
		campaign_id = 1;
	}

	long bitmap_index = tag_load(BITMAP_GROUP_TAG, level->bitmap.name, FLAG(_tag_load_for_editing_bit));
	tag_reference bitmap_reference = level->bitmap;

	level->campaign_id = patch->campaign_id;
	csmemcpy(level->description, patch->description, sizeof(level->description));
	csmemcpy(level->name, patch->name, sizeof(level->name));
	csmemcpy(level->description, patch->description, sizeof(level->description));
	level->bitmap = bitmap_reference;
	level->map_id = (e_map_id)map_id;
	level->campaign_id = (e_campaign_id)campaign_id;

	strncpy_s(runtime_level->scenario_file, sizeof(runtime_level->scenario_file), patch->scenario_file, sizeof(runtime_level->scenario_file));
	runtime_level->map_id = (e_map_id)map_id;
	runtime_level->campaign_id = (e_campaign_id)campaign_id;

	for (e_language language = (e_language)0; language < k_language_count; language++)
	{
		if (level->name[language][0] == '\0')
		{
			ascii_string_to_wchar_string(scenario_name, level->name[language], k_level_name_length);
		}
	}

	if (bitmap_index != NONE)
	{
		bitmap_group *bitmap_group = (struct bitmap_group *)tag_get(BITMAP_GROUP_TAG, bitmap_index);
		bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 405, bitmap_group)->bitmaps, 0, bitmap_data);
		long pixel_index = 0;

		if (bitmap->width == k_level_bitmap_width && bitmap->height == k_level_bitmap_height)
		{
			for (long y = 0; y < k_level_bitmap_height; y++)
			{
				for (long x = 0; x < k_level_bitmap_width; x++)
				{
					if (pixel_index < k_level_bitmap_width * k_level_bitmap_height)
					{
						unsigned long *pixel = (unsigned long *)bitmap_2d_address(bitmap, (short)x, (short)y, 0);

						*pixel = patch->bitmap_pixels[0][pixel_index];
						pixel_index++;
					}
					else
					{
						error(_error_silent, c_string_resource(3069).c_str());
					}
				}
			}
		}
		else
		{
			error(_error_silent, c_string_resource(3070).c_str(), k_level_bitmap_width, k_level_bitmap_height);
		}

		tag_save(bitmap_index);
	}

	g_campaign_level_count++;
}

static void import_multiplayer_level(s_scenario_patch_file const *patch)
{
	s_multiplayer_ui_level_definition *level = TAG_BLOCK_GET_ELEMENT(&g_ui_levels->multiplayer_levels, g_multiplayer_level_count, s_multiplayer_ui_level_definition);

	match_assert(THIS_FILE, 445, patch->scenario_type == _scenario_type_multiplayer);

	long bitmap_index = tag_load(BITMAP_GROUP_TAG, level->bitmap.name, FLAG(_tag_load_for_editing_bit));
	tag_reference bitmap_reference = level->bitmap;

	csmemcpy(level->name, patch->name, sizeof(level->name));
	csmemcpy(level->description, patch->description, sizeof(level->description));
	level->bitmap = bitmap_reference;
	level->map_id = patch->map_id;
	level->sort_order = patch->sort_order;
	level->flags.set_unsafe(patch->flags.get_unsafe());
	csmemcpy(level->maximum_teams, patch->maximum_teams, sizeof(level->maximum_teams));
	level->bitmap = bitmap_reference;
	strncpy_s(level->scenario_file, sizeof(level->scenario_file), patch->scenario_file, sizeof(level->scenario_file));

	for (e_language language = (e_language)0; language < k_language_count; language++)
	{
		if (level->name[language][0] == '\0')
		{
			ascii_string_to_wchar_string(patch->scenario_file, level->name[language], k_level_name_length);
		}
	}

	if (bitmap_index != NONE)
	{
		bitmap_group *bitmap_group = (struct bitmap_group *)tag_get(BITMAP_GROUP_TAG, bitmap_index);
		bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 474, bitmap_group)->bitmaps, 0, bitmap_data);
		long pixel_index = 0;

		if (bitmap->width == k_level_bitmap_width && bitmap->height == k_level_bitmap_height)
		{
			for (long y = 0; y < k_level_bitmap_height; y++)
			{
				for (long x = 0; x < k_level_bitmap_width; x++)
				{
					if (pixel_index < k_level_bitmap_width * k_level_bitmap_height)
					{
						unsigned long *pixel = (unsigned long *)bitmap_2d_address(bitmap, (short)x, (short)y, 0);

						*pixel = patch->bitmap_pixels[0][pixel_index];
						pixel_index++;
					}
					else
					{
						error(_error_silent, c_string_resource(3069).c_str());
					}
				}
			}
		}
		else
		{
			error(_error_silent, c_string_resource(3071).c_str(), k_level_bitmap_width, k_level_bitmap_height);
		}

		tag_save(bitmap_index);
	}

	g_multiplayer_level_count++;
}
