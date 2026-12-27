#ifndef __TAG_FIELD_CONTROL_HELPERS_H__
#define __TAG_FIELD_CONTROL_HELPERS_H__
#pragma once

/* ---------- types */

struct enum_definition;

/* ---------- prototypes */

void tag_field_fill_combo_box(CComboBox* combo_box, const enum_definition* definition);
void tag_field_fill_combo_box_filtered(CComboBox* combo_box, const enum_definition* definition, const unsigned long* valid_enumerations);
long tag_field_combo_get_enum_value(CComboBox* combo_box);
void tag_field_combo_set_enum_value(CComboBox* combo_box, long value);

#endif // __TAG_FIELD_CONTROL_HELPERS_H__
