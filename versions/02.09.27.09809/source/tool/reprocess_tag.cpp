/* ---------- headers */

#include "cseries/cseries.h"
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
				bool has_useless_padding = TEST_FLAG(group->header_block_definition->current_field_set->flags, _tag_field_set_has_useless_padding_bit);

				if (has_useless_padding)
				{
					tag_file_index_iterator iterator;
					tag_file_index_file file;

					error(_error_silent, "verifying %s tags", group->name);

					tag_file_index_iterator_new(&iterator, index, group->group_tag, NULL, false);
					while (tag_file_index_iterator_next(&iterator, &file))
					{
						long tag_index = tag_load(file.group_tag, file.name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit));

						if (tag_index == NONE)
						{
							error(_error_silent, "### BAD TAG: %s.%s", file.name, tag_group_get(file.group_tag)->name);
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
	error(_error_silent, "cannot strip useless fields...");
}

void tag_file_report(char **arguments)
{
	s_file_reference file;

	file_reference_create_from_path(&file, arguments[0], false);

	char tag_name[k_maximum_filename_length] = "";
	char group_name[k_maximum_filename_length] = "";
	unsigned long group_tag;

	file_reference_get_name(&file, FLAG(_name_directory_bit) | FLAG(_name_filename_bit), tag_name);
	file_reference_get_name(&file, FLAG(_name_extension_bit), group_name);

	group_tag = group_name_to_group_tag(group_name);
	if (group_tag != NONE && tag_file_exists(group_tag, tag_name))
	{
		long globals_index = tag_load(GAME_GLOBALS_DEFINITION_TAG, GLOBALS_TAG_NAME, FLAG(_tag_load_without_children_bit));

		if (globals_index == NONE)
		{
			error(_error_silent, "unable to load game globals '%s', loading tag may fail", GLOBALS_TAG_NAME);
		}
		else
		{
			global_game_globals = (s_game_globals *)tag_get(GAME_GLOBALS_DEFINITION_TAG, globals_index);
		}

		tag_load(group_tag, tag_name, 0);
		tag_groups_dispose_from_old_map();
	}
	else
	{
		error(_error_silent, "### tag %s does not exist...", arguments[0]);
	}

	error(_error_silent, "### report end");
}

void verify_tag_load(char **arguments)
{
	s_file_reference tag_file;

	file_reference_create_from_path(&tag_file, arguments[0], false);

	char extension[k_maximum_filename_length] = "";
	unsigned long group_tag;

	file_reference_get_name(&tag_file, FLAG(_name_extension_bit), extension);

	group_tag = group_name_to_group_tag(extension);
	if (group_tag != NONE)
	{
		char tag_name[k_maximum_filename_length] = "";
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

void reprocess_tag_files(char **arguments)
{
	char path[512];
	s_file_reference directory;
	s_find_file_data find_data;
	s_file_reference file;
	file_last_modification_date date;

	csnzprintf(path, sizeof(path), "tags\\%s", arguments[0]);
	file_reference_create_from_path(&directory, path, true);

	find_files_start(&find_data, FLAG(_find_files_recursive_bit), &directory);
	while (find_files_next(&find_data, &file, &date))
	{
		char name[k_maximum_filename_length] = "";
		char *extension;

		file_reference_get_fullpath(&file, name);
		extension = strrchr(name, '.');
		if (extension)
		{
			long group_index;

			extension++;
			for (group_index = 0; group_index < NUMBEROF(tag_groups_list); group_index++)
			{
				if (!csstricmp(tag_groups_list[group_index]->name, extension))
				{
					break;
				}
			}

			if (group_index < NUMBEROF(tag_groups_list))
			{
				if (file_read_only(&file))
				{
					printf("   Error - \"%s\" is read-only\r\n", name);
				}
				else
				{
					printf("Processing: \"%s\"\r\n", name);

					extension--;
					*extension = '\0';

					bool success = tag_reprocess(tag_groups_list[group_index]->group_tag, &name[sizeof(TAGS_DIRECTORY_PREFIX) - 1]);

					tag_groups_unload_all();
					if (!success)
					{
						*extension = '.';
						printf("   Error occurred processing \"%s\"\\r\n", name);
					}
				}
			}
		}
	}
	find_files_end(&find_data);
}
