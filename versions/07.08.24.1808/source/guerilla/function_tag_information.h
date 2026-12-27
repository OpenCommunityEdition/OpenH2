#ifndef __FUNCTION_TAG_INFORMATION_H__
#define __FUNCTION_TAG_INFORMATION_H__
#pragma once

/* ---------- headers */

#include "guerilla/tag_information.h"

/* ---------- forward declarations */

class c_function_definition;
class c_function_editor_definition;

/* ---------- classes */

/* A function as if it were a tag of its own: its fields are the function and the values that its editor shows beside it. */
class c_function_tag_information : public tag_information
{
public:
	c_function_tag_information(c_function_editor_definition *function_editor, c_function_definition *function);

	virtual bool create_tag_fields_recursive(block_information *parent_field, field_information **first_created_field, tag_field *fields, void *address);

protected:
	c_function_editor_definition *m_function_editor;
	c_function_definition *m_function;
	tag_field m_function_field;
};

#endif // __FUNCTION_TAG_INFORMATION_H__
