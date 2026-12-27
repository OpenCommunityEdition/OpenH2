/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/allocation.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "interface/user_interface_text.h"
#include "main/console.h"
#include "memory/data.h"
#include "tag_files/files.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "text/text_group.h"
#include "text/unicode.h"
#include "tool/import_text.h"
#include "tool/tool.h"

#include <stdio.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE ".\\import_text.cpp"

#define DATA_DIRECTORY_NAME "data"
#define TEXT_IDENTIFIER_PREFIX L"[Strings]"

enum
{
	_unicode_byte_order_mark = 0xFEFF,
	_unicode_swapped_byte_order_mark = 0xFFFE
};

enum
{
	k_maximum_text_import_strings = 1024,
	k_maximum_text_import_string_length = 256,
	k_maximum_text_import_identifier_length = 128,
	k_maximum_unicode_data_line_length = 2048,
	k_maximum_basic_multilingual_plane_character = 0xFFFF
};

/* ---------- structures */

struct s_text_import_datum : s_datum_header
{
	string_id id;
	wchar_t strings[k_language_count][k_maximum_text_import_string_length];
};

struct s_unicode_property
{
	char const *comment;
	char const *name;
};

/* ---------- prototypes */

static bool import_unicode_file(s_file_reference *file, void *user_data);
static bool import_language_file(s_file_reference *file, long tag_index, e_language language, long expected_string_count, long *string_count);
static bool import_unicode_text(long tag_index, e_language language, long expected_string_count, long *string_count, wchar_t const *text);
static unsigned long process_unicode_text(wchar_t *data, long size, long tag_index);
static bool text_import_add_string(e_language language, string_id id, wchar_t const *string);
static void text_import_load_from_tag(s_multilingual_unicode_string_list_group_header const *string_list);
static void text_import_save_to_tag(s_multilingual_unicode_string_list_group_header *string_list);
void write_unicode_property_ranges(char const *source_name, char const *property_name, FILE *destination);

/* ---------- globals */

static s_data_array *g_text_import_data;

static import_definition import_unicode_strings_definitions[] =
{
	{ "txt", import_unicode_file, NULL, NULL }
};

static char tag_directory_name[k_maximum_filename_length];

/* ---------- code */

void new_strings(char **arguments)
{
	s_file_reference directory;

	if (tool_build_paths(arguments[0], NULL, &directory, tag_directory_name, NULL))
	{
		use_import_definitions(import_unicode_strings_definitions, NUMBEROF(import_unicode_strings_definitions), &directory, NULL, false);
	}
}

