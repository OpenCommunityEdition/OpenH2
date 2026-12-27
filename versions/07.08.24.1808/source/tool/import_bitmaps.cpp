/* ---------- headers */

#include "architect/h2alang/h2alang.h"
#include "bitmaps/bitmap_extract.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/targa_file.h"
#include "cache/cache_files.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tool/import_bitmaps.h"
#include "tool/tool.h"

#include <shlwapi.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include <wchar.h>

/* ---------- constants */

#define THIS_FILE ".\\import_bitmaps.cpp"

enum
{
	MAXIMUM_IMPORT_ATTEMPTS = 20
};

/* ---------- prototypes */

/* in bitmaps/bmp_file.cpp; both return the error, their names are ours */
wchar_t const *bmp_import(s_file_reference *file, bitmap_data **bitmap);

/* reads all other formats with GDI+ */
wchar_t const *bitmap_new_from_image_file(s_file_reference const *file, bitmap_data **bitmap);

static bool bitmap_group_from_data_file(s_file_reference const *data_file, s_file_reference *tag_file);
static bool import_tif(s_file_reference *file, void *user_data);
static bool import_tif_with_format(s_file_reference *file, void *user_data);
static bool import_tif_on_change(s_file_reference *file, void *user_data);
static bool import_bitmap_group(s_file_reference *file, bool retrying, bool warn_if_read_only, short type);
static bool tif_newer_than_bitmap(s_file_reference const *file);
static char *bitmap_tag_name_from_file(s_file_reference const *file, char *tag_name, unsigned long tag_name_size);

/* ---------- globals */

static import_definition import_bitmaps_definitions[] =
{
	{ "tif", import_tif, NULL, bitmap_group_from_data_file },
	{ "tiff", import_tif, NULL, bitmap_group_from_data_file },
	{ "tga", import_tif, NULL, bitmap_group_from_data_file },
	{ "jpg", import_tif, NULL, bitmap_group_from_data_file },
	{ "bmp", import_tif, NULL, bitmap_group_from_data_file }
};

static import_definition import_bitmaps_with_type_definitions[] =
{
	{ "tif", import_tif_with_format, NULL, bitmap_group_from_data_file },
	{ "tiff", import_tif_with_format, NULL, bitmap_group_from_data_file },
	{ "tga", import_tif_with_format, NULL, bitmap_group_from_data_file },
	{ "jpg", import_tif_with_format, NULL, bitmap_group_from_data_file },
	{ "bmp", import_tif_with_format, NULL, bitmap_group_from_data_file }
};

static import_definition monitor_changed_bitmaps_definitions[] =
{
	{ "tif", import_tif_on_change, NULL, bitmap_group_from_data_file },
	{ "tiff", import_tif_on_change, NULL, bitmap_group_from_data_file },
	{ "tga", import_tif_on_change, NULL, bitmap_group_from_data_file },
	{ "jpg", import_tif_on_change, NULL, bitmap_group_from_data_file },
	{ "bmp", import_tif_on_change, NULL, bitmap_group_from_data_file }
};

static wchar_t tag_directory_name[k_maximum_filename_length];
static bool write_debug_plate;

/* ---------- code */

void import_bitmaps(wchar_t **arguments)
{
	s_file_reference data_reference;

	if (tool_build_paths(arguments[0], NULL, &data_reference, tag_directory_name, NULL))
	{
		use_import_definitions(import_bitmaps_definitions, NUMBEROF(import_bitmaps_definitions), &data_reference, NULL, false);
	}
}

void import_bitmaps_with_type(wchar_t **arguments)
{
	s_file_reference data_reference;
	short desired_type = NONE;

	if (wcscmp(arguments[1], L"2d") == 0)
	{
		desired_type = _bitmap_group_type_2d_textures;
	}
	else if (wcscmp(arguments[1], L"3d") == 0)
	{
		desired_type = _bitmap_group_type_3d_textures;
	}
	else if (wcscmp(arguments[1], L"cubemaps") == 0)
	{
		desired_type = _bitmap_group_type_cube_maps;
	}
	else if (wcscmp(arguments[1], L"sprites") == 0)
	{
		desired_type = _bitmap_group_type_sprites;
	}
	else if (wcscmp(arguments[1], L"interface") == 0)
	{
		desired_type = _bitmap_group_type_interface_bitmaps;
	}

	if (tool_build_paths(arguments[0], NULL, &data_reference, tag_directory_name, NULL))
	{
		use_import_definitions(import_bitmaps_with_type_definitions, NUMBEROF(import_bitmaps_with_type_definitions), &data_reference, &desired_type, false);
	}
}

