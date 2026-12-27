/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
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

bool bulk_import(char const *jmi_path, bulk_import_proc import)
{
	bool success = true;
	s_file_reference data_reference;
	char parent_directory[256];
	char file_name[256];
	char tag_name[256];
	char full_path[256];
	unsigned long data_size;
	char *text;

	file_reference_create_from_path(&data_reference, jmi_path, false);
	file_reference_get_name(&data_reference, FLAG(_name_directory_bit), parent_directory);
	file_reference_get_name(&data_reference, FLAG(_name_filename_bit), file_name);
	csnzprintf(tag_name, sizeof(tag_name), "%s\\%s", parent_directory, file_name);
	csnzprintf(full_path, sizeof(full_path), "data\\%s", jmi_path);
	file_reference_create_from_path(&data_reference, full_path, false);

	c_string_parser string_parser;

	text = (char *)file_read_into_memory(&data_reference, &data_size);
	if (text)
	{
		long version;
		bool parsed;

		text[data_size - 1] = '\0';
		string_parser.set_text(text);
		parsed = string_parser.get_count("VERSION NUMBER", &version);
		if (parsed)
		{
			if (version > k_newest_unsupported_jmi_version)
			{
				long object_count;

				string_parser.get_count("TOTAL OBJECTS", &object_count);
				for (long object_index = 0; object_index < object_count && parsed && success; object_index++)
				{
					char object_name[256];

					parsed = string_parser.get_string(object_name, sizeof(object_name));
					if (parsed)
					{
						char object_path[256];
						char callback_result[256];

						csstrnzcpy(object_path, parent_directory, sizeof(object_path));
						csstrnzcat(object_path, object_name, sizeof(object_path));
						csmemset(callback_result, 0, sizeof(callback_result));
						printf("\n>>> BULK IMPORTING #%i of %i: %s\n", object_index + 1, object_count, object_name);
						success = import(parent_directory, object_name, callback_result);
						if (callback_result[0])
						{
							printf(callback_result);
						}
					}
				}
				if (!success)
				{
					error(_error_silent, "### BULK IMPORT ABORTED");
				}
				if (success)
				{
					success = true;
				}
				else
				{
					success = false;
				}
			}
			else
			{
				error(_error_silent, "### ERROR unknown JMI version (%i)", version);
			}
		}
		match_free(THIS_FILE, 133, text);
		if (!parsed)
		{
			error(_error_silent, "### ERROR %s", string_parser.error);
		}
	}

	return success;
}