static bool import_unicode_file(s_file_reference *file, void *user_data)
{
	bool success = true;
	char path[k_maximum_filename_length + 4];
	char name[k_maximum_filename_length];

	file_reference_get_name(file, FLAG(_name_directory_bit) | FLAG(_name_filename_bit) | FLAG(_name_extension_bit), path);
	file_reference_get_name(file, FLAG(_name_filename_bit), name);

	g_text_import_data = data_new("text import data", k_maximum_text_import_strings, sizeof(s_text_import_datum), 0, THIS_FILE, 104, g_normal_allocation);
	match_assert(THIS_FILE, 105, g_text_import_data!=NULL);
	data_make_valid(g_text_import_data);

	if (!strncmp(path, DATA_DIRECTORY_NAME, strlen(DATA_DIRECTORY_NAME)))
	{
		char const *relative_path = &path[strlen(DATA_DIRECTORY_NAME)];
		char tag_name[k_maximum_filename_length];
		long tag_index;

		csnzprintf(tag_name, sizeof(tag_name), "%s%s%s", tag_directory_name, "\\", name);
		tag_index = tag_load(MULTILINGUAL_UNICODE_STRING_LIST_GROUP_TAG, tag_name, FLAG(_tag_load_for_editing_bit));
		if (tag_index == NONE)
		{
			tag_index = tag_new(MULTILINGUAL_UNICODE_STRING_LIST_GROUP_TAG, tag_name);
		}

		if (tag_index != NONE)
		{
			long english_string_count = 0;
			bool imported_english = false;
			long language;

			text_import_load_from_tag((s_multilingual_unicode_string_list_group_header *)tag_get(MULTILINGUAL_UNICODE_STRING_LIST_GROUP_TAG, tag_index));

			for (language = k_first_language; success && language < k_language_count; language++)
			{
				char const *language_name = get_language_display_name((e_language)language);
				char data_folder_name[128];
				char data_file_path[260];
				long number_of_imported_strings;

				get_localized_data_directory_name((e_language)language, data_folder_name, sizeof(data_folder_name));
				csnzprintf(data_file_path, sizeof(data_file_path), "%s%s", data_folder_name, relative_path);

				if (language != _language_english)
				{
					s_file_reference non_english_file_reference;

					if (file_reference_create_from_path(&non_english_file_reference, data_file_path, false) && file_exists(&non_english_file_reference))
					{
						success = import_language_file(&non_english_file_reference, tag_index, (e_language)language, english_string_count, &number_of_imported_strings);
					}
					else
					{
						number_of_imported_strings = 0;
					}
				}
				else
				{
					success = import_language_file(file, tag_index, _language_english, NONE, &number_of_imported_strings);
					if (success)
					{
						english_string_count = number_of_imported_strings;
						if (number_of_imported_strings <= 0)
						{
							error(_error_silent, "### english source file did not have any strings!");
							success = false;
						}
						else
						{
							imported_english = true;
						}
					}
				}

				if (success)
				{
					console_printf("imported %d %s strings", number_of_imported_strings, language_name);
				}
				else
				{
					console_printf("### failed to import %s language strings", language_name);
				}
			}

			if (imported_english)
			{
				text_import_save_to_tag((s_multilingual_unicode_string_list_group_header *)tag_get(MULTILINGUAL_UNICODE_STRING_LIST_GROUP_TAG, tag_index));
				tag_save(tag_index);
			}

			tag_unload(tag_index);
		}
		else
		{
			error(_error_silent, "failed to create unicode string list tag '%s'", tag_name);
			success = false;
		}
	}
	else
	{
		error(_error_silent, "### cannot import text files that aren't located somewhere in the 'data' directory tree");
		success = false;
	}

	data_dispose(g_text_import_data, THIS_FILE, 236);

	return success;
}

static unsigned long process_unicode_text(wchar_t *data, long size, long tag_index)
{
	bool success = true;
	long count;

	match_assert(THIS_FILE, 253, data && (size>0) && !(size&1));

	count = size / sizeof(wchar_t);

	switch (data[0])
	{
		case _unicode_byte_order_mark:
			break;

		case _unicode_swapped_byte_order_mark:
		{
			long index;

			for (index = 0; index < count; index++)
			{
				data[index] = (wchar_t)((data[index] >> 8) | (data[index] << 8));
			}
			break;
		}

		default:
			error(_error_silent, "failed to import %s, missing identifier character", tag_get_name(tag_index));
			success = false;
			break;
	}

	count = success ? ustrlen(data) + 1 : 0;

	return count * sizeof(wchar_t);
}

