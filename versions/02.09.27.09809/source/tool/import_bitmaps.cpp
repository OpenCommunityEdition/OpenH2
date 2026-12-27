/* ---------- headers */

#include "bitmaps/bitmap_extract.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/tiff_file.h"
#include "cache/cache_files.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tool/import_bitmaps.h"
#include "tool/tool.h"

#include <stdio.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE ".\\import_bitmaps.cpp"

enum
{
	MAXIMUM_IMPORT_ATTEMPTS = 20
};

/* ---------- prototypes */

static bool bitmap_group_from_data_file(s_file_reference const *data_file, s_file_reference *tag_file);
static bool import_tif(s_file_reference *file, void *user_data);
static bool import_tif_with_format(s_file_reference *file, void *user_data);
static bool import_tif_on_change(s_file_reference *file, void *user_data);
static bool import_bitmap_group(s_file_reference *file, bool retrying, bool warn_if_read_only, short type);
static bool tif_newer_than_bitmap(s_file_reference const *file);
static char *bitmap_tag_name_from_file(s_file_reference const *file, char *tag_name, unsigned long tag_name_size);
static void copy_sequence_names(long destination_index, long source_index);

/* ---------- globals */

static import_definition import_bitmaps_definitions[] =
{
	{ "tif", import_tif, NULL, bitmap_group_from_data_file },
	{ "tiff", import_tif, NULL, bitmap_group_from_data_file }
};

static import_definition import_bitmaps_with_type_definitions[] =
{
	{ "tif", import_tif_with_format, NULL, bitmap_group_from_data_file },
	{ "tiff", import_tif_with_format, NULL, bitmap_group_from_data_file }
};

static import_definition monitor_changed_bitmaps_definitions[] =
{
	{ "tif", import_tif_on_change, NULL, bitmap_group_from_data_file },
	{ "tiff", import_tif_on_change, NULL, bitmap_group_from_data_file }
};

static char tag_directory_name[k_maximum_filename_length];
static bool write_debug_plate;

/* ---------- code */

void import_bitmaps(char **arguments)
{
	s_file_reference directory;

	if (tool_build_paths(arguments[0], NULL, &directory, tag_directory_name, NULL))
	{
		use_import_definitions(import_bitmaps_definitions, NUMBEROF(import_bitmaps_definitions), &directory, NULL, false);
	}
}

void import_bitmaps_with_type(char **arguments)
{
	s_file_reference directory;
	long type = NONE;

	if (strcmp(arguments[1], "2d") == 0)
	{
		type = _bitmap_group_type_2d_textures;
	}
	else if (strcmp(arguments[1], "3d") == 0)
	{
		type = _bitmap_group_type_3d_textures;
	}
	else if (strcmp(arguments[1], "cubemaps") == 0)
	{
		type = _bitmap_group_type_cube_maps;
	}
	else if (strcmp(arguments[1], "sprites") == 0)
	{
		type = _bitmap_group_type_sprites;
	}
	else if (strcmp(arguments[1], "interface") == 0)
	{
		type = _bitmap_group_type_interface_bitmaps;
	}

	if (tool_build_paths(arguments[0], NULL, &directory, tag_directory_name, NULL))
	{
		use_import_definitions(import_bitmaps_with_type_definitions, NUMBEROF(import_bitmaps_with_type_definitions), &directory, &type, false);
	}
}

void monitor_changed_bitmaps(char **arguments)
{
	s_file_reference directory;

	file_reference_create_from_path(&directory, "data", true);
	data_change_watch_with_import_definitions(monitor_changed_bitmaps_definitions, NUMBEROF(monitor_changed_bitmaps_definitions), &directory, NULL);
}

void import_bitmaps_debug(char **arguments)
{
	write_debug_plate = true;
	import_bitmaps(arguments);
}

static char *bitmap_tag_name_from_file(s_file_reference const *file, char *tag_name, unsigned long tag_name_size)
{
	char filename[k_maximum_filename_length];

	file_reference_get_name(file, FLAG(_name_directory_bit) | FLAG(_name_filename_bit), filename);

	return csnzprintf(tag_name, tag_name_size, "%s", strchr(filename, '\\') + 1);
}

