#ifndef __STATIC_ELEMENT_FIELD_EXTRACTOR_H__
#define __STATIC_ELEMENT_FIELD_EXTRACTOR_H__
#pragma once

/* ---------- headers */

#include "sapien/field_extractor_base.h"

/* ---------- types */

typedef bool (*can_display_field_proc)(tag_field const *field);

/* Shows and edits a structure of the program that belongs to no tag. */
class c_static_element_field_extractor : public field_extractor_base
{
public:
	c_static_element_field_extractor(field_information_extractor *parent, void *element, tag_field const *fields, can_display_field_proc can_display_field) :
		field_extractor_base(parent),
		m_element(element),
		m_fields(fields),
		m_can_display_field(can_display_field)
	{
	}

	virtual tag_field const *get_fields()
	{
		return m_fields;
	}

	virtual void *get_address()
	{
		return m_element;
	}

	virtual bool can_display_field(tag_field const *field)
	{
		return m_can_display_field ? m_can_display_field(field) : true;
	}

	virtual __int64 get_tag_offset()
	{
		return NONE;
	}

	virtual bool can_edit()
	{
		return true;
	}

private:
	void *m_element;
	tag_field const *m_fields;
	can_display_field_proc m_can_display_field;
};

class c_static_element_field_extractor_factory : public field_extractor_factory
{
public:
	c_static_element_field_extractor_factory(void *element, tag_field const *fields, can_display_field_proc can_display_field);

	virtual field_information_extractor *create(field_information_extractor *parent);

private:
	void *m_element;
	tag_field const *m_fields;
	can_display_field_proc m_can_display_field;
};

#endif // __STATIC_ELEMENT_FIELD_EXTRACTOR_H__
