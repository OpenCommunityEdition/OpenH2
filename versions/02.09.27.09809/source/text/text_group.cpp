/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cache/cache_files_windows.h"
#include "cache/physical_memory_map.h"
#include "game/game_globals.h"
#include "scenario/scenario.h"
#include "tag_files/string_ids.h"
#include "text/text_group.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\text\\text_group.cpp"

enum
{
	k_missing_string_buffer_count = 16,
	k_missing_string_buffer_size = 64
};

#ifdef TAG_BUILD
enum
{
	k_maximum_multilingual_unicode_strings_per_string_list = 9216,
	k_normal_text_count = 256
};
#endif

/* ---------- macros */

/* the characters of the files have the order of this machine */
#define UNICODE_FILE_CHARACTER(character) (character)

/* ---------- prototypes */

#ifdef TAG_BUILD
static utf8 const *string_list_get_string_utf8(long tag_index, string_id string, e_language language);
#endif
static utf8 const *string_id_string_missing(string_id id);

/* ---------- globals */

s_format_table g_printf_format_table[] =
{
	{ L"c", _format_type_wide_char },
	{ L"C", _format_type_char },
	{ L"d", _format_type_long },
	{ L"i", _format_type_long },
	{ L"o", _format_type_long },
	{ L"u", _format_type_long },
	{ L"x", _format_type_long },
	{ L"X", _format_type_long },
	{ L"e", _format_type_double },
	{ L"E", _format_type_double },
	{ L"f", _format_type_double },
	{ L"g", _format_type_double },
	{ L"G", _format_type_double },
	{ L"s", _format_type_wide_string },
	{ L"S", _format_type_string },
	{ L"I64d", _format_type_int64 },
	{ L"hd", _format_type_short },
	{ L"ld", _format_type_long },
	{ L"lu", _format_type_long },
	{ L"hs", _format_type_string },
	{ L"hS", _format_type_string },
	{ L"hc", _format_type_char },
	{ L"hC", _format_type_char },
	{ L"lc", _format_type_wide_char },
	{ L"lC", _format_type_wide_char },
	{ L"ls", _format_type_wide_string },
	{ L"lS", _format_type_wide_string },
	{ L"ws", _format_type_wide_string },
	{ L"wc", _format_type_char },
	{ NULL, _format_type_invalid }
};

#ifdef TAG_BUILD

TAG_BLOCK(multilingual_unicode_string_reference_block, k_maximum_multilingual_unicode_strings_per_string_list, sizeof(s_multilingual_unicode_string_reference), NULL, NULL, NULL)
{
	{ _field_string_id, "string id" },
	{ _field_long_integer, "english offset" },
	{ _field_long_integer, "japanese offset" },
	{ _field_long_integer, "german offset" },
	{ _field_long_integer, "french offset" },
	{ _field_long_integer, "spanish offset" },
	{ _field_long_integer, "italian offset" },
	{ _field_long_integer, "korean offset" },
	{ _field_long_integer, "chinese offset" },
	{ _field_long_integer, "portuguese offset" },
	FIELD_TERMINATOR
};

static TAG_DATA_DEFINITION(utf8_string_data, 2, 0, k_maximum_multilingual_unicode_strings_per_string_list * k_normal_text_count * 4, NULL, NULL);

TAG_REFERENCE_DEFINITION(global_multilingual_unicode_string_list_reference, MULTILINGUAL_UNICODE_STRING_LIST_GROUP_TAG);

TAG_GROUP(multilingual_unicode_string_list, MULTILINGUAL_UNICODE_STRING_LIST_GROUP_TAG, 2, sizeof(s_multilingual_unicode_string_list_group_header), FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL)
{
	{ _field_block, "string references", &multilingual_unicode_string_reference_block },
	{ _field_data, "string data utf8", &utf8_string_data },
	FIELD_PAD(36),
	FIELD_TERMINATOR
};

#endif

/* ---------- code */

#ifdef TAG_BUILD

void byteswap_unicode_data(void *block_element, wchar_t *string, long size)
{
	match_assert(THIS_FILE, 37, string && !(size&1));

	for (long character_index = size / sizeof(wchar_t) - 1; character_index >= 0; character_index--)
	{
		string[character_index] = UNICODE_FILE_CHARACTER(string[character_index]);
	}
}

