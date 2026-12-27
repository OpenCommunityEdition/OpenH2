#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "cache/cache_file_memory_globals.h"
#include "memory/data.h"
#include "game/game_globals.h"
#include "scenario/scenario.h"
#include "tag_files/string_ids.h"
#include "text/text_group.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\text\\text_group.cpp"

enum
{
	k_missing_string_buffer_count = 16,
	k_missing_string_buffer_size = 64
};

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
	bool scanning_flags;
	bool scanning_width;
	bool scanning_precision;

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
		goto finished;
	}

	current_string++;

	scanning_flags = true;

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

	scanning_width = true;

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

		scanning_precision = true;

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

finished:

	return current_string;
}

void *cache_pointers_get(long index);
long cache_pointers_store(void *pointer);
void *shell_get_game_engine(void);

struct s_language_game_engine
{
#define LANGUAGE_ENGINE_SLOT(n) virtual void unknown_##n() = 0
#define LANGUAGE_ENGINE_SLOTS(n) \
	LANGUAGE_ENGINE_SLOT(n##0); LANGUAGE_ENGINE_SLOT(n##1); LANGUAGE_ENGINE_SLOT(n##2); LANGUAGE_ENGINE_SLOT(n##3); LANGUAGE_ENGINE_SLOT(n##4); \
	LANGUAGE_ENGINE_SLOT(n##5); LANGUAGE_ENGINE_SLOT(n##6); LANGUAGE_ENGINE_SLOT(n##7); LANGUAGE_ENGINE_SLOT(n##8); LANGUAGE_ENGINE_SLOT(n##9)
	LANGUAGE_ENGINE_SLOTS(0);
	LANGUAGE_ENGINE_SLOTS(1);
	LANGUAGE_ENGINE_SLOTS(2);
	LANGUAGE_ENGINE_SLOTS(3);
	LANGUAGE_ENGINE_SLOTS(4);
	LANGUAGE_ENGINE_SLOT(50);
	LANGUAGE_ENGINE_SLOT(51);
	LANGUAGE_ENGINE_SLOT(52);
	LANGUAGE_ENGINE_SLOT(53);
	LANGUAGE_ENGINE_SLOT(54);
	virtual bool wants_string_ids() = 0;
	virtual void register_string_id(long tag_index, string_id id, char const *tag_name, char const *string_name) = 0;
	virtual bool get_string(long tag_index, string_id string, wchar_t *buffer, size_t buffer_count) = 0;
#undef LANGUAGE_ENGINE_SLOTS
#undef LANGUAGE_ENGINE_SLOT
};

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

void string_list_get_normal_string(long tag_index, string_id string, c_static_wchar_string<512> *buffer)
{
	if (tag_index != NONE)
	{
		s_language_game_engine *engine = static_cast<s_language_game_engine *>(shell_get_game_engine());
		wchar_t text[512];
		if (engine && engine->get_string(tag_index, string, text, NUMBEROF(text)))
		{
			buffer->set(text);
			return;
		}

		e_language language = get_current_language();
		s_multilingual_unicode_string_list_group_header const *header = (s_multilingual_unicode_string_list_group_header const *)tag_get(MULTILINGUAL_UNICODE_STRING_LIST_GROUP_TAG, tag_index);
		long start_index = header->language_pack_offsets[language].start_index;
		long count = header->language_pack_offsets[language].string_count;

		scenario_get_game_globals()->language_packs[language].string_list_get_normal_string(string, buffer, start_index, count);
	}
}

void string_list_get_string(long tag_index, string_id string, wchar_t *buffer, size_t buffer_count)
{
	if (tag_index != NONE)
	{
		s_language_game_engine *engine = static_cast<s_language_game_engine *>(shell_get_game_engine());
		if (engine && engine->get_string(tag_index, string, buffer, buffer_count))
			return;

		e_language language = get_current_language();
		s_multilingual_unicode_string_list_group_header const *header = (s_multilingual_unicode_string_list_group_header const *)tag_get(MULTILINGUAL_UNICODE_STRING_LIST_GROUP_TAG, tag_index);
		long start_index = header->language_pack_offsets[language].start_index;
		long count = header->language_pack_offsets[language].string_count;

		scenario_get_game_globals()->language_packs[language].string_list_get_string(string, buffer, buffer_count, start_index, count);
	}
}

/* an original bug: these two ignore the language, so every language gets the string of the current one */
void string_list_get_normal_string_by_language(long tag_index, string_id string, e_language language, c_static_wchar_string<512> *buffer)
{
	string_list_get_normal_string(tag_index, string, buffer);
}

void string_list_get_string_by_language(long tag_index, string_id string, e_language language, wchar_t *buffer, size_t buffer_count)
{
	string_list_get_string(tag_index, string, buffer, buffer_count);
}

utf8 const *string_id_string_missing(string_id id)
{
	char const *result = "";

	static char missing_string_buffers[k_missing_string_buffer_count][k_missing_string_buffer_size];
	static long missing_string_buffer_index;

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

			csnzprintf(missing_string_buffers[missing_string_buffer_index], sizeof(missing_string_buffers[missing_string_buffer_index]), sizeof(missing_string_buffers[missing_string_buffer_index]), "_string_id_%hs", string);
			result = missing_string_buffers[missing_string_buffer_index];
			missing_string_buffer_index = (missing_string_buffer_index + 1) % NUMBEROF(missing_string_buffers);
		}
		break;
	}

