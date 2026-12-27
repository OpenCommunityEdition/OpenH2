/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_files.h"
#include <string.h>

#ifdef TAG_BUILD
#include "cseries/cseries_errors.h"
#include "memory/byte_swapping.h"
#include "tag_files/files.h"
#include "tag_files/single_tag_file.h"
#include "tag_files/tag_groups.h"
#include <stdio.h>
#endif

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\tag_files\\tag_files.cpp"

#define TAG_FILES_DIRECTORY "tags"
#define TAG_FILES_VOLUME_NAME "halo"
#define TAG_FILES_EXTENSION_SEPARATOR "."

#ifdef TAG_BUILD

/* ---------- globals */

static byte_swap_code tag_header_byte_swap_codes[] =
{
	_begin_bs_array, 1,
	36,
	_4byte,
	_4byte,
	_4byte,
	_4byte,
	_4byte,
	_2byte,
	_1byte,
	_1byte,
	_4byte,
	_end_bs_array
};

byte_swap_definition tag_header_bs_definition =
{
	"tag_header",
	sizeof(tag_header),
	tag_header_byte_swap_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE
};

static struct
{
	c_single_tag_file file;
	bool open;
} tag_file_globals;

/* ---------- public code */

void tag_files_open(void)
{
	match_assert(THIS_FILE, 130, !tag_file_globals.open);

	byte_swap_data(&tag_header_bs_definition, NULL, 0);
	file_location_set_volume(_file_reference_cd_relative, TAG_FILES_VOLUME_NAME);
	tag_groups_initialize();
	tag_file_globals.file.initialize();
	tag_file_globals.open = true;
}

void tag_files_close(void)
{
	tag_file_globals.file.close();
	tag_file_globals.open = false;
	tag_groups_dispose();
}

void tag_files_flush(void)
{
	match_assert(THIS_FILE, 168, tag_file_globals.open);

	tag_file_globals.file.close();
}

bool tag_file_new(unsigned long group_tag, char const *name)
{
	tag_group *group = tag_group_get(group_tag);
	bool success = false;

	match_assert(THIS_FILE, 182, tag_file_globals.open);
	match_assert(THIS_FILE, 183, group);

	if (strlen(name) > 0 && tag_file_globals.file.create(group_tag, name))
	{
		success = true;
	}

	return success;
}

bool tag_file_open(unsigned long group_tag, char const *name, bool *read_only, unsigned long *checksum, bool fail_silently, long *result_code)
{
	bool success;

	if (result_code)
	{
		*result_code = _tag_file_open_success;
	}

	success = tag_file_globals.file.open(group_tag, name, false, fail_silently, result_code);
	if (success)
	{
		if (read_only)
		{
			*read_only = tag_file_globals.file.read_only();
		}

		if (checksum)
		{
			*checksum = tag_file_globals.file.checksum();
		}

		success = true;
	}

	match_assert(THIS_FILE, 234, success || !result_code || (*result_code != _tag_file_open_success));

	return success;
}

bool tag_file_seek(long position)
{
	bool success = false;

	if (tag_file_globals.file.seek(position))
	{
		success = true;
	}

	return success;
}

bool tag_file_read(long position, long size, bool fail_silently, void *buffer)
{
	bool success = false;

	if (tag_file_globals.file.read(position, size, fail_silently, buffer))
	{
		success = true;
	}

	return success;
}

bool tag_file_write(long position, long size, void *buffer)
{
	bool success = false;

	if (tag_file_globals.file.write(position, size, buffer))
	{
		success = true;
	}

	return success;
}

bool tag_file_current_checksum(unsigned long *out_checksum)
{
	bool success = false;

	match_assert(THIS_FILE, 287, out_checksum);

	if (tag_file_globals.file.is_open())
	{
		*out_checksum = tag_file_globals.file.checksum();
		success = true;
	}

	return success;
}

bool tag_file_needs_byteswapping(void)
{
	return tag_file_globals.file.needs_byteswapping();
}

