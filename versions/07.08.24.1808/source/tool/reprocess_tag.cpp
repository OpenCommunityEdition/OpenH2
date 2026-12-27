/* ---------- headers */

#include "cseries/cseries.h"
#include "architect/h2alang/h2alang.h"
#include "tool/reprocess_tag.h"
#include "cseries/cseries_errors.h"
#include "math/real_math.h"
#include "scenario/scenario.h"
#include "tag_files/files.h"
#include "main/console.h"
#include "tag_files/tag_field_values.h"
#include "tag_files/tag_file_index.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups_list.h"

#include <stdio.h>

/* ---------- constants */

#define TAGS_DIRECTORY_PREFIX "tags\\"
#define GLOBALS_TAG_NAME "globals\\globals"

/* ---------- code */

/* the name is a guess */
static inline bool tag_block_definition_has_useless_padding(tag_block_definition const *definition)
{
	return TEST_FLAG(definition->current_field_set->flags, _tag_field_set_has_useless_padding_bit);
}

void verify_tag_files(char **arguments)
{
	void *index = tag_file_index_build(NULL, NULL, NULL, false);

	if (index)
	{
		tag_group *group;

		for (group = tag_group_get_next(NULL); group; group = tag_group_get_next(group))
		{
			if (!group->child_count)
			{
				if (tag_block_definition_has_useless_padding(group->header_block_definition))
				{
					tag_file_index_iterator iterator;
					tag_file_index_file file;

					error(_error_silent, c_string_resource(3197).c_str(), c_string_converter(group->name).get_wide());

					tag_file_index_iterator_new(&iterator, index, group->group_tag, NULL, false);
					while (tag_file_index_iterator_next(&iterator, &file))
					{
						long tag_index = tag_load(file.group_tag, file.name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit));

						if (tag_index == NONE)
						{
							error(_error_silent, c_string_resource(3198).c_str(), c_string_converter(file.name).get_wide(), c_string_converter(tag_group_get(file.group_tag)->name).get_wide());
						}
						else
						{
							console_printf("verifying %s.%s", file.name, tag_group_get(file.group_tag)->name);
							tag_verify(tag_index);
							tag_unload(tag_index);
						}

						tag_groups_unload_all();
						string_id_reset();
					}
				}
			}
		}
	}

	tag_file_index_free(index);
}

void strip_single_tag_file(char **arguments)
{
	error(_error_silent, c_string_resource(3200).c_str());
}

void tag_file_report(char **arguments)
{
	s_file_reference tag_file;

	file_reference_create_from_path(&tag_file, arguments[0], false);

	char tag_name[k_maximum_filename_length] = { 0 };
	char extension[k_maximum_filename_length] = { 0 };
	unsigned long group_tag;

	file_reference_get_name(&tag_file, FLAG(_name_directory_bit) | FLAG(_name_filename_bit), tag_name);
	file_reference_get_name(&tag_file, FLAG(_name_extension_bit), extension);

	group_tag = group_name_to_group_tag(extension);
	if (group_tag != NONE && tag_file_exists(group_tag, tag_name))
	{
		long globals_index = tag_load(GAME_GLOBALS_DEFINITION_TAG, GLOBALS_TAG_NAME, FLAG(_tag_load_without_children_bit));

		if (globals_index == NONE)
		{
			error(_error_silent, c_string_resource(3201).c_str(), c_string_converter(GLOBALS_TAG_NAME).get_wide());
		}
		else
		{
			global_game_globals = (s_game_globals *)tag_get(GAME_GLOBALS_DEFINITION_TAG, globals_index);
		}

		long tag_index = tag_load(group_tag, tag_name, 0);
		tag_groups_dispose_from_old_map();
	}
	else
	{
		error(_error_silent, c_string_resource(3202).c_str(), c_string_converter(arguments[0]).get_wide());
	}

	error(_error_silent, c_string_resource(3203).c_str());
}

void verify_tag_load(char **arguments)
{
	s_file_reference tag_file;

	file_reference_create_from_path(&tag_file, arguments[0], false);

	char extension[k_maximum_filename_length] = { 0 };
	unsigned long group_tag;

	file_reference_get_name(&tag_file, FLAG(_name_extension_bit), extension);

	group_tag = group_name_to_group_tag(extension);
	if (group_tag != NONE)
	{
		char tag_name[k_maximum_filename_length] = { 0 };
		long tag_index;

		file_reference_get_name(&tag_file, FLAG(_name_directory_bit) | FLAG(_name_filename_bit), tag_name);

		tag_index = tag_load(group_tag, tag_name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_without_children_bit));
		if (tag_index != NONE)
		{
			tag_unload(tag_index);
		}

		tag_groups_unload_all();
	}
}

/* the same as strip_single_tag_file(); no command calls it, the name is a guess */
void strip_all_tag_files(char **arguments)
{
	error(_error_silent, c_string_resource(3200).c_str());
}

void reprocess_tag_files(char **arguments)
{
	char cPath[512];
	long group_index = 0;
	s_find_file_data tag_file_find_data;
	s_file_reference directory;
	s_file_reference found_file;
	file_last_modification_date found_file_date;

	csnzprintf(cPath, sizeof(cPath), "tags\\%s", arguments[0]);
	file_reference_create_from_path(&directory, cPath, true);

	find_files_start(&tag_file_find_data, FLAG(_find_files_recursive_bit), &directory);
	while (find_files_next(&tag_file_find_data, &found_file, &found_file_date))
	{
		char cFilename[k_maximum_filename_length] = { 0 };

		file_reference_get_fullpath(&found_file, cFilename);

		char *extension = strrchr(cFilename, '.');

		if (!extension)
		{
			continue;
		}

		extension++;
		for (group_index = 0; group_index < NUMBEROF(tag_groups_list); group_index++)
		{
			if (!csstricmp(tag_groups_list[group_index]->name, extension))
			{
				break;
			}
		}

		if (group_index >= NUMBEROF(tag_groups_list))
		{
			continue;
		}

		bool read_only = file_read_only(&found_file);

		if (read_only)
		{
			wprintf(c_string_resource(3205).c_str(), c_string_converter(cFilename).get_wide());
			continue;
		}

		wprintf(c_string_resource(3206).c_str(), c_string_converter(cFilename).get_wide());

		extension--;
		*extension = '\0';

		bool success = tag_reprocess(tag_groups_list[group_index]->group_tag, &cFilename[sizeof(TAGS_DIRECTORY_PREFIX) - 1]);

		tag_groups_unload_all();
		if (!success)
		{
			*extension = '.';
			wprintf(c_string_resource(3207).c_str(), c_string_converter(cFilename).get_wide());
			continue;
		}
	}
	find_files_end(&tag_file_find_data);
}
