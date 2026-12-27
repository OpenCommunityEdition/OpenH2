#ifndef __STRING_EDITOR_BASE_H__
#define __STRING_EDITOR_BASE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/array.h"
#include "tag_files/tag_string_editor.h"

#ifdef TAG_BUILD

/* ---------- constants */

enum
{
	k_root_menu_index = 0,
	k_maximum_string_entry_name_length = 128
};

/* ---------- types */

struct s_string_entry
{
	wchar_t name[k_maximum_string_entry_name_length];
	long first_child_index;
	long child_count;

	/* a menu that is a string itself, too: it is then its own first child */
	bool selectable;
};

/* ---------- classes */

/*
The strings that an editor offers for a field of a tag, in a hierarchy of menus.
The names of its members are not known.
An item is the index of an entry, with the topmost bit for a menu; NONE is the root.
*/
class c_string_editor_base : public c_string_editor_definition
{
public:
	virtual long get_child_count(long item) const;
	virtual long get_child(long item, long child_index) const;
	virtual long get_item_type(long item) const;
	virtual bool get_string(long item, wchar_t *string, unsigned long size) const;
	virtual bool string_exists(wchar_t const *string) const;

protected:
	bool empty(void) const;
	long add_root(long child_count);
	long add_child(long parent_index, long child_index, long child_count, wchar_t const *string_entry_name, bool selectable);
	void add_string(long parent_index, long child_index, wchar_t const *name);
	void clear(void);
	void sort(void);

private:
	/* mutable: the const functions above call the functions of the arrays that are not const */
	mutable array_template<s_string_entry> entries;

	/* the entries that are strings, sorted by name */
	mutable array_template<long> sorted_indices;
};

#endif // TAG_BUILD

#endif // __STRING_EDITOR_BASE_H__
