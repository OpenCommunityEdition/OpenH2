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
#include "architect/h2alang/h2alang.h"

#include <stdio.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE ".\\import_text.cpp"

#define DATA_DIRECTORY_NAME "\\data\\"
#define TEXT_IDENTIFIER_PREFIX L"[Strings]"

enum
{
	_unicode_byte_order_mark = 0xFEFF,
	_unicode_swapped_byte_order_mark = 0xFFFE
};

enum
{
	k_maximum_text_import_strings = 1024,
	k_maximum_text_import_string_length = 512,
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
static bool import_language_file(long tag_index, e_language language, long expected_string_count, long *string_count, s_file_reference *file);
static bool import_unicode_text(long tag_index, e_language language, long expected_string_count, long *string_count, wchar_t const *text, long text_length);
static unsigned long process_unicode_text(long tag_index, wchar_t *data, long size);
static bool text_import_add_string(e_language language, string_id id, wchar_t const *string);
static void text_import_load_from_tag(s_multilingual_unicode_string_list_group_header const *string_list);
static void text_import_save_to_tag(s_multilingual_unicode_string_list_group_header *string_list);
static void write_unicode_range(FILE *destination, long first_character, long last_character, char const *start_name, char const *end_name);
static void write_unicode_property_ranges(char const *source_name, char const *property_name, FILE *destination);

/* ---------- operators */

inline ENUM_POSTFIX_INCREMENT(e_language)

/* ---------- globals */

static s_data_array *g_text_import_data;

static import_definition import_unicode_strings_definitions[] =
{
	{ "txt", import_unicode_file, NULL, NULL }
};

static wchar_t tag_directory_name[k_maximum_filename_length];

/* ---------- code */

void new_strings(wchar_t **arguments)
{
	s_file_reference directory;

	if (tool_build_paths(arguments[0], NULL, &directory, tag_directory_name, NULL))
	{
		use_import_definitions(import_unicode_strings_definitions, NUMBEROF(import_unicode_strings_definitions), &directory, NULL, false);
	}
}

static bool import_unicode_file(s_file_reference *file, void *user_data)
{
	char path[k_maximum_filename_length + 4];
	char name[k_maximum_filename_length];
	char tag_name[k_maximum_filename_length];
	bool success = true;

	file_reference_get_path(file, path);
	file_reference_get_name(file, FLAG(_name_filename_bit), name);

	g_text_import_data = data_new("text import data", k_maximum_text_import_strings, sizeof(s_text_import_datum), 0, THIS_FILE, 105, g_normal_allocation);
	match_assert(THIS_FILE, 106, g_text_import_data!=NULL);
	data_make_valid(g_text_import_data);

	if (strstr(path, DATA_DIRECTORY_NAME))
	{
		char const *relative_path = strstr(path, DATA_DIRECTORY_NAME) + sizeof("\\data") - 1;
		bool tag_exists = true;
		long tag_index;

		csnzprintf(tag_name, sizeof(tag_name), "%s%s%s", c_string_converter(tag_directory_name).get_utf8(), "\\", name);
		tag_index = tag_load(MULTILINGUAL_UNICODE_STRING_LIST_GROUP_TAG, tag_name, FLAG(_tag_load_for_editing_bit));

		if (tag_index == NONE)
		{
			tag_index = tag_new(MULTILINGUAL_UNICODE_STRING_LIST_GROUP_TAG, tag_name);
			tag_exists = false;
		}

		if (tag_index != NONE)
		{
			e_language language;
			long english_string_count = 0;
			long expected_string_count;
			long number_of_imported_strings;
			bool imported_english = false;

			text_import_load_from_tag((s_multilingual_unicode_string_list_group_header *)tag_get(MULTILINGUAL_UNICODE_STRING_LIST_GROUP_TAG, tag_index));

			for (language = k_first_language; success && language < k_language_count; language++)
			{
				char data_folder_name[128];
				wchar_t const *language_name = get_language_display_name(language);
				char data_file_path[260];
				s_file_reference non_english_file_reference;
				s_file_reference *source_file;

				get_localized_data_directory_name(language, data_folder_name, sizeof(data_folder_name));
				csnzprintf(data_file_path, sizeof(data_file_path), "%s%s", data_folder_name, relative_path);

				switch (language)
				{
				case _language_english:
					source_file = file;
					expected_string_count = NONE;
					success = import_language_file(tag_index, language, expected_string_count, &number_of_imported_strings, source_file);

					if (success)
					{
						english_string_count = number_of_imported_strings;

						if (number_of_imported_strings <= 0)
						{
							error(_error_silent, c_string_resource(3092).c_str());
							success = false;
						}
						else
						{
							imported_english = true;
						}
					}
					break;

				default:
					if (file_reference_create_from_path(&non_english_file_reference, data_file_path, false) && file_exists(&non_english_file_reference))
					{
						source_file = &non_english_file_reference;
						expected_string_count = english_string_count;
						success = import_language_file(tag_index, language, expected_string_count, &number_of_imported_strings, source_file);
					}
					else
					{
						number_of_imported_strings = 0;
					}
					break;
				}

				// the format is not wide, but language_name is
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
			error(_error_silent, c_string_resource(3093).c_str(), c_string_converter(tag_name).get_wide());
			success = false;
		}
	}
	else
	{
		error(_error_silent, c_string_resource(3094).c_str());
		success = false;
	}

	data_dispose(g_text_import_data, THIS_FILE, 240);

	return success;
}

static unsigned long process_unicode_text(long tag_index, wchar_t *data, long size)
{
	match_assert(THIS_FILE, 257, data && (size>0) && !(size&1));

	wchar_t *characters = data;
	long count = size / sizeof(wchar_t);
	bool success = true;

	switch (characters[0])
	{
	case _unicode_byte_order_mark:
		break;

	case _unicode_swapped_byte_order_mark:
	{
		long index;

		for (index = 0; index < count; index++)
		{
			characters[index] = (wchar_t)((characters[index] >> 8) | ((characters[index] << 8) & 0xFF00));
		}
		break;
	}

	default:
		error(_error_silent, c_string_resource(3095).c_str(), c_string_converter(tag_get_name(tag_index)).get_wide());
		success = false;
		count = 0;
		break;
	}

	if (success)
	{
		count = ustrlen(characters) + 1;
	}

	return count * sizeof(wchar_t);
}

static bool import_language_file(long tag_index, e_language language, long expected_string_count, long *string_count, s_file_reference *file)
{
	bool success = false;
	unsigned long data_size;
	wchar_t *text = (wchar_t *)file_read_into_memory(file, &data_size);

	text = (wchar_t *)debug_realloc(text, data_size + 2 * sizeof(wchar_t), 0, THIS_FILE, 300, NULL, NULL, NULL);

	if (text)
	{
		bool is_unicode;

		text[data_size / sizeof(wchar_t)] = '\r';
		text[data_size / sizeof(wchar_t) + 1] = '\0';
		data_size += 2 * sizeof(wchar_t);

		switch (text[0])
		{
		case _unicode_byte_order_mark:
		case _unicode_swapped_byte_order_mark:
			is_unicode = (data_size & 1) ? false : true;
			break;

		default:
			is_unicode = false;
			break;
		}

		if (is_unicode)
		{
			data_size = process_unicode_text(tag_index, text, data_size);
			// the first character is the byte order mark
			success = import_unicode_text(tag_index, language, expected_string_count, string_count, text + 1, data_size / sizeof(wchar_t));
		}
		else
		{
			error(_error_silent, c_string_resource(3096).c_str());
		}

		debug_free(text, THIS_FILE, 336);
	}
	else
	{
		error(_error_silent, c_string_resource(3097).c_str());
	}

	return success;
}

/* reads lines of the form: identifier = "string" */
static bool import_unicode_text(long tag_index, e_language language, long expected_string_count, long *string_count, wchar_t const *text, long text_length)
{
	bool success = true;
	wchar_t const *text_end = text + text_length;
	s_multilingual_unicode_string_list_group_header *string_list = (s_multilingual_unicode_string_list_group_header *)tag_get(MULTILINGUAL_UNICODE_STRING_LIST_GROUP_TAG, tag_index);

	*string_count = 0;

	if (!ustrnicmp(text, TEXT_IDENTIFIER_PREFIX, ustrlen(TEXT_IDENTIFIER_PREFIX)))
	{
		text += ustrlen(TEXT_IDENTIFIER_PREFIX);

		while (uisspace(*text))
		{
			text++;
		}
	}

	while (success)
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
		else
		{
			line_end = ustrchr(text, '\r');

			if (line_end)
			{
				next_line = line_end + 1;
			}
			else
			{
				line_end = ustrchr(text, '\n');

				if (line_end)
				{
					next_line = line_end + 1;
				}
				else
				{
					next_line = NULL;
				}
			}
		}

		if (identifier_end && line_end && equals && quote &&
			identifier_end <= equals && text < equals && equals < quote && quote < line_end)
		{
			wchar_t identifier[k_maximum_text_import_identifier_length];
			char string_id_identifier[k_maximum_text_import_identifier_length];
			wchar_t string[k_maximum_text_import_string_length];
			bool in_string;
			short string_index;
			string_id id;
			long index;

			csmemset(string, 0, sizeof(string));
			in_string = true;
			string_index = (short)*string_count;

			for (index = 0; index < k_maximum_text_import_identifier_length - 1 && text < identifier_end; index++)
			{
				identifier[index] = *text;
				text++;
			}

			identifier[index] = '\0';

			if (index == k_maximum_text_import_identifier_length - 1)
			{
				error(_error_silent, c_string_resource(3098).c_str());
			}

			wchar_string_to_ascii_string(identifier, string_id_identifier, sizeof(string_id_identifier));
			id = string_id_new(string_id_identifier);

			text = quote + 1;

			for (index = 0; in_string && index < k_maximum_text_import_string_length - 1; index++)
			{
				if (text < line_end)
				{
					switch (*text)
					{
					case '"':
						in_string = false;
						break;

					case '\\':
						switch (text[1])
						{
						case 'n':
							string[index] = '\n';
							break;

						case 't':
							string[index] = '\t';
							break;

						case 'v':
							string[index] = '\v';
							break;

						case 'b':
							string[index] = '\b';
							break;

						case 'r':
							string[index] = '\r';
							break;

						case 'f':
							string[index] = '\f';
							break;

						case 'a':
							string[index] = '\a';
							break;

						case '\\':
							string[index] = '\\';
							break;

						case '?':
							string[index] = '?';
							break;

						case '\'':
							string[index] = '\'';
							break;

						case '"':
							string[index] = '"';
							break;

						case ';':
							string[index] = ';';
							break;

						default:
							error(_error_silent, c_string_resource(3099).c_str(), (char)text[1], c_string_converter(string_id_identifier).get_wide());
							string[index] = text[1];
							break;
						}
						text += 2;
						break;

					default:
						string[index] = *text;
						text++;
						break;
					}
				}
				else
				{
					// the original goes on until the string is full
					error(_error_silent, c_string_resource(3100).c_str(), c_string_converter(string_id_identifier).get_wide());
					success = false;
				}
			}

			if (success)
			{
				if (index == k_maximum_text_import_string_length - 1)
				{
					error(_error_silent, c_string_resource(3102).c_str());
				}

				if (expected_string_count == NONE || *string_count < expected_string_count)
				{
					// the other languages keep the english text of this one
					if (language == _language_english || id != _string_id_name)
					{
						string[k_maximum_text_import_string_length - 1] = '\0';

						if (text_import_add_string(language, id, string))
						{
							++*string_count;
						}
					}
				}
				else
				{
					error(_error_silent, c_string_resource(3103).c_str());
					success = false;
				}

				text = next_line;

				if (text && (*text == '\r' || *text == '\n' || *text == '\0'))
				{
					break;
				}
			}
		}
		else
		{
			error(_error_silent, c_string_resource(3104).c_str());
			success = false;
		}
	}

	return success;
}

static bool text_import_add_string(e_language language, string_id id, wchar_t const *string)
{
	c_data_iterator<s_text_import_datum> iterator;
	bool success = false;

	iterator.begin(g_text_import_data);

	while (iterator.next())
	{
		s_text_import_datum *datum = iterator.get_datum();

		if (datum->id == id)
		{
			ustrnzcpy(datum->strings[language], string, k_maximum_text_import_string_length);
			success = true;
			break;
		}
	}

	if (!success)
	{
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

				success = true;
			}
			else
			{
				error(_error_silent, c_string_resource(3107).c_str(), c_string_converter(string_id_get_string_const(id)).get_wide());
			}
		}
		else
		{
			error(_error_silent, c_string_resource(3108).c_str(), c_string_converter(get_language_display_name(language)).get_wide(), c_string_converter(get_language_display_name(_language_english)).get_wide());
		}
	}

	return success;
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

			match_assert(THIS_FILE, 602, block_index!=NONE);

			reference = (s_multilingual_unicode_string_reference *)tag_block_get_element(&string_list->string_references, block_index);
			reference->id = datum->id;
			csmemset(reference->offsets, NONE, sizeof(reference->offsets));

			for (language = k_first_language; language < NUMBEROF(datum->strings); language++)
			{
				if (datum->strings[language][0])
				{
					char utf8string[k_maximum_text_import_string_length];
					long size;
					long offset;
					long new_size;

					wchar_string_to_utf8_string(datum->strings[language], (utf8 *)utf8string, sizeof(utf8string));
					size = strlen(utf8string) + 1;
					offset = string_list->text_data.size;
					new_size = offset + size;

					if (tag_data_resize(&string_list->text_data, new_size))
					{
						char *destination = (char *)tag_data_get_address(&string_list->text_data) + offset;

						csmemcpy(destination, utf8string, size);
						reference->offsets[language] = offset;
					}
					else
					{
						error(_error_silent, c_string_resource(3106).c_str(), c_string_converter(get_language_display_name((e_language)language)).get_wide(), c_string_converter(utf8string).get_wide());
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
		s_multilingual_unicode_string_reference const *reference = (s_multilingual_unicode_string_reference const *)tag_block_get_address(&string_list->string_references) + reference_index;
		long datum_index = datum_new(g_text_import_data);

		if (datum_index != NONE)
		{
			s_text_import_datum *datum = (s_text_import_datum *)datum_get(g_text_import_data, datum_index);
			unsigned long language;

			datum->id = reference->id;

			for (language = k_first_language; language < NUMBEROF(datum->strings); language++)
			{
				// the english strings always come from the file
				if (reference->offsets[language] >= 0 && language != _language_english)
				{
					utf8 const *utf8_string = (utf8 const *)tag_data_get_address(&string_list->text_data) + reference->offsets[language];

					utf8_string_to_wchar_string(utf8_string, datum->strings[language], k_maximum_text_import_string_length);
				}
				else
				{
					datum->strings[language][0] = '\0';
				}
			}
		}
		else
		{
			error(_error_silent, c_string_resource(3105).c_str());
			break;
		}
	}
}

static void write_unicode_range(FILE *destination, long first_character, long last_character, char const *start_name, char const *end_name)
{
	if (first_character > k_maximum_basic_multilingual_plane_character)
	{
		return;
	}

	if (first_character == last_character)
	{
		fprintf(destination, "\t\t{0x%x, 0x%x}, // %s \n", first_character, first_character, start_name);
	}
	else
	{
		fprintf(destination, "\t\t{0x%x, 0x%x}, // %s ... %s\n", first_character, last_character, start_name, end_name);
	}
}

/* writes the ranges of characters with a property, from the lines of UnicodeData.txt */
static void write_unicode_property_ranges(char const *source_name, char const *property_name, FILE *destination)
{
	char buffer[k_maximum_unicode_data_line_length];
	FILE *src = NULL;

	if (fopen_s(&src, source_name, "r") != 0)
	{
		error(_error_silent, c_string_resource(3109).c_str(), c_string_converter(source_name).get_wide());
	}
	else
	{
		char start_name[k_maximum_unicode_data_line_length];
		char end_name[k_maximum_unicode_data_line_length];
		long first_character = NONE;
		long last_character = NONE;
		char *result;

		while (true)
		{
			result = fgets(buffer, sizeof(buffer) - 1, src);

			bool has_property = false;
			long character = NONE;
			char *context = NULL;
			char const *name;

			if (!result)
			{
				has_property = false;
			}
			else
			{
				char const *character_token = strtok_s(result, ";", &context);
				long field_count = sscanf_s(character_token, "%x", &character);
				char const *token;

				name = strtok_s(NULL, ";", &context);
				match_vassert(THIS_FILE, 771, field_count==1, "failed to parse a line of the file");

				for (token = strtok_s(NULL, ";", &context); token; token = strtok_s(NULL, ";", &context))
				{
					if (!strcmp(token, property_name))
					{
						has_property = true;
						break;
					}
				}
			}

			if (result && first_character != NONE && character != last_character + 1)
			{
				write_unicode_range(destination, first_character, last_character, start_name, end_name);
				first_character = NONE;
				last_character = NONE;
			}

			if (first_character != NONE && !has_property)
			{
				write_unicode_range(destination, first_character, last_character, start_name, end_name);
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
				match_halt(THIS_FILE, 822);
			}

			if (!result)
			{
				break;
			}
		}
	}

	if (src)
	{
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
	FILE *dst = NULL;

	if (fopen_s(&dst, destination_name, "w") != 0)
	{
		error(_error_silent, c_string_resource(3110).c_str(), c_string_converter(destination_name).get_wide());
	}
	else
	{
		for (unsigned long property_index = 0; property_index < NUMBEROF(table); property_index++)
		{
			fprintf(dst, "static bool utf32_has_%s_property(utf32 character); %s\n", table[property_index].name, table[property_index].comment);
		}

		for (unsigned long property_index = 0; property_index < NUMBEROF(table); property_index++)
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
	}

	if (dst)
	{
		fclose(dst);
	}
}