bool multilingual_unicode_string_list_test_string(long tag_index, string_id string)
{
	bool valid = false;

	if (tag_index != NONE)
	{
		s_multilingual_unicode_string_list_group_header const *header = (s_multilingual_unicode_string_list_group_header const *)tag_get(MULTILINGUAL_UNICODE_STRING_LIST_GROUP_TAG, tag_index);
		long reference_count = header->string_references.count;

		for (long reference_index = 0; reference_index < reference_count; reference_index++)
		{
			s_multilingual_unicode_string_reference const *reference = (s_multilingual_unicode_string_reference const *)header->string_references.address + reference_index;

			if (reference->id == string)
			{
				valid = true;
				break;
			}
		}
	}

	return valid;
}

long string_list_get_count(long tag_index)
{
	long count = 0;

	if (tag_index != NONE)
	{
		s_multilingual_unicode_string_list_group_header const *header = (s_multilingual_unicode_string_list_group_header const *)tag_get(MULTILINGUAL_UNICODE_STRING_LIST_GROUP_TAG, tag_index);

		count = header->string_references.count;
	}

	return count;
}

static utf8 const *string_list_get_string_utf8(long tag_index, string_id string, e_language language)
{
	utf8 const *utf8_text = NULL;

	if (tag_index != NONE)
	{
		s_multilingual_unicode_string_list_group_header const *header = (s_multilingual_unicode_string_list_group_header const *)tag_get(MULTILINGUAL_UNICODE_STRING_LIST_GROUP_TAG, tag_index);
		long reference_count = header->string_references.count;

		for (long reference_index = 0; reference_index < reference_count; reference_index++)
		{
			s_multilingual_unicode_string_reference const *reference = (s_multilingual_unicode_string_reference const *)header->string_references.address + reference_index;

			if (reference->id == string)
			{
				long offset = reference->offsets[language];

				/* what is not translated appears in english */
				if (offset < 0 && language != _language_english)
				{
					offset = reference->offsets[_language_english];
				}

				if (offset >= 0 && offset < header->text_data.size)
				{
					utf8_text = (utf8 const *)header->text_data.address + offset;
				}

				break;
			}
		}
	}

	if (!utf8_text)
	{
		utf8_text = string_id_string_missing(string);
	}

	return utf8_text;
}

void string_list_get_normal_string_by_language(long tag_index, string_id string, e_language language, c_static_wchar_string<256> *buffer)
{
	wchar_t utf16_text[256];
	utf8 const *utf8_text;

	match_assert(THIS_FILE, 178, buffer!=NULL);

	utf8_text = string_list_get_string_utf8(tag_index, string, language);
	utf8_string_to_wchar_string(utf8_text, utf16_text, NUMBEROF(utf16_text));
	buffer->set(utf16_text);
}

void string_list_get_string_by_language(long tag_index, string_id string, e_language language, wchar_t *buffer, long buffer_count)
{
	utf8 const *utf8_text = string_list_get_string_utf8(tag_index, string, language);

	utf8_string_to_wchar_string(utf8_text, buffer, buffer_count);
}

void string_list_get_normal_string(long tag_index, string_id string, c_static_wchar_string<256> *buffer)
{
	e_language language = get_current_language();

	string_list_get_normal_string_by_language(tag_index, string, language, buffer);
}

void string_list_get_string(long tag_index, string_id string, wchar_t *buffer, long buffer_count)
{
	e_language language = get_current_language();

	string_list_get_string_by_language(tag_index, string, language, buffer, buffer_count);
}

#else

bool multilingual_unicode_string_list_test_string(long tag_index, string_id string)
{
	bool valid = false;

	if (tag_index != NONE)
	{
		e_language language = get_current_language();
		s_multilingual_unicode_string_list_group_header const *header = (s_multilingual_unicode_string_list_group_header const *)tag_get(MULTILINGUAL_UNICODE_STRING_LIST_GROUP_TAG, tag_index);
		long start_index = header->language_pack_offsets[language].start_index;
		long count = header->language_pack_offsets[language].string_count;

		valid = scenario_get_game_globals()->language_packs[language].multilingual_unicode_string_list_test_string(string, start_index, count);
	}

	return valid;
}

