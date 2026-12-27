#ifndef __TAG_UTILITIES_H__
#define __TAG_UTILITIES_H__
#pragma once

/* ---------- prototypes */

struct tag_field;
struct tag_reference_definition;

bool tag_is_of_tag(unsigned long group_tag, unsigned long desired_group_tag);
bool tag_valid_for_tag_reference(tag_reference_definition const *definition, unsigned long group_tag);
bool tag_field_visible(tag_field const *field);

#endif // __TAG_UTILITIES_H__