	return (utf8 const *)result;
}

bool c_language_pack::unload_data()
{
	void *references = m_string_references.index ? cache_pointers_get(m_string_references.index) : NULL;
	if (references)
	{
		debug_free(references, THIS_FILE, 609);
		m_string_references.index = 0;
	}

	void *data = m_string_data.index ? cache_pointers_get(m_string_data.index) : NULL;
	if (data)
	{
		debug_free(data, THIS_FILE, 615);
		m_string_data.index = 0;
	}

	m_data_loaded = false;
	return true;
}

utf8 const *c_language_pack::get_string_utf8(string_id string, long start_index, long count)
{
	bool found = false;
	utf8 const *utf8_text = NULL;
	s_string_reference const *references = m_string_references.index == 0 ? NULL : (s_string_reference const *)cache_pointers_get(m_string_references.index);
	utf8 const *data = m_string_data.index == 0 ? NULL : (utf8 const *)cache_pointers_get(m_string_data.index);

	for (long si = start_index; si < start_index + count; si++)
	{
		if (IN_RANGE(si, 0, m_num_of_strings - 1))
		{
			if (references[si].id == string)
			{
				utf8_text = &data[references[si].offset];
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

bool c_language_pack::multilingual_unicode_string_list_test_string(string_id string, long start_index, long count)
{
	bool found = false;

	if (m_data_loaded)
	{
		s_string_reference const *references = m_string_references.index == 0 ? NULL : (s_string_reference const *)cache_pointers_get(m_string_references.index);
		for (long si = start_index; si < start_index + count; si++)
		{
			if (IN_RANGE(si, 0, m_num_of_strings - 1))
			{
				if (references[si].id == string)
				{
					found = true;
					break;
				}
			}
		}
	}

	return found;
}

void c_language_pack::string_list_get_string(string_id string, wchar_t *buffer, size_t buffer_count, long start_index, long count)
{
	if (m_data_loaded)
	{
		match_assert(THIS_FILE, 902, buffer);

		utf8 const *utf8_text = get_string_utf8(string, start_index, count);

		utf8_string_to_wchar_string(utf8_text, buffer, buffer_count);
	}
}

void c_language_pack::string_list_get_normal_string(string_id string, c_static_wchar_string<512> *buffer, long start_index, long count)
{
	if (m_data_loaded)
	{
		match_assert(THIS_FILE, 916, buffer);

		utf8 const *utf8_text = get_string_utf8(string, start_index, count);
		wchar_t utf16_text[512];

		utf8_string_to_wchar_string(utf8_text, utf16_text, NUMBEROF(utf16_text));
		buffer->set(utf16_text);
	}
}

struct tag_iterator
{
	void *datum;
	s_data_iterator iterator;
	unsigned long key_group_tag;
};

bool cache_file_blocking_read(long tag_index, long offset, long size, void *buffer);
long cache_file_round_up_read_size(long size);
bool tag_index_is_shared(long tag_index);
void tag_iterator_new(tag_iterator *iterator, unsigned long key_group_tag);
long tag_iterator_next(tag_iterator *iterator);
char const *tag_get_name(long tag_index);

c_language_pack::c_language_pack()
{
	m_string_references.index = 0;
	m_string_data.index = 0;
	m_num_of_strings = 0;
	m_string_data_size = 0;
	m_string_reference_cache_offset = 0;
	m_string_data_cache_offset = 0;
	m_data_loaded = false;
}

/* A custom map brings strings of its own: they are put behind those of the shared tags. */
bool c_language_pack::load_data(e_language language)
{
	bool result = true;
	bool load_custom_strings = false;
	bool load_strings = false;
	bool success = true;
	c_language_pack custom_language_pack;
	long string_references_size = 0;
	long string_data_size = 0;

	if (language >= 0 && language < k_language_count)
	{
		long language_packs_offset = g_cache_file_memory_globals.header->language_packs_offset;
		long language_packs_size = g_cache_file_memory_globals.header->language_packs_size;

		if (language_packs_offset >= 0 && language_packs_size >= k_language_count * sizeof(c_language_pack))
		{
			c_language_pack *custom_language_packs = (c_language_pack *)debug_malloc(cache_file_round_up_read_size(language_packs_size), 12, THIS_FILE, 648, "physical memory", "_memory_stage_level_initialize", "custom language packs");

			if (custom_language_packs)
			{
				if (cache_file_blocking_read(NONE, language_packs_offset, cache_file_round_up_read_size(language_packs_size), custom_language_packs))
				{
					custom_language_pack = custom_language_packs[language];
					if (custom_language_pack.m_num_of_strings > 0 && custom_language_pack.m_string_data_size > 0)
					{
						load_custom_strings = true;
					}
				}

				debug_free(custom_language_packs, THIS_FILE, 663);
			}
		}
	}

	if (m_num_of_strings > 0 && m_string_data_size > 0)
	{
		load_strings = true;
	}
	else
	{
		m_num_of_strings = 0;
		m_string_data_size = 0;
	}

	if (load_strings)
	{
		string_references_size = cache_file_round_up_read_size(m_num_of_strings * sizeof(s_string_reference));
		string_data_size = cache_file_round_up_read_size(m_string_data_size);
	}

	if (load_custom_strings)
	{
		string_references_size += cache_file_round_up_read_size(custom_language_pack.m_num_of_strings * sizeof(s_string_reference));
		string_data_size += cache_file_round_up_read_size(custom_language_pack.m_string_data_size);
	}

	s_string_reference *the_string_references = (s_string_reference *)debug_malloc(string_references_size, 12, THIS_FILE, 698, "physical memory", "_memory_stage_level_initialize", "string references");
	match_assert(THIS_FILE, 699, the_string_references);
	m_string_references.index = cache_pointers_store(the_string_references);

	if (load_strings && !cache_file_blocking_read(NONE, m_string_reference_cache_offset, cache_file_round_up_read_size(m_num_of_strings * sizeof(s_string_reference)), the_string_references))
	{
		success = false;
	}

	if (success)
	{
		if (load_custom_strings)
		{
			s_string_reference *destination = the_string_references + m_num_of_strings;
			if (!cache_file_blocking_read(NONE, custom_language_pack.m_string_reference_cache_offset, cache_file_round_up_read_size(custom_language_pack.m_num_of_strings * sizeof(s_string_reference)), destination))
			{
				load_custom_strings = false;
			}
		}

		utf8 *the_string_data = (utf8 *)debug_malloc(string_data_size, 12, THIS_FILE, 733, "physical memory", "_memory_stage_level_initialize", "string data");
		match_assert(THIS_FILE, 734, the_string_data);
		m_string_data.index = cache_pointers_store(the_string_data);

		if (load_strings && !cache_file_blocking_read(NONE, m_string_data_cache_offset, cache_file_round_up_read_size(m_string_data_size), the_string_data))
		{
			success = false;
		}

		if (success && load_custom_strings)
		{
			utf8 *destination = the_string_data + m_string_data_size;
			if (cache_file_blocking_read(NONE, custom_language_pack.m_string_data_cache_offset, cache_file_round_up_read_size(custom_language_pack.m_string_data_size), destination))
			{
				tag_iterator iterator;
				long tag_index;

				tag_iterator_new(&iterator, MULTILINGUAL_UNICODE_STRING_LIST_GROUP_TAG);
				while ((tag_index = tag_iterator_next(&iterator)) != NONE && !tag_index_is_shared(tag_index))
				{
					s_multilingual_unicode_string_list_group_header *header = (s_multilingual_unicode_string_list_group_header *)tag_get(MULTILINGUAL_UNICODE_STRING_LIST_GROUP_TAG, tag_index);

					header->language_pack_offsets[language].start_index += (short)m_num_of_strings;
				}

				for (long string_index = 0; string_index < custom_language_pack.m_num_of_strings; string_index++)
				{
					the_string_references[m_num_of_strings + string_index].offset += m_string_data_size;
				}

				m_num_of_strings += custom_language_pack.m_num_of_strings;
				m_string_data_size += custom_language_pack.m_string_data_size;
			}
		}
	}

	if (success)
	{
		s_language_game_engine *engine = static_cast<s_language_game_engine *>(shell_get_game_engine());
		if (engine && engine->wants_string_ids())
		{
			e_language current_language = get_current_language();
			tag_iterator iterator;
			long tag_index;
			tag_iterator_new(&iterator, MULTILINGUAL_UNICODE_STRING_LIST_GROUP_TAG);
			while ((tag_index = tag_iterator_next(&iterator)) != NONE)
			{
				char const *name = tag_get_name(tag_index);
				s_multilingual_unicode_string_list_group_header const *header = (s_multilingual_unicode_string_list_group_header const *)tag_get(MULTILINGUAL_UNICODE_STRING_LIST_GROUP_TAG, tag_index);
				long start = header->language_pack_offsets[current_language].start_index;
				long end = start + header->language_pack_offsets[current_language].string_count;
				for (long si = start; si < end; si++)
				{
					s_string_reference const *references = m_string_references.index == 0 ? NULL : (s_string_reference const *)cache_pointers_get(m_string_references.index);
					string_id id = references[si].id;
					char const *id_name = string_id_get_string_const(id);
					engine->register_string_id(tag_index, id, name, id_name);
				}
			}
		}
	}
	else
	{
		m_num_of_strings = 0;
		m_string_data_size = 0;
	}

	m_data_loaded = result;

	return result;
}