void monitor_changed_bitmaps(wchar_t **arguments)
{
	s_file_reference data_reference;

	file_reference_create_from_path(&data_reference, "data", true);
	data_change_watch_with_import_definitions(monitor_changed_bitmaps_definitions, NUMBEROF(monitor_changed_bitmaps_definitions), &data_reference, NULL);
}

void import_bitmaps_debug(wchar_t **arguments)
{
	write_debug_plate = true;
	import_bitmaps(arguments);
}

static char *bitmap_tag_name_from_file(s_file_reference const *file, char *tag_name, unsigned long tag_name_size)
{
	char filename[k_maximum_filename_length];

	file_reference_get_name(file, FLAG(_name_directory_bit) | FLAG(_name_filename_bit), filename);

	return csnzprintf(tag_name, tag_name_size, "%s", strstr(filename, "\\data\\") + 6);
}

static bool tif_newer_than_bitmap(s_file_reference const *file)
{
	bool newer = true;
	char tag_name[k_maximum_filename_length];
	char tag_file_name[k_maximum_filename_length];
	s_file_reference tag_file;

	bitmap_tag_name_from_file(file, tag_name, sizeof(tag_name));
	tag_file_get_path(BITMAP_GROUP_TAG, tag_name, tag_file_name);
	file_reference_create_from_path(&tag_file, tag_file_name, false);

	if (file_exists(&tag_file))
	{
		file_last_modification_date tag_file_modify_date;
		file_last_modification_date image_file_modify_date;

		file_get_last_modification_date(&tag_file, &tag_file_modify_date);
		file_get_last_modification_date(file, &image_file_modify_date);
		newer = file_compare_last_modification_dates(&tag_file_modify_date, &image_file_modify_date) < 0;
	}

	return newer;
}

void copy_sequence_names(long destination_index, long source_index)
{
	bitmap_group *destination_group = bitmap_group_get(destination_index);
	bitmap_group *source_group = bitmap_group_get(source_index);

	for (short sequence_index = 0; sequence_index < destination_group->sequences.count; sequence_index++)
	{
		bitmap_group_sequence *destination_sequence = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 544, destination_group)->sequences, sequence_index, bitmap_group_sequence);

		if (sequence_index < source_group->sequences.count)
		{
			bitmap_group_sequence *source_sequence = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 548, source_group)->sequences, sequence_index, bitmap_group_sequence);

			csstrnzcpy(destination_sequence->name, source_sequence->name, sizeof(destination_sequence->name));
			destination_sequence->name[sizeof(destination_sequence->name) - 1] = '\0';
		}
		else
		{
			csnzprintf(destination_sequence->name, sizeof(destination_sequence->name), "import #%d", sequence_index);
			destination_sequence->name[sizeof(destination_sequence->name) - 1] = '\0';
		}
	}
}

static bool bitmap_group_from_data_file(s_file_reference const *data_file, s_file_reference *tag_file)
{
	char tag_name[k_maximum_filename_length];

	bitmap_tag_name_from_file(data_file, tag_name, sizeof(tag_name));
	tag_file_get_file_reference(tag_file, BITMAP_GROUP_TAG, tag_name);

	return file_exists(tag_file);
}

