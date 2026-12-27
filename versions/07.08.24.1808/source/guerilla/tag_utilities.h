#ifndef __TAG_UTILITIES_H__
#define __TAG_UTILITIES_H__
#pragma once

/* ---------- prototypes */

struct tag_field;
struct tag_reference_definition;

bool tag_is_of_tag(unsigned long group_tag, unsigned long desired_group_tag);
bool tag_valid_for_tag_reference(tag_reference_definition const *definition, unsigned long group_tag);
bool tag_field_visible(tag_field const *field);
unsigned long tag_reference_definition_get_group_tag(tag_reference_definition const *definition);

// only files that include MFC or ATL know the class of the result
#if defined(__AFXSTR_H__)
CString tag_group_get_name(unsigned long group_tag);
#elif defined(__ATLSTR_H__)
ATL::CString tag_group_get_name(unsigned long group_tag);
#endif

#endif // __TAG_UTILITIES_H__