void string_list_get_normal_string(long tag_index, string_id string, c_static_wchar_string<256> *buffer)
{
	if (tag_index != NONE)
	{
		e_language language = get_current_language();
		s_multilingual_unicode_string_list_group_header const *header = (s_multilingual_unicode_string_list_group_header const *)tag_get(MULTILINGUAL_UNICODE_STRING_LIST_GROUP_TAG, tag_index);
		long start_index = header->language_pack_offsets[language].start_index;
		long count = header->language_pack_offsets[language].string_count;

		scenario_get_game_globals()->language_packs[language].string_list_get_normal_string(string, buffer, start_index, count);
	}
}

void string_list_get_string(long tag_index, string_id string, wchar_t *buffer, long buffer_count)
{
	if (tag_index != NONE)
	{
		e_language language = get_current_language();
		s_multilingual_unicode_string_list_group_header const *header = (s_multilingual_unicode_string_list_group_header const *)tag_get(MULTILINGUAL_UNICODE_STRING_LIST_GROUP_TAG, tag_index);
		long start_index = header->language_pack_offsets[language].start_index;
		long count = header->language_pack_offsets[language].string_count;

		scenario_get_game_globals()->language_packs[language].string_list_get_string(string, buffer, buffer_count, start_index, count);
	}
}

/* an original bug: these two ignore the language, so every language gets the string of the current one */
void string_list_get_normal_string_by_language(long tag_index, string_id string, e_language language, c_static_wchar_string<256> *buffer)
{
	string_list_get_normal_string(tag_index, string, buffer);
}

void string_list_get_string_by_language(long tag_index, string_id string, e_language language, wchar_t *buffer, long buffer_count)
{
	string_list_get_string(tag_index, string, buffer, buffer_count);
}

long string_list_get_count(long tag_index)
{
	if (tag_index != NONE)
	{
		s_multilingual_unicode_string_list_group_header const *header = (s_multilingual_unicode_string_list_group_header const *)tag_get(MULTILINGUAL_UNICODE_STRING_LIST_GROUP_TAG, tag_index);

		return header->language_pack_offsets[get_current_language()].string_count;
	}

	return 0;
}

#endif

e_format_type find_format_type(s_format_table const *table, wchar_t const *string)
{
	e_format_type result = _format_type_invalid;

	for (long index = 0; table[index].string != NULL; index++)
	{
		wchar_t const *table_string = table[index].string;
		long length = ustrlen(table_string);

		if (ustrncmp(string, table_string, length) == 0)
		{
			result = table[index].type;
			break;
		}
	}

	return result;
}

wchar_t const *wchar_printf_string_find_next_format(wchar_t const *string, e_format_type *out_type)
{
	wchar_t const *current_string = string;

	*out_type = _format_type_invalid;

	while (*current_string != L'\0')
	{
		if (*current_string == L'%' && current_string[1] != L'%')
		{
			break;
		}
		else if (*current_string == L'%' && current_string[1] == L'%')
		{
			current_string += 2;
		}
		else
		{
			current_string++;
		}
	}

	if (*current_string != L'%')
	{
		/* no more formats */
	}
	else
	{
		current_string++;

		bool scanning_flags = true;

		while (scanning_flags)
		{
			switch (*current_string)
			{
			case L' ':
			case L'+':
			case L'-':
			case L'0':
				current_string++;
				break;
			default:
				scanning_flags = false;
				break;
			}
		}

		bool scanning_width = true;

		while (scanning_width)
		{
			if (*current_string >= L'0' && *current_string <= L'9')
			{
				current_string++;
			}
			else
			{
				scanning_width = false;
			}
		}

		if (*current_string == L'.')
		{
			current_string++;

			bool scanning_precision = true;

			while (scanning_precision)
			{
				if (*current_string >= L'0' && *current_string <= L'9')
				{
					current_string++;
				}
				else
				{
					scanning_precision = false;
				}
			}
		}

		*out_type = find_format_type(g_printf_format_table, current_string);
	}

	return current_string;
}

c_language_pack::c_language_pack()
{
	m_string_references = NULL;
	m_string_data = NULL;
	m_num_of_strings = 0;
	m_string_data_size = 0;
	m_string_reference_cache_offset = 0;
	m_string_data_cache_offset = 0;
	m_data_loaded = false;
}

