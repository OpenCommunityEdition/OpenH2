#ifndef __MATERIAL_STRING_EDITOR_H__
#define __MATERIAL_STRING_EDITOR_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/array.h"
#include "tag_files/files.h"
#include "tag_files/tag_string_editor.h"

#ifdef TAG_BUILD

/* ---------- constants */

enum
{
	k_maximum_material_string_length = 128
};

/* ---------- types */

struct s_material_string
{
	wchar_t name[k_maximum_material_string_length];
	long first_child_index;
	long child_count;
};

/* ---------- classes */

/*
The names of the global materials, in their hierarchy. It does not use c_string_editor_base, but has its own strings.
Every menu but the root is its own first child, because a material with children is a material, too.
The names of its members are not known.
*/
class c_material_string_editor : public c_string_editor_definition
{
public:
	virtual void initialize(long tag_index);
	virtual void dispose(void);
	virtual long get_child_count(long item) const;
	virtual long get_child(long item, long child_index) const;
	virtual long get_item_type(long item) const;
	virtual bool get_string(long item, wchar_t *string, unsigned long size) const;
	virtual bool string_exists(wchar_t const *string) const;

	void clear(void);

private:
	/* mutable: the const functions above call the functions of the arrays that are not const */
	mutable array_template<s_material_string> strings;

	/* sorted by name */
	mutable array_template<long> sorted_indices;

	/* when the globals were read */
	s_file_last_modification_date modification_date;
};

/* ---------- globals */

extern c_material_string_editor g_material_string_editor;

#endif // TAG_BUILD

#endif // __MATERIAL_STRING_EDITOR_H__