static bool import_bitmap_group(s_file_reference *file, bool retrying, bool warn_if_read_only, short type)
{
	/* a bitmap that is there in two formats is imported once; the name is ours */
	static std::vector<std::string> imported_paths;
	bool success = false;
	bitmap_data *plate = NULL;
	char path[k_maximum_filename_length];

	file_reference_get_path(file, path);

	if (strstr(path, "--.tif"))
	{
		wprintf(c_string_resource(2983).c_str());

		return true;
	}

	PathRemoveExtensionA(path);

	for (unsigned long path_index = 0; path_index < imported_paths.size(); path_index++)
	{
		if (strcmp(path, imported_paths[path_index].c_str()) == 0)
		{
			file_reference_get_path(file, path);
			wprintf(c_string_resource(2984).c_str());

			return true;
		}
	}

	switch (type)
	{
		case _bitmap_group_type_2d_textures:
		case _bitmap_group_type_3d_textures:
		case _bitmap_group_type_cube_maps:
		case _bitmap_group_type_sprites:
		case _bitmap_group_type_interface_bitmaps:
			break;

		default:
			type = _bitmap_group_type_2d_textures;
			break;
	}

	char filename[k_maximum_filename_length];
	wchar_t filename_wide[k_maximum_filename_length];

	file_reference_get_name(file, FLAG(_name_extension_bit), filename);

	wchar_t const *import_error = NULL;

	if (strstr(filename, "tga"))
	{
		plate = targa_import(file);

		if (!plate)
		{
			char actual_filename[k_maximum_filename_length];

			file_reference_get_name(file, FLAG(_name_filename_bit), actual_filename);
			wcsncpy(filename_wide, c_string_converter(actual_filename).get_wide(), NUMBEROF(filename_wide));
			import_error = filename_wide;
		}
	}
	else if (strstr(filename, "bmp"))
	{
		import_error = bmp_import(file, &plate);
	}
	else
	{
		import_error = bitmap_new_from_image_file(file, &plate);
	}

	if (!import_error && plate)
	{
		char tag_name[k_maximum_filename_length];
		long old_group_index;
		long group_index;

		file_reference_get_name(file, FLAG(_name_filename_bit), filename);
		bitmap_tag_name_from_file(file, tag_name, sizeof(tag_name));
		old_group_index = tag_load(BITMAP_GROUP_TAG, tag_name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit));

		if (old_group_index == NONE)
		{
			group_index = tag_new(BITMAP_GROUP_TAG, tag_name);
			old_group_index = NONE;

			bitmap_group *group = bitmap_group_get(group_index);

			group->type = type;
			group->usage = _bitmap_group_usage_default;

			if (type == _bitmap_group_type_interface_bitmaps)
			{
				group->format = 4;
			}
			else
			{
				long height = plate->height;

				while (height & (height - 1))
				{
					height++;
				}

				if (height > plate->height)
				{
					plate->height = (short)height;
					plate->base_address = debug_realloc(plate->base_address, sizeof(pixel32) * (plate->width * plate->height), 0, THIS_FILE, 461, NULL, NULL, NULL);
				}
			}
		}
		else
		{
			// the old one stays until its names are copied
			tag_rename(old_group_index, "");
			group_index = tag_load(BITMAP_GROUP_TAG, tag_name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit));

			bitmap_group *group = bitmap_group_get(group_index);

			tag_block_resize(&group->sequences, 0);
		}

		if (tool_can_save_tag(group_index, true))
		{
			bitmap_group *group = bitmap_group_get(group_index);

			if (bitmaps_extract_from_plate(plate, group, write_debug_plate ? filename : NULL))
			{
				if (group->bitmaps.count > 0)
				{
					if (old_group_index != NONE)
					{
						copy_sequence_names(group_index, old_group_index);
					}

					tag_save(group_index);
					success = true;
				}
				else
				{
					tag_save(group_index);
					error(_error_silent, c_string_resource(2985).c_str(), c_string_converter(tag_get_name(group_index)).get_wide());
				}
			}

			tag_unload(group_index);
		}
		else
		{
			error(_error_silent, c_string_resource(2986).c_str(), c_string_converter(tag_name).get_wide());
		}

		if (old_group_index != NONE)
		{
			tag_unload(old_group_index);
		}

		bitmap_delete(plate);
	}
	else if (!retrying)
	{
		error(_error_silent, c_string_resource(2987).c_str(), c_string_converter(import_error).get_wide());
	}

	if (success)
	{
		file_reference_get_path(file, filename);
		PathRemoveExtensionA(filename);

		std::string path(filename);

		imported_paths.push_back(path);
	}

	wprintf(c_string_resource(2870).c_str());

	return success;
}

static bool import_tif(s_file_reference *file, void *user_data)
{
	short type = NONE;

	import_bitmap_group(file, false, false, type);

	return true;
}

static bool import_tif_with_format(s_file_reference *file, void *user_data)
{
	short type = *(short *)user_data;

	import_bitmap_group(file, false, false, type);

	return true;
}

static bool import_tif_on_change(s_file_reference *file, void *user_data)
{
	bool success = false;
	long attempt_count = 0;
	short type = NONE;

	if (tif_newer_than_bitmap(file))
	{
		// the program that saves the file may still have it open
		do
		{
			success = import_bitmap_group(file, true, true, type);
			attempt_count++;
		} while (!success && attempt_count < MAXIMUM_IMPORT_ATTEMPTS);
	}

	return success;
}
