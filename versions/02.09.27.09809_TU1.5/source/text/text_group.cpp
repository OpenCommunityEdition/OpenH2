/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cache/cache_files_windows.h"
#include "cache/physical_memory_map.h"
#ifdef OPENH2_NATIVE
/* port: abort map loading on an incomplete language pack. */
#include "cache/cache_file_reads.h"
#include <stdexcept>
#endif
#include "game/game_globals.h"
#include "scenario/scenario.h"
#include "tag_files/string_ids.h"
#include "text/text_group.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\text\\text_group.cpp"

enum
{
	k_missing_string_buffer_count = 16,
	k_missing_string_buffer_size = 64
};

/* ---------- prototypes */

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

/* ---------- code */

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

bool c_language_pack::unload_data()
{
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

	return true;
}

#ifdef OPENH2_NATIVE
/* port: transfers use cache pages and the level allocator uses physical pages. */
static bool language_pack_transfer_valid(long offset, long size, long *remaining)
{
	if (size <= 0 || size > *remaining)
		return false;
	long allocation = physical_memory_round_up_allocation_size(size);
	if (allocation > *remaining || !cache_file_read_fits(cache_files_get_header(), offset, size, allocation))
		return false;
	*remaining -= allocation;
	return true;
}
#endif

bool c_language_pack::load_data()
{
#ifdef OPENH2_NATIVE
	/* port: only a fresh map calls load_data. Discard serialized runtime state
	   and publish both allocations together after the last reference checks out. */
	cache_files_enable_write_range(this, sizeof(*this));
	m_data_loaded = false;
	m_string_references = NULL;
	m_string_data = NULL;
	if (!m_num_of_strings && !m_string_data_size)
		return true;

	long remaining = physical_memory_get_remaining() & ~k_physical_memory_page_mask;
	if (remaining <= 0 || m_num_of_strings <= 0 || m_num_of_strings > remaining / (long)sizeof(s_string_reference))
		throw std::runtime_error("Invalid language pack count");
	long references_size = m_num_of_strings * sizeof(s_string_reference);
	if (!language_pack_transfer_valid(m_string_reference_cache_offset, references_size, &remaining) ||
		!language_pack_transfer_valid(m_string_data_cache_offset, m_string_data_size, &remaining))
		throw std::runtime_error("Invalid language pack storage");

	s_string_reference *references = NULL;
	utf8 *strings = NULL;
	try
	{
		references = (s_string_reference *)_physical_memory_malloc(_memory_stage_level_initialize, "string references", references_size, 0, THIS_FILE, 603);
		if (!references || !cache_file_blocking_read(NONE, m_string_reference_cache_offset, cache_file_round_up_read_size(references_size), references))
			throw std::runtime_error("Failed to read string references");

		strings = (utf8 *)_physical_memory_malloc(_memory_stage_level_initialize, "string data", m_string_data_size, 0, THIS_FILE, 618);
		if (!strings || !cache_file_blocking_read(NONE, m_string_data_cache_offset, cache_file_round_up_read_size(m_string_data_size), strings))
			throw std::runtime_error("Failed to read string data");

		if (strings[m_string_data_size - 1].character)
			throw std::runtime_error("Unterminated language pack");
		for (long index = 0; index < m_num_of_strings; index++)
		{
			if (references[index].offset < 0 || references[index].offset >= m_string_data_size)
				throw std::runtime_error("Invalid language pack reference");
		}
	}
	catch (...)
	{
		if (strings)
			physical_memory_free(strings);
		if (references)
			physical_memory_free(references);
		throw;
	}
	m_string_references = references;
	m_string_data = strings;
#else
	cache_files_enable_write_range(&m_string_references, sizeof(m_string_references));
	m_string_references = (s_string_reference *)_physical_memory_malloc(_memory_stage_level_initialize, "string references", m_num_of_strings * sizeof(s_string_reference), 0, THIS_FILE, 603);
	match_assert(THIS_FILE, 604, m_string_references != NULL);
	cache_file_blocking_read(NONE, m_string_reference_cache_offset, cache_file_round_up_read_size(m_num_of_strings * sizeof(s_string_reference)), m_string_references);

	cache_files_enable_write_range(&m_string_data, sizeof(m_string_data));
	m_string_data = (utf8 *)_physical_memory_malloc(_memory_stage_level_initialize, "string data", m_string_data_size, 0, THIS_FILE, 618);
	match_assert(THIS_FILE, 619, m_string_data != NULL);
	cache_file_blocking_read(NONE, m_string_data_cache_offset, cache_file_round_up_read_size(m_string_data_size), m_string_data);

#endif
	m_data_loaded = true;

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