static bool import_language_file(s_file_reference *file, long tag_index, e_language language, long expected_string_count, long *string_count)
{
	bool success = false;
	unsigned long data_size;
	wchar_t *text = (wchar_t *)file_read_into_memory(file, &data_size);

	text = (wchar_t *)debug_realloc(text, data_size + 2 * sizeof(wchar_t), 0, THIS_FILE, 296, NULL, NULL, NULL);

	if (text)
	{
		bool is_unicode = false;

		text[data_size / sizeof(wchar_t)] = '\r';
		text[data_size / sizeof(wchar_t) + 1] = '\0';
		data_size += 2 * sizeof(wchar_t);

		switch (text[0])
		{
			case _unicode_byte_order_mark:
			case _unicode_swapped_byte_order_mark:
				is_unicode = data_size % sizeof(wchar_t) == 0;
				break;
		}

		if (is_unicode)
		{
			data_size = process_unicode_text(text, data_size, tag_index);
			// the first character is the byte order mark
			success = import_unicode_text(tag_index, language, expected_string_count, string_count, text + 1);
		}
		else
		{
			error(_error_silent, "### ERROR the text specified is not 16-bit unicode text");
		}

		debug_free(text, THIS_FILE, 332);
	}
	else
	{
		error(_error_silent, "### ERROR failed to load source text file into memory");
	}

	return success;
}

/* reads lines of the form: identifier = "string" */
static bool import_unicode_text(long tag_index, e_language language, long expected_string_count, long *string_count, wchar_t const *text)
{
	bool success = true;

	tag_get(MULTILINGUAL_UNICODE_STRING_LIST_GROUP_TAG, tag_index);
	*string_count = 0;

	if (!ustrnicmp(text, TEXT_IDENTIFIER_PREFIX, ustrlen(TEXT_IDENTIFIER_PREFIX)))
	{
		text += ustrlen(TEXT_IDENTIFIER_PREFIX);
		while (uisspace(*text))
		{
			text++;
		}
	}

	do
	{
		wchar_t const *identifier_end = ustrpbrk(text, L"= \t");
		wchar_t const *equals = ustrchr(text, '=');
		wchar_t const *quote = ustrchr(text, '"');
		wchar_t const *line_end = ustrstr(text, L"\r\n");
		wchar_t const *next_line;

		if (line_end)
		{
			next_line = line_end + 2;
		}
		else if ((line_end = ustrchr(text, '\r')) != NULL)
		{
			next_line = line_end + 1;
		}
		else
		{
			line_end = ustrchr(text, '\n');
			next_line = line_end ? line_end + 1 : NULL;
		}

		if (!(identifier_end && line_end && equals && quote &&
			identifier_end <= equals && text < equals && equals < quote && quote < line_end))
		{
			error(_error_silent, "malformed string entry");
			success = false;
			break;
		}

		wchar_t identifier[k_maximum_text_import_identifier_length];
		char string_id_identifier[k_maximum_text_import_identifier_length];
		wchar_t string[k_maximum_text_import_string_length];
		bool in_string = true;
		string_id id;
		long i;

		for (i = 0; i < k_maximum_text_import_identifier_length - 1 && text < identifier_end; i++)
		{
			identifier[i] = *text++;
		}
		identifier[i] = '\0';

		if (i == k_maximum_text_import_identifier_length - 1)
		{
			error(_error_silent, "###WARNING string identifier truncated");
		}

		wchar_string_to_ascii_string(identifier, string_id_identifier, sizeof(string_id_identifier));
		id = string_id_new(string_id_identifier);

		text = quote + 1;
		for (i = 0; in_string && i < k_maximum_text_import_string_length - 1; i++)
		{
			if (text < line_end)
			{
				switch (*text)
				{
				case '\\':
					switch (text[1])
					{
					case 'n':
						string[i] = '\n';
						break;

					case 't':
						string[i] = '\t';
						break;

					case 'v':
						string[i] = '\v';
						break;

					case 'b':
						string[i] = '\b';
						break;

					case 'r':
						string[i] = '\r';
						break;

					case 'f':
						string[i] = '\f';
						break;

					case 'a':
						string[i] = '\a';
						break;

					case '\\':
						string[i] = '\\';
						break;

					case '?':
						string[i] = '?';
						break;

					case '\'':
						string[i] = '\'';
						break;

					case '"':
						string[i] = '"';
						break;

					case ';':
						string[i] = ';';
						break;

					default:
						error(_error_silent, "###WARNING unknown escape character ('\\%c') : string_id= '%s'", (char)text[1], string_id_identifier);
						string[i] = text[1];
						break;
					}
					text += 2;
					break;

				case '"':
					in_string = false;
					break;

				default:
					string[i] = *text++;
					break;
				}
			}
			else
			{
				error(_error_silent, "unterminated string entry (string_id= '%s')", string_id_identifier);
				success = false;
				/* the original goes on until the string is full */
			}
		}

		if (!success)
		{
			break;
		}

		match_assert(THIS_FILE, 472, i>0);
		string[i - 1] = '\0';

		success = wchar_parse_private_use_characters(string);
		if (!success)
		{
			error(_error_silent, "failed to import %s, bad private character in string_id '%s'", tag_get_name(tag_index), string_id_identifier);
			break;
		}

		if (i == k_maximum_text_import_string_length - 1)
		{
			error(_error_silent, "###WARNING imported unicode text string truncated - string was too long!");
		}

		if (expected_string_count == NONE || *string_count < expected_string_count)
		{
			if (text_import_add_string(language, id, string))
			{
				++*string_count;
			}
		}
		else
		{
			error(_error_silent, "### more than the expected number of localized strings found");
			success = false;
		}

		text = next_line;
		if (text && (*text == '\r' || *text == '\n' || *text == '\0'))
		{
			break;
		}
	}
	while (success);

	return success;
}

