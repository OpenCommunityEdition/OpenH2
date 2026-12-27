#ifndef __OBJECT_FUNCTION_STRING_EDITOR_H__
#define __OBJECT_FUNCTION_STRING_EDITOR_H__
#pragma once

/* ---------- headers */

#include "editor/string_editor_base.h"
#include "tag_files/tag_groups.h"

#ifdef TAG_BUILD

/* ---------- classes */

/* The functions of an object: those that its type exports, a menu for each part of the type, and those of the tag. */
class c_object_function_string_editor : public c_string_editor_base
{
public:
	c_object_function_string_editor(bool _include_tag_functions) :
		include_tag_functions(_include_tag_functions)
	{
	}

	virtual void initialize(long tag_index);
	virtual void dispose(void);

private:
	void add_strings(long parent_index, enum_definition const *definition);

	bool include_tag_functions;
};

/* ---------- globals */

extern c_object_function_string_editor g_object_function_string_editor;

/* without the functions of the tag */
extern c_object_function_string_editor g_object_type_function_string_editor;

#endif // TAG_BUILD

#endif // __OBJECT_FUNCTION_STRING_EDITOR_H__
