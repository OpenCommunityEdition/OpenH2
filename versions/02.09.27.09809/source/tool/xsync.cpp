/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/array.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"
#include "tool/xsync.h"

#include <stdio.h>
#include <windows.h>
#include <shlwapi.h>

/* ---------- constants */

enum
{
	k_tag_path_prefix_length = 5 /* "tags" and the backslash */
};

/* ---------- types */

struct sync_file_finder
{
	bool active;
	s_find_file_data find_file_data;
};

/* ---------- globals */

/* the tags of xsync magic: without a sign or with + they are taken, with - they are left out */
static char const *const xsync_magic_patterns[] =
{
	"-test\\*",
	"-scenarios\\test\\*"
};

/* ---------- code */

void xsync(char **arguments)
{
	tag_files_sync(0);
}

void xsync_recache_failed_tags(char **arguments)
{
	tag_files_sync(FLAG(_tag_files_sync_recache_failed_tags_bit));
}

void xsync_clean(char **arguments)
{
	tag_files_sync(FLAG(_tag_files_sync_clean_bit));
}

void xsync_misc(char **arguments)
{
	tag_files_sync(FLAG(_tag_files_sync_misc_bit));
}

void xsync_track_debug(char **arguments)
{
	tag_files_sync(FLAG(_tag_files_sync_clean_bit) | FLAG(_tag_files_sync_custom_bit));
}

static bool sync_file_finder_next(void *user_data, s_file_reference *file, s_file_last_modification_date *date)
{
	sync_file_finder *finder = (sync_file_finder *)user_data;
	bool result = false;

	do
	{
		char path[k_maximum_filename_length + k_tag_path_prefix_length];

		if (!find_files_next(&finder->find_file_data, file, date))
		{
			break;
		}

		long weight = 1;

		file_reference_get_fullpath(file, path);
		for (unsigned long pattern_index = 0; pattern_index < NUMBEROF(xsync_magic_patterns); pattern_index++)
		{
			char const *pattern = xsync_magic_patterns[pattern_index];
			long pattern_weight = 1;

			if (*pattern == '-')
			{
				pattern++;
				pattern_weight = -1;
			}
			else if (*pattern == '+')
			{
				pattern++;
			}
			if (PathMatchSpecA(&path[k_tag_path_prefix_length], pattern))
			{
				weight += pattern_weight;
			}
		}
		result = weight >= 1;
	}
	while (!result);

	return result;
}

static void sync_file_finder_reset(void *user_data)
{
	sync_file_finder *finder = (sync_file_finder *)user_data;
	s_file_reference directory;

	if (finder->active)
	{
		find_files_end(&finder->find_file_data);
	}
	tag_file_get_file_reference(&directory, NONE, NULL);
	find_files_start(&finder->find_file_data, FLAG(_find_files_recursive_bit), &directory);
}

void xsync_magic(char **arguments)
{
	sync_file_finder finder;
	sync_file_index_builder builder;

	finder.active = false;
	builder.user_data = &finder;
	builder.next_proc = sync_file_finder_next;
	builder.reset_proc = sync_file_finder_reset;
	builder.update_existing_files = false;
	tag_files_sync_custom(FLAG(_tag_files_sync_custom_bit), &builder);
	find_files_end(&finder.find_file_data);
}

/* The file has the name of a tag file on each line. */
static void xsync_file_list(char const *filename, bool update_existing_files)
{
	array_template<s_file_reference> files;
	FILE *list = fopen(filename, "rt");

	if (list)
	{
		char line[256];

		while (fgets(line, sizeof(line), list))
		{
			char *line_end = strpbrk(line, "\r\n\t");
			s_file_reference *file;

			if (line_end > line)
			{
				*line_end = '\0';
			}
			else
			{
				fscanf(list, "%*s\r\n");
			}

			file = &files.new_element();
			file_reference_create_from_path(file, tag_files_get_root_directory_path(), true);
			file_reference_set_name(file, line);
		}
		fclose(list);
		sync_files(files.get_elements(), files.count, update_existing_files, 0);
	}
}

void xsync_list(char **arguments)
{
	xsync_file_list(arguments[0], true);
}

void xsync_list_only_newer(char **arguments)
{
	xsync_file_list(arguments[0], false);
}