static bool text_import_add_string(e_language language, string_id id, wchar_t const *string)
{
	c_data_iterator<s_text_import_datum> iterator;

	iterator.begin(g_text_import_data);
	while (iterator.next())
	{
		if (iterator.get_datum()->id == id)
		{
			ustrnzcpy(iterator.get_datum()->strings[language], string, k_maximum_text_import_string_length);
			return true;
		}
	}

	if (language == _language_english)
	{
		long datum_index = datum_new(g_text_import_data);

		if (datum_index != NONE)
		{
			s_text_import_datum *datum = (s_text_import_datum *)datum_get(g_text_import_data, datum_index);
			unsigned long language_index;

			datum->id = id;

			for (language_index = k_first_language; language_index < NUMBEROF(datum->strings); language_index++)
			{
				if (language_index == language)
				{
					ustrnzcpy(datum->strings[language_index], string, k_maximum_text_import_string_length);
				}
				else
				{
					datum->strings[language_index][0] = '\0';
				}
			}

			return true;
		}
		else
		{
			error(_error_silent, "unable to add string for string id '%s'", string_id_get_string_const(id));
		}
	}
	else
	{
		error(_error_silent, "###WARNING tried to add string_id in %s text file which had no %s language counterpart",
			get_language_display_name(language), get_language_display_name(_language_english));
	}

	return false;
}

static void text_import_save_to_tag(s_multilingual_unicode_string_list_group_header *string_list)
{
	c_data_iterator<s_text_import_datum> iterator;

	tag_block_delete_all_elements(&string_list->string_references);
	tag_data_resize(&string_list->text_data, 0);

	iterator.begin(g_text_import_data);
	while (iterator.next())
	{
		s_text_import_datum const *datum = iterator.get_datum();

		if (datum->strings[_language_english][0])
		{
			long block_index = tag_block_add_element(&string_list->string_references);
			s_multilingual_unicode_string_reference *reference;
			unsigned long language;

			match_assert(THIS_FILE, 587, block_index!=NONE);

			reference = (s_multilingual_unicode_string_reference *)tag_block_get_element(&string_list->string_references, block_index);
			reference->id = datum->id;
			memset(reference->offsets, NONE, sizeof(reference->offsets));

			for (language = k_first_language; language < NUMBEROF(datum->strings); language++)
			{
				if (datum->strings[language][0])
				{
					char utf8string[k_maximum_text_import_string_length];
					long offset;
					long size;

					wchar_string_to_utf8_string(datum->strings[language], (utf8 *)utf8string, sizeof(utf8string));
					size = strlen(utf8string) + 1;
					offset = string_list->text_data.size;

					if (tag_data_resize(&string_list->text_data, offset + size))
					{
						memcpy((char *)string_list->text_data.address + offset, utf8string, size);
						reference->offsets[language] = offset;
					}
					else
					{
						error(_error_silent, "failed to add %s string '%s', unable to resize tag data!", get_language_display_name((e_language)language), utf8string);
					}
				}
			}
		}
	}
}

