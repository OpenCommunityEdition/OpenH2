/* ---------- headers */

#include "stdafx.h"
#include "sapien/static_element_field_extractor.h"

#include "math/real_math.h"

/* ---------- code */

field_information_extractor *c_static_element_field_extractor_factory::create(field_information_extractor *parent)
{
	return new c_static_element_field_extractor(parent, m_element, m_fields, m_can_display_field);
}

c_static_element_field_extractor_factory::c_static_element_field_extractor_factory(void *element, tag_field const *fields, can_display_field_proc can_display_field) :
	m_element(element),
	m_fields(fields),
	m_can_display_field(can_display_field)
{
}
