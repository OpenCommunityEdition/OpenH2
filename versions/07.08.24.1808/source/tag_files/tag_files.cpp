/* ---------- headers */

#include "cseries/cseries.h"
#ifdef TAG_BUILD
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "memory/byte_swapping.h"
#include "tag_files/files.h"
#include "tag_files/single_tag_file.h"
#endif // TAG_BUILD
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#ifdef TAG_BUILD
#include "tag_files/tag_groups.h"
#endif // TAG_BUILD

#include <shlwapi.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "..\\tag_files\\tag_files.cpp"

#define TAG_FILES_DIRECTORY "tags"
#define TAG_FILES_VOLUME_NAME "halo2"
#define TAG_FILES_EXTENSION_SEPARATOR "."

/* ---------- globals */

#ifdef TAG_BUILD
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
#else // TAG_BUILD
long const c_single_tag_file::k_max_buffer_size = 0x40000;
#endif // TAG_BUILD

/* ---------- public code */

#ifdef TAG_BUILD
bool tag_files_open(void)
{
	match_assert(THIS_FILE, 134, !tag_file_globals.open);

	byte_swap_data(&tag_header_bs_definition, NULL, 0);
	file_location_set_volume(_file_reference_cd_relative, TAG_FILES_VOLUME_NAME);
	tag_groups_initialize();
	tag_file_globals.file.initialize();
	tag_file_globals.open = true;

	return true;
}

void tag_files_close(void)
{
	tag_file_globals.file.dispose();
	tag_file_globals.open = false;
	tag_groups_dispose();
}

void tag_files_flush(void)
{
	match_assert(THIS_FILE, 171, tag_file_globals.open);

	tag_file_globals.file.close();
}

bool tag_file_new(unsigned long group_tag, char const *name)
{
	tag_group *group = tag_group_get(group_tag);
	bool success = false;

	match_assert(THIS_FILE, 185, tag_file_globals.open);
	match_assert(THIS_FILE, 186, group);

	if (strlen(name) > 0 && tag_file_globals.file.create(group_tag, name))
	{
		success = true;
	}

	return success;
}

