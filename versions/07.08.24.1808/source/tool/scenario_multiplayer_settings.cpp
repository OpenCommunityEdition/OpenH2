/* New in 2007: there is no version of 2004. The file name and `loaded_scenario`, `level_data` are in its assertions, `weapon_path` and the locals of the picture reader in the /RTC1 tables. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "tool/scenario_multiplayer_settings.h"
#include "bitmaps/bitmaps.h"
#include "hs/hs.h"
#include "hs/hs_scenario_definitions.h"
#include "main/level_definitions.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "tag_files/files.h"
#include "tag_files/tag_groups.h"

#include <string.h>
#include <windows.h>
// real_math.h has these two as well
#undef REAL_MAX
#undef REAL_MIN
#include <gdiplus.h>

/* ---------- constants */

#define THIS_FILE "..\\architect\\tool\\scenario_multiplayer_settings.cpp"

enum
{
	MAXIMUM_IMAGE_DIMENSION = 2048
};

/* ---------- code */

/* This one lies in front of the others with the inline functions of GDI+ between them, so in 2007 it is in a file of its own, whose name the program does not show. */
wchar_t const *bitmap_new_from_image_file(s_file_reference const *file, bitmap_data **out_bitmap)
{
	wchar_t const *error_text = NULL;
	ULONG_PTR gdiplusToken;
	Gdiplus::GdiplusStartupInput gdiplusStartupInput;

	if (Gdiplus::GdiplusStartup(&gdiplusToken, &gdiplusStartupInput, NULL) == Gdiplus::Ok)
	{
		char path[256];
		wchar_t wpath[256];

		file_reference_get_path(file, path);
		MultiByteToWideChar(GetACP(), 0, path, -1, wpath, NUMBEROF(wpath));

		Gdiplus::Bitmap image(wpath);

		if (image.GetLastStatus() == Gdiplus::Ok)
		{
			if (image.GetWidth() <= MAXIMUM_IMAGE_DIMENSION && image.GetHeight() <= MAXIMUM_IMAGE_DIMENSION)
			{
				bitmap_data *bitmap = bitmap_2d_new((short)image.GetWidth(), (short)image.GetHeight(), 0, _bitmap_format_a8r8g8b8, 0);

				if (bitmap)
				{
					Gdiplus::Color image_pixel(0, 0, 0, 0);

					for (long y = 0; y < bitmap->height; y++)
					{
						for (long x = 0; x < bitmap->width; x++)
						{
							unsigned long *pixel = (unsigned long *)bitmap_2d_address(bitmap, (short)x, (short)y, 0);

							image.GetPixel(x, y, &image_pixel);
							*pixel = (image_pixel.GetAlpha() << 24) | (image_pixel.GetRed() << 16) | (image_pixel.GetGreen() << 8) | image_pixel.GetBlue();
						}
					}

					*out_bitmap = bitmap;
				}
				else
				{
					error_text = L"couldn't allocate a bitmap large enough to hold the image";
				}
			}
			else
			{
				error_text = L"image exceeds maxumum allowable dimensions";
			}
		}
		else
		{
			error_text = L"error opening image file";
		}
	}
	else
	{
		error_text = L"error inititalizing GDI+";
	}

	Gdiplus::GdiplusShutdown(gdiplusToken);

	return error_text;
}

void scenario_set_default_multiplayer_settings(scenario *loaded_scenario)
{
	if (loaded_scenario)
	{
		loaded_scenario->type = _scenario_type_multiplayer;

		long equipment_index = tag_block_add_element(&loaded_scenario->starting_equipment);

		if (equipment_index != NONE)
		{
			scenario_starting_equipment *equipment = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 23, loaded_scenario)->starting_equipment, equipment_index, scenario_starting_equipment);

			equipment->game_types[0] = 12; // "all games"

			tag_group *group = tag_group_get_next(NULL);

			while (strcmp(group->name, "item_collection"))
			{
				group = tag_group_get_next(group);
			}

			char weapon_path[] = "multiplayer\\single_weapons\\smg";

			tag_reference_set(&equipment->item_collections[0], group->group_tag, weapon_path);
		}

		long script_index = tag_block_add_element(&loaded_scenario->hs_scripts);

		if (script_index != NONE)
		{
			hs_script *script = TAG_BLOCK_GET_ELEMENT(&loaded_scenario->hs_scripts, script_index, hs_script);

			strcpy_s(script->name, "player0");
			script->script_type = _hs_script_static;
			script->return_type = _hs_type_unit;
			script->root_expression_index = 0xE37F000C;
		}

		long source_file_index = tag_block_add_element(&loaded_scenario->hs_source_files);

		if (source_file_index != NONE)
		{
			hs_source_file *source_file = TAG_BLOCK_GET_ELEMENT(&loaded_scenario->hs_source_files, source_file_index, hs_source_file);

			strcpy_s(source_file->name, "global_scripts");
			tag_data_resize(&source_file->source, 60);

			char *source = (char *)tag_data_get_address(&source_file->source);

			strcpy_s(source, 60, "(script static unit player0 (unit (list_get (players) 0)))");
		}

		long sky_index = tag_block_add_element(&loaded_scenario->sky_references);

		if (sky_index != NONE)
		{
			tag_reference *sky = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 67, loaded_scenario)->sky_references, sky_index, tag_reference);

			sky->name = "scenarios\\skies\\multi\\halo\\coagulation\\coagulation";
			sky->name_length = strlen(sky->name);
		}

		s_scenario_level_data *level_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 74, loaded_scenario)->level_data, 0, s_scenario_level_data);

		level_data->level_strings.name = "scenarios\\descriptions\\default";
		level_data->level_strings.name_length = strlen(level_data->level_strings.name);

		long level_index = tag_block_add_element(&level_data->multiplayer_levels);

		if (level_index != NONE)
		{
			s_multiplayer_ui_level_definition *level = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 82, level_data)->multiplayer_levels, 0, s_multiplayer_ui_level_definition);

			level->map_id = (e_map_id)NONE;
			level->bitmap.name = "ui\\global_bitmaps\\map_shots\\map_mp_default";
			level->bitmap.name_length = strlen(level->bitmap.name);
			level->maximum_teams[0] = 8;
			level->maximum_teams[1] = 2;
			level->maximum_teams[2] = 8;
			level->maximum_teams[3] = 8;
			level->maximum_teams[4] = 8;
			level->maximum_teams[5] = 8;
			level->maximum_teams[6] = 8;
			level->maximum_teams[7] = 8;
			level->maximum_teams[8] = 8;
			level->maximum_teams[9] = 2;
		}

		loaded_scenario->game_engine_strings.name = "scenarios\\multi\\default\\location_names";
		loaded_scenario->game_engine_strings.name_length = strlen(loaded_scenario->game_engine_strings.name);
	}
}

void scenario_set_type_multiplayer(scenario *loaded_scenario)
{
	if (loaded_scenario)
	{
		loaded_scenario->type = _scenario_type_multiplayer;
	}
}
