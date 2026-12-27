/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "cseries/system_headers.h"
#include "architect/h2alang/h2alang.h"
#include "shell/shell.h"
#include "tag_files/tag_import_definitions.h"

#include <stdio.h>
#include <time.h>

#include "zlib/zlib.h"

/* ---------- constants */

#define THIS_FILE "..\\tag_files\\tag_import_definitions.cpp"

enum
{
	MILLISECONDS_PER_SECOND = 1000,
	SECONDS_PER_MINUTE = 60,
	MINUTES_PER_HOUR = 60,
	MILLISECONDS_PER_MINUTE = MILLISECONDS_PER_SECOND * SECONDS_PER_MINUTE,
	MILLISECONDS_PER_HOUR = MILLISECONDS_PER_MINUTE * MINUTES_PER_HOUR
};

/* ---------- definitions */

TAG_DATA_DEFINITION(tag_import_file_zipped_data_definition, FLAG(_tag_data_never_streamed_bit) | FLAG(_tag_data_not_in_cache_file_bit), 0, MAXIMUM_TAG_IMPORT_FILE_ZIPPED_DATA_SIZE_IN_BYTES, NULL, NULL);

TAG_BLOCK_NAMED(tag_import_file_block, "import file", MAXIMUM_FILES_PER_TAG_IMPORT_INFO, sizeof(struct tag_import_file), NULL, NULL, NULL)
{
	{ _field_long_string, "path*" },
	{ _field_string, "modification date*" },
	FIELD_SKIP(8),
	FIELD_PAD(88),
	{ _field_long_integer, "checksum*:crc32" },
	{ _field_long_integer, "size*:bytes" },
	{ _field_data, "zipped data*", &tag_import_file_zipped_data_definition },
	FIELD_PAD(128),
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK_NAMED(global_tag_import_info_block, "import info", 1, sizeof(struct tag_import_info), NULL, NULL, NULL)
{
	{ _field_long_integer, "build*" },
	{ _field_long_string, "version*" },
	{ _field_string, "import date*" },
	{ _field_string, "culprit*" },
	FIELD_PAD(96),
	{ _field_string, "import time*" },
	FIELD_PAD(4),
	{ _field_block, "files*", &tag_import_file_block },
	FIELD_PAD(128),
	FIELD_TERMINATOR
};

/* ---------- globals */

static char const *day_names[] =
{
	"Sun",
	"Mon",
	"Tue",
	"Wed",
	"Thu",
	"Fri",
	"Sat"
};

/* SYSTEMTIME counts the months from 1 */
static char const *month_names[] =
{
	"",
	"Jan",
	"Feb",
	"Mar",
	"Apr",
	"May",
	"Jun",
	"Jul",
	"Aug",
	"Sep",
	"Oct",
	"Nov",
	"Dec"
};

/* ---------- code */

bool tag_import_check_previous_version(tag_block const *import_info_block)
{
	bool success = true;

	match_assert(THIS_FILE, 90, import_info_block);

	if (import_info_block->count > 0)
	{
		long build = BUILD_NUMBER;
		tag_import_info const *import_info = TAG_BLOCK_GET_ELEMENT(import_info_block, 0, tag_import_info);

		if (import_info->build != NONE && build != NONE && build < import_info->build)
		{
			error(_error_silent, c_string_resource(0x10a6).c_str(), build, import_info->build); // "### ERROR importing with older tool version %d (was %d)"
			success = false;
		}
	}

	return success;
}

bool tag_import_begin(tag_block *import_info_block)
{
	bool success = true;
	long build = BUILD_NUMBER;

	match_assert(THIS_FILE, 123, import_info_block);

	tag_block_delete_all_elements(import_info_block);

	if (tag_block_resize(import_info_block, 1))
	{
		tag_import_info *import_info = TAG_BLOCK_GET_ELEMENT(import_info_block, 0, tag_import_info);
		time_t time_value;
		char date_string[26];

		if (time(&time_value))
		{
			ctime_s(date_string, sizeof(date_string), &time_value);
		}

		if (date_string)
		{
			char *newline = NULL;

			csstrnzcpy(import_info->import_date, date_string, sizeof(import_info->import_date));
			newline = strchr(import_info->import_date, '\n');

			if (newline)
			{
				*newline = '\0';
			}
		}
		else
		{
			error(_error_silent, c_string_resource(0x10a7).c_str()); // "### ERROR failed to add import info - time/ctime() failed (the year is before 1970?)"
			success = false;
		}

		import_info->build = build;
		csstrnzcpy(import_info->version, shell_get_version(), sizeof(import_info->version));
		system_get_user_name(import_info->culprit, sizeof(import_info->culprit));
		import_info->import_start_milliseconds = system_milliseconds();
	}
	else
	{
		error(_error_silent, c_string_resource(0x10a8).c_str()); // "### ERROR failed to add import info - tag_block_resize() failed"
		success = false;
	}

	return success;
}

bool tag_import_add_file(tag_block *import_info_block, s_file_reference *file)
{
	bool success = true;

	match_assert(THIS_FILE, 189, import_info_block);
	match_assert(THIS_FILE, 190, file);

	if (file_exists(file))
	{
		tag_import_info *import_info = TAG_BLOCK_GET_ELEMENT(import_info_block, 0, tag_import_info);
		long file_index = tag_block_add_element(&import_info->files);

		if (file_index != NONE)
		{
			unsigned long file_size = 0;
			void *buffer = file_read_into_memory(file, &file_size);

			if (buffer)
			{
				tag_import_file *import_file = TAG_BLOCK_GET_ELEMENT(&import_info->files, file_index, tag_import_file);

				if (tag_data_resize(&import_file->zipped_data, file_size))
				{
					uLongf zipped_size = file_size;

					int result = compress2((Bytef *)tag_data_get_address(&import_file->zipped_data), &zipped_size, (Bytef const *)buffer, file_size, Z_BEST_COMPRESSION);

					if (result == Z_OK)
					{
						if (tag_data_resize(&import_file->zipped_data, zipped_size))
						{
							s_file_last_modification_date modification_date;
							SYSTEMTIME system_time;

							if (file_get_last_modification_date(file, &modification_date) && FileTimeToSystemTime((FILETIME *)&modification_date, &system_time))
							{
								char path[TAG_IMPORT_LONG_STRING_LENGTH];

								file_reference_get_path(file, path);
								csstrnzcpy(import_file->path, path, sizeof(import_file->path));
								import_file->size = file_size;
								import_file->checksum = crc32(crc32(0, NULL, 0), (Bytef const *)buffer, file_size);
								import_file->file_date = modification_date;
								csnzprintf(import_file->modification_date, sizeof(import_file->modification_date), sizeof(import_file->modification_date), "%s %s %02d %04d %02d:%02d:%02d", day_names[system_time.wDayOfWeek], month_names[system_time.wMonth], system_time.wDay, system_time.wYear, system_time.wHour, system_time.wMinute, system_time.wSecond);
							}
							else
							{
								error(_error_silent, c_string_resource(0x10a9).c_str()); // "### ERROR failed to add import info - file_get_last_modification_date() failed"
								success = false;
							}
						}
						else
						{
							error(_error_silent, c_string_resource(0x10aa).c_str()); // "### ERROR failed to add import info - tag_data_resize() failed"
							success = false;
						}
					}
					else
					{
						error(_error_silent, c_string_resource(0x10ab).c_str()); // "### ERROR failed to add import info - compress2() failed"
						success = false;
					}
				}
				else
				{
					error(_error_silent, c_string_resource(0x10aa).c_str()); // "### ERROR failed to add import info - tag_data_resize() failed"
					success = false;
				}

				match_free(THIS_FILE, 289, buffer);
			}
			else
			{
				error(_error_silent, c_string_resource(0x10ac).c_str()); // "### ERROR failed to add import info - file_read_into_memory() failed"
				success = false;
			}
		}
		else
		{
			error(_error_silent, c_string_resource(0x10ad).c_str()); // "### ERROR failed to add import info - tag_block_add_element() failed"
			success = false;
		}
	}
	else
	{
		error(_error_silent, c_string_resource(0x10ae).c_str()); // "### ERROR failed to add import info - file_reference_create_from_path() failed (maybe file doesn't exist?)"
		success = false;
	}

	return success;
}

void tag_import_end(tag_block *import_info_block)
{
	tag_import_info *import_info = TAG_BLOCK_GET_ELEMENT(import_info_block, 0, tag_import_info);
	long milliseconds = system_milliseconds() - import_info->import_start_milliseconds;
	long seconds = milliseconds / MILLISECONDS_PER_SECOND;
	long minutes = milliseconds / MILLISECONDS_PER_MINUTE;
	long hours = milliseconds / MILLISECONDS_PER_HOUR;

	milliseconds -= seconds * MILLISECONDS_PER_SECOND;
	seconds -= minutes * SECONDS_PER_MINUTE;
	minutes -= hours * MINUTES_PER_HOUR;

	if (hours > 0)
	{
		csnzprintf(import_info->import_time, sizeof(import_info->import_time), sizeof(import_info->import_time), "%d hour%s %d min%s %d.%01d secs", hours, hours > 1 ? "s" : "", minutes, minutes > 1 ? "s" : "", seconds, (milliseconds + 50) / 100);
	}
	else if (minutes > 0)
	{
		csnzprintf(import_info->import_time, sizeof(import_info->import_time), sizeof(import_info->import_time), "%d min%s %d.%01d secs", minutes, minutes > 1 ? "s" : "", seconds, (milliseconds + 50) / 100);
	}
	else
	{
		csnzprintf(import_info->import_time, sizeof(import_info->import_time), sizeof(import_info->import_time), "%d.%01d secs", seconds, (milliseconds + 50) / 100);
	}

	import_info->import_start_milliseconds = 0;
}

long tag_import_build_checksum(tag_import_info const *import_info)
{
	long length;
	long checksum = 0;

	match_vassert(THIS_FILE, 382, import_info, "import_info_block");

	length = strlen(import_info->import_date);

	for (long index = 0; index < length; index += sizeof(long))
	{
		long block_value[2];

		strncpy_s((char *)block_value, sizeof(block_value), &import_info->import_date[index], sizeof(long));
		checksum ^= block_value[0];
	}

	return checksum;
}

bool tag_import_extract_to_file(tag_block const *import_info_block, long file_index, s_file_reference *file)
{
	bool success = true;

	match_assert(THIS_FILE, 403, import_info_block);
	match_assert(THIS_FILE, 404, file);

	if (file_exists(file))
	{
		tag_import_info const *import_info = TAG_BLOCK_GET_ELEMENT(import_info_block, 0, tag_import_info);
		tag_import_file const *import_file = TAG_BLOCK_GET_ELEMENT(&import_info->files, file_index, tag_import_file);
		uLongf buffer_size = import_file->size;
		void *buffer = match_malloc(THIS_FILE, 411, import_file->size);
		int result;

		match_malloc_assert(THIS_FILE, 414, buffer);

		result = uncompress((Bytef *)buffer, &buffer_size, (Bytef const *)tag_data_get_address(&import_file->zipped_data), import_file->zipped_data.size);
		match_assert(THIS_FILE, 422, result==Z_OK);

		success = file_write(file, buffer_size, buffer);
		match_assert(THIS_FILE, 426, success);

		match_free(THIS_FILE, 428, buffer);
	}
	else
	{
		success = false;
	}

	return success;
}