static void text_import_load_from_tag(s_multilingual_unicode_string_list_group_header const *string_list)
{
	long reference_index;

	data_delete_all(g_text_import_data);

	for (reference_index = 0; reference_index < string_list->string_references.count; reference_index++)
	{
		s_multilingual_unicode_string_reference const *reference = &((s_multilingual_unicode_string_reference const *)string_list->string_references.address)[reference_index];
		long datum_index = datum_new(g_text_import_data);
		s_text_import_datum *datum;
		unsigned long language;

		if (datum_index == NONE)
		{
			error(_error_silent, "too many strings in string list tag - unable to save contents for updating!");
			break;
		}

		datum = (s_text_import_datum *)datum_get(g_text_import_data, datum_index);
		datum->id = reference->id;

		for (language = k_first_language; language < NUMBEROF(datum->strings); language++)
		{
			// the english strings always come from the file
			if (reference->offsets[language] >= 0 && language != _language_english)
			{
				utf8_string_to_wchar_string((utf8 const *)string_list->text_data.address + reference->offsets[language], datum->strings[language], k_maximum_text_import_string_length);
			}
			else
			{
				datum->strings[language][0] = '\0';
			}
		}
	}
}

/* writes the ranges of characters with a property, from the lines of UnicodeData.txt */
void write_unicode_property_ranges(char const *source_name, char const *property_name, FILE *destination)
{
	FILE *src = fopen(source_name, "r");

	if (!src)
	{
		error(_error_silent, "failed to open src (%s)", source_name);
	}
	else
	{
		char buffer[k_maximum_unicode_data_line_length];
		char start_name[k_maximum_unicode_data_line_length];
		char end_name[k_maximum_unicode_data_line_length];
		long first_character = NONE;
		long last_character = NONE;
		char *result;

		do
		{
			result = fgets(buffer, sizeof(buffer) - 1, src);

			bool has_property = false;
			long character = NONE;
			char const *name;

			if (!result)
			{
				has_property = false;
			}
			else
			{
				char const *token = strtok_debug(result, ";");
				long field_count = sscanf(token, "%x", &character);

				name = strtok_debug(NULL, ";");
				match_vassert(THIS_FILE, 755, field_count==1, "failed to parse a line of the file");

				while ((token = strtok_debug(NULL, ";")) != NULL)
				{
					if (!strcmp_debug(token, property_name))
					{
						has_property = true;
						break;
					}
				}

				if (first_character != NONE && character != last_character + 1)
				{
					if (first_character <= k_maximum_basic_multilingual_plane_character)
					{
						if (first_character == last_character)
						{
							fprintf(destination, "\t\t{0x%x, 0x%x}, // %s \n", first_character, first_character, start_name);
						}
						else
						{
							fprintf(destination, "\t\t{0x%x, 0x%x}, // %s ... %s\n", first_character, last_character, start_name, end_name);
						}
					}

					first_character = NONE;
					last_character = NONE;
				}
			}

			if (first_character != NONE && !has_property)
			{
				if (first_character <= k_maximum_basic_multilingual_plane_character)
				{
					if (first_character == last_character)
					{
						fprintf(destination, "\t\t{0x%x, 0x%x}, // %s \n", first_character, first_character, start_name);
					}
					else
					{
						fprintf(destination, "\t\t{0x%x, 0x%x}, // %s ... %s\n", first_character, last_character, start_name, end_name);
					}
				}

				first_character = NONE;
				last_character = NONE;
			}
			else if (first_character != NONE && has_property)
			{
				last_character = character;
				csstrnzcpy(end_name, name, sizeof(end_name));
			}
			else if (has_property && first_character == NONE)
			{
				first_character = character;
				csstrnzcpy(start_name, name, sizeof(start_name));
				last_character = character;
				csstrnzcpy(end_name, name, sizeof(end_name));
			}
			else if (!has_property && first_character == NONE)
			{
			}
			else
			{
				match_halt(THIS_FILE, 806);
			}
		}
		while (result);

		fclose(src);
	}
}

