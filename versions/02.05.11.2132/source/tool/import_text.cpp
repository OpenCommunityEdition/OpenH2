/* ---------- headers */

#include "cache/cache_files.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "tag_files/files.h"
#include "tag_files/tag_groups.h"
#include "text/text_group.h"
#include "text/unicode.h"
#include "tool/import_text.h"
#include "tool/tool.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "import_text.cpp"

#define END_OF_STRING "###END-STRING###"

enum
{
	_unicode_byte_order_mark = 0xFEFF,
	_unicode_swapped_byte_order_mark = 0xFFFE
};

/* ---------- prototypes */

static bool import_ascii_file(file_reference *file, void *user_data);
static bool import_unicode_file(file_reference *file, void *user_data);

/* ---------- globals */

static import_definition import_strings_definitions[] =
{
	{ "txt", import_ascii_file, NULL, NULL }
};

static import_definition import_unicode_strings_definitions[] =
{
	{ "txt", import_unicode_file, NULL, NULL }
};

static char tag_directory_name[k_maximum_filename_length];

/* ---------- code */

/* no command of tool calls it: the name and the code are inferred from import_ascii_file and import_unicode_strings */
void import_strings(char **arguments)
{
	file_reference directory;

	if (tool_build_paths(arguments[0], NULL, &directory, tag_directory_name, NULL))
	{
		use_import_definitions(import_strings_definitions, NUMBEROF(import_strings_definitions), &directory, NULL);
	}
}

void import_unicode_strings(char **arguments)
{
	file_reference directory;

	if (tool_build_paths(arguments[0], NULL, &directory, tag_directory_name, NULL))
	{
		use_import_definitions(import_unicode_strings_definitions, NUMBEROF(import_unicode_strings_definitions), &directory, NULL);
	}
}

static bool import_ascii_file(file_reference *file, void *user_data)
{
	bool success = false;
	char tag_name[k_maximum_filename_length];
	unsigned long size;
	char *text = (char *)file_read_into_memory(file, &size);

	text = (char *)debug_realloc(text, size + 2, 0, THIS_FILE, 98, NULL, NULL, NULL);

	if (text)
	{
		text[size] = '\r';
		text[size + 1] = '\0';
		size += 2;

		long tag_index;

		{
			char name[k_maximum_filename_length] = "";

			file_reference_get_name(file, FLAG(_name_filename_bit), name);
			_snprintf(tag_name, k_maximum_filename_length - 1, "%s%s%s", tag_directory_name, "\\", name);
		}

		tag_index = tag_new(STRING_LISTS_GROUP_TAG, tag_name);

		if (tag_index != NONE)
		{
			string_list_group_header *string_list = (string_list_group_header *)tag_get(STRING_LISTS_GROUP_TAG, tag_index);
			bool in_string = false;
			char *string = NULL;
			unsigned long index;

			for (index = 0; index < size; index++)
			{
				if (!in_string)
				{
					if (string)
					{
						string_list_add_string(string_list, string);
					}

					string = &text[index];
					in_string = true;
				}

				if (text[index] == '\r' ||
					text[index] == '\n' ||
					!strncmp(&text[index], END_OF_STRING, strlen(END_OF_STRING)))
				{
					if (!strncmp(&text[index], END_OF_STRING, strlen(END_OF_STRING)) ||
						!strncmp(&text[index], "\r\n" END_OF_STRING, strlen("\r\n" END_OF_STRING)) ||
						!strncmp(&text[index], "\r" END_OF_STRING, strlen("\r" END_OF_STRING)) ||
						!strncmp(&text[index], "\n" END_OF_STRING, strlen("\n" END_OF_STRING)))
					{
						text[index] = '\0';

						if (index < size)
						{
							while (text[index + 1] == '\r' || text[index + 1] == '\n')
							{
								index++;
							}

							index += strlen(END_OF_STRING) + 1;

							while (text[index + 1] == '\r' || text[index + 1] == '\n')
							{
								index++;
							}
						}

						in_string = false;
					}
				}
			}

			printf("#%d ascii/multibyte strings\n", string_list->string_references.count);
			tag_save(tag_index);
			tag_unload(tag_index);
			success = true;
		}

		debug_free(text, THIS_FILE, 165);
	}
	else
	{
		error(_error_silent, "### ERROR failed to load '%s' into memory", tag_name);
	}

	return success;
}

static bool import_unicode_file(file_reference *file, void *user_data)
{
	bool success = false;
	char tag_name[k_maximum_filename_length];
	unsigned long size;
	wchar_t *text = (wchar_t *)file_read_into_memory(file, &size);

	text = (wchar_t *)debug_realloc(text, size + 2 * sizeof(wchar_t), 0, THIS_FILE, 185, NULL, NULL, NULL);

	if (text)
	{
		text[size / sizeof(wchar_t)] = '\r';
		text[size / sizeof(wchar_t) + 1] = '\0';
		size += 2 * sizeof(wchar_t);

		char name[k_maximum_filename_length] = "";
		bool is_unicode = false;

		file_reference_get_name(file, FLAG(_name_filename_bit), name);
		_snprintf(tag_name, k_maximum_filename_length - 1, "%s%s%s", tag_directory_name, "\\", name);

		switch (text[0])
		{
			case _unicode_byte_order_mark:
			case _unicode_swapped_byte_order_mark:
				is_unicode = size % sizeof(wchar_t) == 0;
				break;
		}

		if (is_unicode)
		{
			long tag_index;

			import_unicode(text, size);
			tag_index = tag_new(UNICODE_STRING_LISTS_GROUP_TAG, tag_name);

			if (tag_index != NONE)
			{
				unicode_string_list_group_header *string_list = (unicode_string_list_group_header *)tag_get(UNICODE_STRING_LISTS_GROUP_TAG, tag_index);
				wchar_t *string = NULL;
				bool in_string = false;
				long length = size / sizeof(wchar_t);
				long index;

				// the first character is the byte order mark
				for (index = 1; index < length; index++)
				{
					if (!in_string)
					{
						if (string)
						{
							unicode_string_list_add_string(string_list, string);
						}

						string = &text[index];
						in_string = true;
					}

					if (text[index] == '\r' ||
						text[index] == '\n' ||
						!ustrncmp(&text[index], L"###END-STRING###", ustrlen(L"###END-STRING###")))
					{
						if (!ustrncmp(&text[index], L"###END-STRING###", ustrlen(L"###END-STRING###")) ||
							!ustrncmp(&text[index], L"\r\n###END-STRING###", ustrlen(L"\r\n###END-STRING###")) ||
							!ustrncmp(&text[index], L"\r###END-STRING###", ustrlen(L"\r###END-STRING###")) ||
							!ustrncmp(&text[index], L"\n###END-STRING###", ustrlen(L"\n###END-STRING###")))
						{
							text[index] = '\0';

							if (index < length)
							{
								while (text[index + 1] == '\r' || text[index + 1] == '\n')
								{
									index++;
								}

								index += ustrlen(L"###END-STRING###") + 1;

								while (text[index + 1] == '\r' || text[index + 1] == '\n')
								{
									index++;
								}
							}

							in_string = false;
						}
					}
				}

				printf("#%d unicode strings\n", string_list->string_references.count);
				tag_save(tag_index);
				tag_unload(tag_index);
				success = true;
			}
		}
		else
		{
			error(_error_silent, "### ERROR the text specified is not 16-bit unicode text");
		}

		debug_free(text, THIS_FILE, 269);
	}
	else
	{
		error(_error_silent, "### ERROR failed to load '%s' into memory", tag_name);
	}

	return success;
}
