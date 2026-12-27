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
	STRING_LISTS_GROUP_TAG = 'str#',
	UNICODE_STRING_LISTS_GROUP_TAG = 'ustr',
	MULTILINGUAL_UNICODE_STRING_LIST_GROUP_TAG = 'unic'
};

/* ---------- macros */

#define unicode_string_list_definition_get(index) ((unicode_string_list_group_header *)tag_get(UNICODE_STRING_LISTS_GROUP_TAG, (index)))

/* ---------- types */

struct string_list_string_reference
{
	tag_data string;
};

struct string_list_group_header
{
	tag_block string_references;
};

struct unicode_string_list_string_reference
{
	tag_data string;
};

struct unicode_string_list_group_header
{
	tag_block string_references;
};

/* ---------- prototypes */

char *string_list_get_string(long tag_index, short string_index);
wchar_t *unicode_string_list_get_string(long tag_index, short string_index);
#ifdef TAG_BUILD
void string_list_add_string(string_list_group_header *string_list, char *string);
void unicode_string_list_add_string(unicode_string_list_group_header *string_list, wchar_t *string);
void byteswap_unicode_data(void *block_element, wchar_t *string, long size);
void import_unicode(void *data, long size);
bool import_unicode_tag_data(void const *source_data, long size, tag_data *data);
#endif

#ifdef TAG_BUILD
void byteswap_unicode_data(void *block_element, wchar_t *string, long size);
#endif

/* ---------- globals */

#ifdef TAG_BUILD
extern tag_reference_definition global_unicode_string_list_reference;
extern tag_reference_definition global_string_list_reference;
#endif

#endif // __TEXT_GROUP_H__