/* The strings of a tag are in the tag itself: a language pack is something of a cache file. */
bool c_language_pack::unload_data()
{
#ifndef TAG_BUILD
	if (m_data_loaded)
	{
		cache_files_enable_write_range(&m_string_references, sizeof(m_string_references));
		cache_files_enable_write_range(&m_string_data, sizeof(m_string_data));
		cache_files_enable_write_range(&m_data_loaded, sizeof(m_data_loaded));

		physical_memory_free(m_string_references);
		physical_memory_free(m_string_data);

		m_string_references = NULL;
		m_string_data = NULL;
		m_data_loaded = false;
	}
#endif

	return true;
}

bool c_language_pack::load_data()
{
#ifndef TAG_BUILD
	cache_files_enable_write_range(&m_string_references, sizeof(m_string_references));
	m_string_references = (s_string_reference *)_physical_memory_malloc(_memory_stage_level_initialize, "string references", m_num_of_strings * sizeof(s_string_reference), 0, THIS_FILE, 603);
	match_assert(THIS_FILE, 604, m_string_references != NULL);
	cache_file_blocking_read(NONE, m_string_reference_cache_offset, cache_file_round_up_read_size(m_num_of_strings * sizeof(s_string_reference)), m_string_references);

	cache_files_enable_write_range(&m_string_data, sizeof(m_string_data));
	m_string_data = (utf8 *)_physical_memory_malloc(_memory_stage_level_initialize, "string data", m_string_data_size, 0, THIS_FILE, 618);
	match_assert(THIS_FILE, 619, m_string_data != NULL);
	cache_file_blocking_read(NONE, m_string_data_cache_offset, cache_file_round_up_read_size(m_string_data_size), m_string_data);

	m_data_loaded = true;
#endif

	return true;
}

utf8 const *c_language_pack::get_string_utf8(string_id string, long start_index, long count)
{
	bool found = false;
	utf8 const *utf8_text = NULL;

	for (long si = start_index; si < start_index + count; si++)
	{
		if (IN_RANGE(si, 0, m_num_of_strings - 1))
		{
			if (m_string_references[si].id == string)
			{
				utf8_text = &m_string_data[m_string_references[si].offset];
				found = true;
				break;
			}
		}
	}

	if (!found)
	{
		utf8_text = string_id_string_missing(string);
	}

	return utf8_text;
}

static utf8 const *string_id_string_missing(string_id id)
{
	char const *result = "";

#ifdef DEBUG
	static char missing_string_buffers[k_missing_string_buffer_count][k_missing_string_buffer_size];
	static unsigned long missing_string_buffer_index;

	switch (id)
	{
	case _string_id_invalid:
		result = "<invalid string id>";
		break;
	case _string_id_empty_string:
		result = "";
		break;
	default:
		{
			char const *string = string_id_get_string_const(id);

			csnzprintf(missing_string_buffers[missing_string_buffer_index], sizeof(missing_string_buffers[missing_string_buffer_index]), "_string_id_%hs", string);
			result = missing_string_buffers[missing_string_buffer_index];
			missing_string_buffer_index = (missing_string_buffer_index + 1) % NUMBEROF(missing_string_buffers);
		}
		break;
	}
#endif

	return (utf8 const *)result;
}

bool c_language_pack::multilingual_unicode_string_list_test_string(string_id string, long start_index, long count)
{
	bool found = false;

	if (m_data_loaded)
	{
		for (long si = start_index; si < start_index + count; si++)
		{
			if (IN_RANGE(si, 0, m_num_of_strings - 1))
			{
				if (m_string_references[si].id == string)
				{
					found = true;
					break;
				}
			}
		}
	}

	return found;
}

void c_language_pack::string_list_get_string(string_id string, wchar_t *buffer, long buffer_count, long start_index, long count)
{
	if (m_data_loaded)
	{
		match_assert(THIS_FILE, 684, buffer);

		utf8 const *utf8_text = get_string_utf8(string, start_index, count);

		utf8_string_to_wchar_string(utf8_text, buffer, buffer_count);
	}
}

void c_language_pack::string_list_get_normal_string(string_id string, c_static_wchar_string<256> *buffer, long start_index, long count)
{
	if (m_data_loaded)
	{
		match_assert(THIS_FILE, 694, buffer);

		wchar_t utf16_text[256];
		utf8 const *utf8_text = get_string_utf8(string, start_index, count);

		utf8_string_to_wchar_string(utf8_text, utf16_text, NUMBEROF(utf16_text));
		buffer->set(utf16_text);
	}
}