bool tag_file_open(unsigned long group_tag, char const *name, bool *read_only, unsigned long *checksum, bool fail_silently, long *result_code)
{
	bool success = false;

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

bool tag_file_has_old_string_ids(void)
{
	return tag_file_globals.file.has_old_string_ids();
}

bool tag_file_has_useless_padding(void)
{
	return tag_file_globals.file.has_useless_padding();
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

bool tag_file_get_file_reference(s_file_reference *reference, unsigned long group_tag, char const *name)
{
	bool success = false;

	file_reference_create(reference, _file_reference_application_relative);
	if (PathIsRelativeA(name))
	{
		file_reference_add_directory(reference, tag_files_get_root_directory_path());
	}

	if (!success && name)
	{
		tag_group *group = tag_group_get(group_tag);

		if (!strchr(name, '/'))
		{
			if (group)
			{
				if (strlen(name) + strlen(TAG_FILES_EXTENSION_SEPARATOR) + strlen(group->name) < k_maximum_filename_length)
				{
					char filename[k_maximum_filename_length];

					csnzprintf(filename, sizeof(filename), sizeof(filename), "%s%s%s", name, TAG_FILES_EXTENSION_SEPARATOR, group->name);
					file_reference_set_name(reference, filename);
					success = true;
				}
				else
				{
					error(_error_silent, c_string_resource(0x103e).c_str(), c_string_converter(name).get_wide(), c_string_converter(TAG_FILES_EXTENSION_SEPARATOR).get_wide(), c_string_converter(group->name).get_wide()); // "file name '%s%s%s' is too long"
				}
			}
			else
			{
				file_reference_add_directory(reference, name);
			}
		}
		else
		{
			error(_error_silent, c_string_resource(0x103f).c_str()); // "'/' is not a valid directory separator for tag files."
		}
	}
	else
	{
		success = true;
	}

	return success;
}

bool tag_file_checksum(unsigned long group_tag, char const *name, unsigned long *out_checksum)
{
	bool success = false;

	match_assert(THIS_FILE, 379, out_checksum);

	if (tag_file_exists(group_tag, name))
	{
		c_single_tag_file tag_file;

		tag_file.initialize();
		if (tag_file.open(group_tag, name, false, true, NULL))
		{
			*out_checksum = tag_file.checksum();
			tag_file.close();
			success = true;
		}
		tag_file.dispose();
	}

	return success;
}

/* a name that no other tag has, for a tag that is created while the program runs */
bool tag_file_create_unique_name(unsigned long group_tag, char const *base_name, char *out_tag_name, char *out_path)
{
	bool success;
	tag_group *group;

	match_assert(THIS_FILE, 439, out_tag_name);
	match_assert(THIS_FILE, 440, out_path);
	match_assert(THIS_FILE, 441, out_tag_name!=out_path);

	success = false;
	group = tag_group_get(group_tag);
	if (group)
	{
		system_unique_identifier unique_id;

		system_unique_identifier_get(&unique_id);

		if (base_name)
		{
			csnzprintf(out_tag_name, k_maximum_filename_length, k_maximum_filename_length, "$%s_", tag_name_strip_path(base_name));
		}
		else
		{
			csstrnzcpy(out_tag_name, "$", k_maximum_filename_length);
		}

		for (unsigned long index = 0; index < sizeof(unique_id); index++)
		{
			csnzappendf(out_tag_name, k_maximum_filename_length, k_maximum_filename_length, "%02x", ((byte const *)&unique_id)[index]);
		}

		csnzprintf(out_path, k_maximum_filename_length, k_maximum_filename_length, "%s%s%s%s%s", tag_files_get_root_directory_path(), "\\", out_tag_name, TAG_FILES_EXTENSION_SEPARATOR, group->name);
		success = true;
	}

	return success;
}
#endif // TAG_BUILD

char const *tag_name_strip_path(char const *name)
{
	char const *name_without_path;

	match_assert(THIS_FILE, 570, name);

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

wchar_t const *tag_name_strip_path(wchar_t const *name)
{
	wchar_t const *name_without_path;

	match_assert(THIS_FILE, 584, name);

	name_without_path = wcsrchr(name, L'\\');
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

string_id string_id_number(long index)
{
	string_id result = _string_id_empty_string;
	string_id const table[] =
	{
		_string_id_0, _string_id_1, _string_id_2, _string_id_3, _string_id_4, _string_id_5, _string_id_6, _string_id_7, _string_id_8, _string_id_9,
		_string_id_10, _string_id_11, _string_id_12, _string_id_13, _string_id_14, _string_id_15, _string_id_16, _string_id_17, _string_id_18, _string_id_19,
		_string_id_20, _string_id_21, _string_id_22, _string_id_23, _string_id_24, _string_id_25, _string_id_26, _string_id_27, _string_id_28, _string_id_29,
		_string_id_30, _string_id_31, _string_id_32, _string_id_33, _string_id_34, _string_id_35, _string_id_36, _string_id_37, _string_id_38, _string_id_39,
		_string_id_40, _string_id_41, _string_id_42, _string_id_43, _string_id_44, _string_id_45, _string_id_46, _string_id_47, _string_id_48, _string_id_49,
		_string_id_50, _string_id_51, _string_id_52, _string_id_53, _string_id_54, _string_id_55, _string_id_56, _string_id_57, _string_id_58, _string_id_59,
		_string_id_60, _string_id_61, _string_id_62, _string_id_63, _string_id_64, _string_id_65, _string_id_66, _string_id_67, _string_id_68, _string_id_69,
		_string_id_70, _string_id_71, _string_id_72, _string_id_73, _string_id_74, _string_id_75, _string_id_76, _string_id_77, _string_id_78, _string_id_79,
		_string_id_80, _string_id_81, _string_id_82, _string_id_83, _string_id_84, _string_id_85, _string_id_86, _string_id_87, _string_id_88, _string_id_89,
		_string_id_90, _string_id_91, _string_id_92, _string_id_93, _string_id_94, _string_id_95, _string_id_96, _string_id_97, _string_id_98, _string_id_99,
		_string_id_100
	};

	if (index >= 0 && index < NUMBEROF(table))
	{
		result = table[index];
	}

	return result;
}

#ifdef TAG_BUILD
bool tag_file_read_only(unsigned long group_tag, char const *name)
{
	s_file_reference reference;
	bool success = false;

	if (tag_file_get_file_reference(&reference, group_tag, name) && file_read_only(&reference))
	{
		success = true;
	}

	return success;
}

bool tag_file_set_writeable(unsigned long group_tag, char const *name, bool writeable)
{
	s_file_reference reference;
	bool success = false;

	if (tag_file_get_file_reference(&reference, group_tag, name))
	{
		success = file_set_writeable(&reference, writeable);
	}

	return success;
}

bool tag_file_exists(unsigned long group_tag, char const *name)
{
	s_file_reference reference;
	bool success = false;

	if (tag_file_get_file_reference(&reference, group_tag, name) && file_exists(&reference))
	{
		success = true;
	}

	return success;
}

void tag_file_get_path(unsigned long group_tag, char const *name, char *path)
{
	s_file_reference reference;

	tag_file_get_file_reference(&reference, group_tag, name);
	file_reference_get_name(&reference, FLAG(_name_directory_bit) | FLAG(_name_filename_bit) | FLAG(_name_extension_bit), path);
}

/* Has a read of the current file failed? */
bool tag_file_read_failed(void)
{
	return tag_file_globals.file.read_failed();
}

#endif // TAG_BUILD