static bool tif_newer_than_bitmap(s_file_reference const *file)
{
	bool newer = true;
	char data_name[k_maximum_filename_length];
	char tag_name[k_maximum_filename_length];
	char tag_path[k_maximum_filename_length];
	s_file_reference tag_file;

	file_reference_get_name(file, FLAG(_name_directory_bit) | FLAG(_name_filename_bit), data_name);
	csnzprintf(tag_name, sizeof(tag_name), "%s", strchr(data_name, '\\') + 1);
	tag_file_get_path(BITMAP_GROUP_TAG, tag_name, tag_path);
	file_reference_create_from_path(&tag_file, tag_path, false);

	if (file_exists(&tag_file))
	{
		file_last_modification_date tag_date;
		file_last_modification_date data_date;

		file_get_last_modification_date(&tag_file, &tag_date);
		file_get_last_modification_date(file, &data_date);
		newer = file_compare_last_modification_dates(&tag_date, &data_date) < 0;
	}

	return newer;
}

static void copy_sequence_names(long destination_index, long source_index)
{
	bitmap_group *destination_group = bitmap_group_get(destination_index);
	bitmap_group *source_group = bitmap_group_get(source_index);

	for (short sequence_index = 0; sequence_index < destination_group->sequences.count; sequence_index++)
	{
		bitmap_group_sequence *destination_sequence = TAG_BLOCK_GET_ELEMENT(&destination_group->sequences, sequence_index, bitmap_group_sequence);

		if (sequence_index < source_group->sequences.count)
		{
			bitmap_group_sequence *source_sequence = TAG_BLOCK_GET_ELEMENT(&source_group->sequences, sequence_index, bitmap_group_sequence);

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
	char data_name[k_maximum_filename_length];
	char tag_name[k_maximum_filename_length];

	file_reference_get_name(data_file, FLAG(_name_directory_bit) | FLAG(_name_filename_bit), data_name);
	csnzprintf(tag_name, sizeof(tag_name), "%s", strchr(data_name, '\\') + 1);
	tag_file_get_file_reference(tag_file, BITMAP_GROUP_TAG, tag_name);

	return file_exists(tag_file);
}

static bool import_bitmap_group(s_file_reference *file, bool retrying, bool warn_if_read_only, short type)
{
	bool success = false;
	bitmap_data *plate;
	char const *tiff_error;
	char tag_name[k_maximum_filename_length];

	file_reference_get_path(file, tag_name);

	if (strstr(tag_name, "--.tif"))
	{
		printf("skipping...\n");

		return true;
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

	tiff_error = tiff_import(file, &plate, NULL, _bitmap_format_a8r8g8b8);

	if (!tiff_error)
	{
		char filename[k_maximum_filename_length];
		long old_group_index;
		long group_index;
		bitmap_group *group;

		file_reference_get_name(file, FLAG(_name_filename_bit), filename);
		bitmap_tag_name_from_file(file, tag_name, sizeof(tag_name));
		old_group_index = tag_load(BITMAP_GROUP_TAG, tag_name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit));

		if (old_group_index == NONE)
		{
			group_index = tag_new(BITMAP_GROUP_TAG, tag_name);
			old_group_index = NONE;
			group = bitmap_group_get(group_index);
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
					plate->base_address = debug_realloc(plate->base_address, sizeof(pixel32) * plate->height * plate->width, 0, THIS_FILE, 320, NULL, NULL, NULL);
				}
			}
		}
		else
		{
			// the old one stays until its names are copied
			tag_rename(old_group_index, "");
			group_index = tag_load(BITMAP_GROUP_TAG, tag_name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit));
			group = bitmap_group_get(group_index);
			tag_block_resize(&group->sequences, 0);
		}

		if (tool_can_save_tag(group_index, true))
		{
			group = bitmap_group_get(group_index);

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
					error(_error_silent, "### ERROR no bitmaps imported for group '%s'", tag_get_name(group_index));
				}
			}

			tag_unload(group_index);
		}
		else if (warn_if_read_only)
		{
			error(_error_silent, "### WARNING: could not import bitmap '%s', as it is not checked out", tag_name);
		}

		if (old_group_index != NONE)
		{
			tag_unload(old_group_index);
		}

		bitmap_delete(plate);
	}
	else if (!retrying)
	{
		error(_error_silent, "### WARNING: failed to open TIFF: %s", tiff_error);
	}

	return success;
}

static bool import_tif(s_file_reference *file, void *user_data)
{
	import_bitmap_group(file, false, false, NONE);

	return true;
}

static bool import_tif_with_format(s_file_reference *file, void *user_data)
{
	import_bitmap_group(file, false, false, *(short *)user_data);

	return true;
}

static bool import_tif_on_change(s_file_reference *file, void *user_data)
{
	bool success = false;
	long attempt_count = 0;

	if (tif_newer_than_bitmap(file))
	{
		// the program that saves the file may still have it open
		do
		{
			success = import_bitmap_group(file, true, true, NONE);
			attempt_count++;
		} while (!success && attempt_count < MAXIMUM_IMPORT_ATTEMPTS);
	}

	return success;
}