void unicodedata(char **arguments)
{
	s_unicode_property table[] =
	{
		{ "// Lu Letter, Uppercase", "Lu" },
		{ "// Ll Letter, Lowercase", "Ll" },
		{ "// Lt Letter, Titlecase", "Lt" },
		{ "// Lm Letter, Modifier", "Lm" },
		{ "// Lo Letter, Other", "Lo" },
		{ "// Nl Number, Letter", "Nl" },
		{ "// Mn Mark, Non-Spacing", "Mn" },
		{ "// Mc Mark, Spacing-Combining", "Mc" },
		{ "// Nd Number, Decimal", "Nd" },
		{ "// Pc Punctuation, Connector", "Pc" },
		{ "// Me Mark, Enclosing", "Me" },
		{ "// No Number, Other", "No" },
		{ "// Pd Punctuation, Dash", "Pd" },
		{ "// Ps Punctuation, Open", "Ps" },
		{ "// Pe Punctuation, Close", "Pe" },
		{ "// Pi Punctuation, Initial quote (may behave like Ps or Pe depending on usage)", "Pi" },
		{ "// Pf Punctuation, Final quote (may behave like Ps or Pe depending on usage)", "Pf" },
		{ "// Po Punctuation, Other", "Po" },
		{ "// Sm Symbol, Math", "Sm" },
		{ "// Sc Symbol, Currency", "Sc" },
		{ "// Sk Symbol, Modifier", "Sk" },
		{ "// So Symbol, Other", "So" },
		{ "// Zs Separator, Space", "Zs" },
		{ "// Zl Separator, Line", "Zl" },
		{ "// Zp Separator, Paragraph", "Zp" },
		{ "// Cc Other, Control", "Cc" },
		{ "// Cf Other, Format", "Cf" },
		{ "// Cs Other, Surrogate", "Cs" },
		{ "// Co Other, Private Use", "Co" },
		{ "// Cn Other, Not Assigned (no characters in the file have this property)", "Cn" }
	};
	char const *source_name = arguments[0];
	char const *destination_name = arguments[1];
	FILE *dst = fopen(destination_name, "w");

	if (!dst)
	{
		error(_error_silent, "failed to open dst (%s)", destination_name);
	}
	else
	{
		unsigned long property_index;

		for (property_index = 0; property_index < NUMBEROF(table); property_index++)
		{
			fprintf(dst, "static bool utf32_has_%s_property(utf32 character); %s\n", table[property_index].name, table[property_index].comment);
		}

		for (property_index = 0; property_index < NUMBEROF(table); property_index++)
		{
			fprintf(dst, "%s\n", table[property_index].comment);
			fprintf(dst, "static bool utf32_has_%s_property(\n", table[property_index].name);
			fprintf(dst, "\tutf32 character)\n");
			fprintf(dst, "{\n");
			fprintf(dst, "\ts_utf32_range table[]=\n");
			fprintf(dst, "\t{\n");
			write_unicode_property_ranges(source_name, table[property_index].name, dst);
			fprintf(dst, "\t};\n");
			fprintf(dst, "\n");
			fprintf(dst, "\treturn utf32_in_list(character, table, NUMBEROF(table));\n");
			fprintf(dst, "}\n");
			fprintf(dst, "\n");
		}

		fclose(dst);
	}
}
