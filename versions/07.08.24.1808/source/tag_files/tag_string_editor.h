#ifndef __TAG_STRING_EDITOR_H__
#define __TAG_STRING_EDITOR_H__
#pragma once

/* ---------- constants */

/* the id of a string field whose definition is a c_string_editor_definition, and not a list of strings */
#define TAG_STRING_EDITOR_ID 'sted'

enum e_tag_string_item_type
{
	_tag_string_item_string = 0,
	_tag_string_item_group,
	_tag_string_item_separator
};

/* ---------- types */

/* The strings that an editor offers for a field of a tag, as a tree. The name of the class is original, those of its functions are guesses. */
class c_string_editor_definition
{
public:
	virtual void initialize(long tag_index) = 0;
	virtual void dispose(void) = 0;

	/* the root is NONE */
	virtual long get_child_count(long item) const = 0;
	virtual long get_child(long item, long child_index) const = 0;
	virtual long get_item_type(long item) const = 0;
	virtual bool get_string(long item, wchar_t *string, unsigned long size) const = 0;
	virtual bool string_exists(wchar_t const *string) const = 0;
};

#endif // __TAG_STRING_EDITOR_H__