bool tag_file_has_broken_field_set_definitions(void)
{
	return tag_file_globals.file.has_broken_field_set_definitions();
}

unsigned long group_name_to_group_tag(char const *group_name)
{
	unsigned long group_tag = NONE;
	tag_group *group;

	for (group = tag_group_get_next(NULL); group; group = tag_group_get_next(group))
	{
		if (strcmp(group->name, group_name) == 0)
		{
			group_tag = group->group_tag;
			break;
		}
	}

	return group_tag;
}

char const *tag_files_get_root_directory_path(void)
{
	return TAG_FILES_DIRECTORY;
}

bool tag_file_get_file_reference(file_reference *reference, unsigned long group_tag, char const *name)
{
	bool success = false;

	file_reference_create(reference, _file_reference_application_relative);
	file_reference_add_directory(reference, TAG_FILES_DIRECTORY);

	if (name)
	{
		tag_group *group = tag_group_get(group_tag);

		if (!strchr(name, '/'))
		{
			if (group)
			{
				unsigned int length = strlen(name);

				length += strlen(TAG_FILES_EXTENSION_SEPARATOR);
				length += strlen(group->name);

				if (group && length <= TAG_FILE_NAME_LENGTH)
				{
					char filename[TAG_FILE_NAME_LENGTH + 1];

					sprintf(filename, "%s%s%s", name, TAG_FILES_EXTENSION_SEPARATOR, group->name);
					file_reference_set_name(reference, filename);
					success = true;
				}
				else
				{
					error(_error_silent, "file name '%s%s%s' is too long", name, TAG_FILES_EXTENSION_SEPARATOR, group->name);
				}
			}
			else
			{
				file_reference_add_directory(reference, name);
			}
		}
		else
		{
			error(_error_silent, "'/' is not a valid directory separator for tag files.");
		}
	}
	else
	{
		success = true;
	}

	return success;
}

#endif

char const *tag_name_strip_path(char const *name)
{
	char const *name_without_path;

	match_assert(THIS_FILE, 484, name);

	name_without_path = strrchr(name, '\\');
	if (name_without_path)
	{
		name_without_path++;
	}
	else
	{
		name_without_path = name;
	}

	return name_without_path;
}

bool tag_file_report_error(bool fatal, long *worst_error, long error)
{
	bool failed = false;

	if (worst_error)
	{
		*worst_error = MAX(*worst_error, error);
		failed = true;
	}

	return !failed;
}

#ifdef TAG_BUILD

bool tag_file_read_only(unsigned long group_tag, char const *name)
{
	bool success = false;
	file_reference reference;

	if (tag_file_get_file_reference(&reference, group_tag, name) && file_read_only(&reference))
	{
		success = true;
	}

	return success;
}

bool tag_file_exists(unsigned long group_tag, char const *name)
{
	bool success = false;
	file_reference reference;

	if (tag_file_get_file_reference(&reference, group_tag, name) && file_exists(&reference))
	{
		success = true;
	}

	return success;
}

void tag_file_get_path(unsigned long group_tag, char const *name, char *path)
{
	file_reference reference;

	tag_file_get_file_reference(&reference, group_tag, name);
	file_reference_get_name(&reference, FLAG(_name_directory_bit) | FLAG(_name_filename_bit) | FLAG(_name_extension_bit), path);
}

bool tag_file_checksum(unsigned long group_tag, char const *name, unsigned long *out_checksum)
{
	bool success = false;
	file_reference reference;

	match_assert(THIS_FILE, 351, out_checksum);

	if (tag_file_get_file_reference(&reference, group_tag, name) && file_exists(&reference))
	{
		c_single_tag_file tag_file;

		tag_file.initialize();
		if (tag_file.open(group_tag, name, false, true, NULL))
		{
			*out_checksum = tag_file.checksum();
			success = true;
		}
		tag_file.close();
	}

	return success;
}

#endif
