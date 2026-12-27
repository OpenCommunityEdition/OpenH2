#ifndef __TEXT_GROUP_H__
#define __TEXT_GROUP_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/static_arrays.h"
#include "tag_files/tag_groups.h"
#include "text/unicode.h"

/* ---------- constants */

enum
{
	MULTILINGUAL_UNICODE_STRING_LIST_GROUP_TAG = 'unic'
};

enum e_format_type
{
	_format_type_char = 0,
	_format_type_wide_char,
	_format_type_short,
	_format_type_long,
	_format_type_int64,
	_format_type_double,
	_format_type_string,
	_format_type_wide_string,
	_format_type_invalid,
	k_format_type_count = _format_type_invalid
};

/* ---------- types */

struct s_language_pack_offsets
{
	short start_index;
	short string_count;
};

struct s_multilingual_unicode_string_list_group_header
{
	tag_block string_references;
	tag_data text_data;
	s_language_pack_offsets language_pack_offsets[k_language_count];
};

#ifdef TAG_BUILD
struct s_multilingual_unicode_string_reference
{
	string_id id;
	long offsets[k_language_count]; // into the text data, NONE without a string
};
#endif

struct s_string_reference
{
	string_id id;
	long offset;
};

class c_language_pack
{
public:
	c_language_pack();

	bool unload_data();
	bool load_data(e_language language);
	bool multilingual_unicode_string_list_test_string(string_id string, long start_index, long count);
	void string_list_get_string(string_id string, wchar_t *buffer, long buffer_count, long start_index, long count);
	void string_list_get_normal_string(string_id string, c_static_wchar_string<512> *buffer, long start_index, long count);

#ifdef TAG_BUILD
	/* used while a cache file is built */
	s_string_reference *get_string_references() const
	{
		return m_string_references;
	}

	utf8 *get_string_data() const
	{
		return m_string_data;
	}

	long get_num_of_strings() const
	{
		return m_num_of_strings;
	}

	long get_string_data_size() const
	{
		return m_string_data_size;
	}

	s_string_reference **get_string_references_address()
	{
		return &m_string_references;
	}

	utf8 **get_string_data_address()
	{
		return &m_string_data;
	}

	void add_string(string_id string, utf8 const *text)
	{
		m_string_references[m_num_of_strings].id = string;
		m_string_references[m_num_of_strings].offset = m_string_data_size;

		char *destination = (char *)m_string_data + m_string_data_size;
		long size = strlen_debug((char const *)text) + 1;

		csstrnzcpy(destination, (char const *)text, size);
		m_string_data_size += size;
		m_num_of_strings++;
	}

	void set_string_reference_cache_offset(long offset)
	{
		m_string_reference_cache_offset = offset;
	}

	void set_string_data_cache_offset(long offset)
	{
		m_string_data_cache_offset = offset;
	}
#endif

private:
	utf8 const *get_string_utf8(string_id string, long start_index, long count);

	s_string_reference *m_string_references;
	utf8 *m_string_data;
	long m_num_of_strings;
	long m_string_data_size;
	long m_string_reference_cache_offset;
	long m_string_data_cache_offset;
	bool m_data_loaded;
};

struct s_format_table
{
	wchar_t const *string;
	e_format_type type;
};

/* ---------- prototypes */

bool multilingual_unicode_string_list_test_string(long tag_index, string_id string);
void string_list_get_normal_string(long tag_index, string_id string, c_static_wchar_string<512> *buffer);
void string_list_get_string(long tag_index, string_id string, wchar_t *buffer, long buffer_count);
void string_list_get_normal_string_by_language(long tag_index, string_id string, e_language language, c_static_wchar_string<512> *buffer);
void string_list_get_string_by_language(long tag_index, string_id string, e_language language, wchar_t *buffer, long buffer_count);
long string_list_get_count(long tag_index);
e_format_type find_format_type(s_format_table const *table, wchar_t const *string);
wchar_t const *wchar_printf_string_find_next_format(wchar_t const *string, e_format_type *out_type);

/* ---------- globals */

extern s_format_table g_printf_format_table[];

#endif // __TEXT_GROUP_H__
