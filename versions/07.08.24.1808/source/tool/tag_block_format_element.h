#ifndef __TAG_BLOCK_FORMAT_ELEMENT_H__
#define __TAG_BLOCK_FORMAT_ELEMENT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"

#include <map>

/* ---------- types */

class file_parser;

/* where the elements of a block keep their name */
struct block_name_field_data
{
	tag_field const *field;
	long offset;
};

/* ---------- prototypes */

/* The char ones of 2004 are only declared, for callers that are not converted yet: 2007 has none of them.
   All of them write into the buffer and return it; for an element that the block does not have, format_block_element_name() writes "NONE" or "BAD". */
char *format_block_element_name(long tag_index, tag_block const *block, long element_index, char *buffer, long buffer_size);
wchar_t *format_block_element_name(long tag_index, tag_block const *block, long element_index, wchar_t *buffer, long buffer_size);
char *format_field_name(long tag_index, tag_field const *field, void const *data, void const *parent_element, char *buffer, long buffer_size, bool verbose, char separator);
wchar_t *format_field_name(long tag_index, tag_field const *field, void const *data, void const *parent_element, wchar_t *buffer, long buffer_size, bool verbose, wchar_t separator);
char *format_field_name_with_block_reference(long tag_index, tag_field const *field, void const *data, void const *parent_element, tag_block const *parent_block, char *buffer, long buffer_size, bool verbose, char separator);
wchar_t *format_field_name_with_block_reference(long tag_index, tag_field const *field, void const *data, void const *parent_element, tag_block const *parent_block, wchar_t *buffer, long buffer_size, bool verbose, wchar_t separator);

/* reads a field from text as format_field_name() writes it */
void parse_field(tag_field const *field, file_parser *parser, void *address);

/* ---------- classes */

class field_formatter
{
public:
	field_formatter(long tag_index, tag_field const *field, void const *data, void const *parent_element, wchar_t *buffer, long buffer_size, wchar_t separator, bool verbose) :
		tag_index(tag_index),
		field(field),
		data(data),
		parent_element(parent_element),
		buffer(buffer),
		buffer_size(buffer_size),
		separator(separator),
		verbose(verbose)
	{
	}

	wchar_t *format(void);
	wchar_t *format_with_block_reference(tag_block const *parent_block);

private:
	long tag_index;
	tag_field const *field;
	void const *data;
	void const *parent_element;
	wchar_t *buffer;
	long buffer_size;
	wchar_t separator;

	/* adds the group of a tag reference and the index of an element */
	bool verbose;
};

class block_element_formatter
{
public:
	block_element_formatter(long tag_index, tag_block const *block, long element_index, wchar_t *buffer, long buffer_size) :
		tag_index(tag_index),
		block(block),
		element_index(element_index),
		buffer(buffer),
		buffer_size(buffer_size)
	{
	}

	wchar_t *format(void);

private:
	typedef std::map<tag_block_definition const *, block_name_field_data> t_block_name_map;

	t_block_name_map::iterator retrieve_block_name_field(tag_block_definition const *definition, t_block_name_map &map);

	static t_block_name_map block_name_map;

	long tag_index;
	tag_block const *block;
	long element_index;
	wchar_t *buffer;
	long buffer_size;
};

#endif // __TAG_BLOCK_FORMAT_ELEMENT_H__
