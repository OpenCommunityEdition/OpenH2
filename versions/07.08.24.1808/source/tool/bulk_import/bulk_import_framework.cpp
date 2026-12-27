/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/system_headers.h"
#include "architect/h2alang/h2alang.h"
#include "tag_files/files.h"
#include "tool/bulk_import/bulk_import_framework.h"
#include "tool/string_parser.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE ".\\bulk_import\\bulk_import_framework.cpp"

enum
{
	k_newest_unsupported_jmi_version = 8207
};

/* ---------- code */

/* nobody calls it, the name is ours */
void bulk_import_wait_for_key(void)
{
	wprintf(c_string_resource(3342).c_str());

	char key = getchar();
}

bool bulk_import(wchar_t const *jmi_path, bulk_import_proc import)
{
	bool success = true;
	s_file_reference data_reference;
	char parent_directory[256];
	char file_name[256];
	char full_path[256];
	char tag_name[256];
	char jmi_path_char[260];

	if (!WideCharToMultiByte(CP_UTF8, 0, jmi_path, -1, jmi_path_char, sizeof(jmi_path_char), NULL, NULL))
	{
		match_assert(THIS_FILE, 45, false);
	}

	file_reference_create_from_path(&data_reference, jmi_path_char, false);
	file_reference_get_directory(&data_reference, parent_directory);
	file_reference_get_name(&data_reference, FLAG(_name_filename_bit), file_name);
	csnzprintf(tag_name, sizeof(tag_name), "%s\\%s", parent_directory, file_name);
	csnzprintf(full_path, sizeof(full_path), "data\\%s", jmi_path); // the wide path: a bug of the original
	file_reference_create_from_path(&data_reference, full_path, false);

	c_string_parser string_parser;
	unsigned long data_size;
	wchar_t *text = (wchar_t *)file_read_into_memory(&data_reference, &data_size);

	if (text)
	{
		bool parsed = true;
		long version;

		text[data_size - 1] = 0;
		string_parser.set_text(text);
		parsed = string_parser.get_count("VERSION NUMBER", &version);
		if (parsed)
		{
			if (version > k_newest_unsupported_jmi_version)
			{
				long object_count;

				string_parser.get_count("TOTAL OBJECTS", &object_count);

				wchar_t object_name[256];
				wchar_t object_path[256];
				bool imported = true;

				for (long object_index = 0; object_index < object_count && parsed && imported; object_index++)
				{
					parsed = string_parser.get_string(object_name, NUMBEROF(object_name));
					if (parsed)
					{
						wchar_t parent_directory_wide[256];
						wchar_t callback_result[256];

						if (!MultiByteToWideChar(CP_UTF8, 0, parent_directory, -1, parent_directory_wide, NUMBEROF(parent_directory_wide)))
						{
							match_assert(THIS_FILE, 101, false);
						}

						csstrnzcpy(object_path, parent_directory_wide, NUMBEROF(object_path));
						csstrnzcat(object_path, object_name, NUMBEROF(object_path));
						csmemset(callback_result, 0, sizeof(callback_result));
						wprintf(c_string_resource(3343).c_str(), object_index + 1, object_count, c_string_converter(object_name).get_wide()); // "\n>>> BULK IMPORTING #%i of %i: %s\n"
						imported = import(parent_directory_wide, object_name, callback_result);
						if (callback_result[0])
						{
							wprintf(callback_result);
						}
					}
				}

				if (!imported)
				{
					error(_error_silent, c_string_resource(3344).c_str()); // "### BULK IMPORT ABORTED"
				}
				success = success && imported;
			}
			else
			{
				error(_error_silent, c_string_resource(3345).c_str(), version); // "### ERROR unknown JMI version (%i)"
			}
		}
		match_free(THIS_FILE, 144, text);
		if (!parsed)
		{
			error(_error_silent, c_string_resource(2990).c_str(), c_string_converter(string_parser.get_error()).get_wide()); // "### ERROR %s"
		}
	}

	return success;
}
