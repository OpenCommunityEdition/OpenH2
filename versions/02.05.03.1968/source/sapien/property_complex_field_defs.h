#ifndef __PROPERTY_COMPLEX_FIELD_DEFS_H__
#define __PROPERTY_COMPLEX_FIELD_DEFS_H__
#pragma once

/* ---------- headers */

#include "tag_files/tag_groups.h"

/* ---------- types */

class field_information;

/* What the user data of the window of a field's dialog points to. */
struct field_dialog_data
{
	field_information *field_info;
	bool initialized;
};

/* ---------- prototypes */

void field_flags_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam);
bool field_flags_color_control(HWND window, UINT message, WPARAM wparam, LPARAM lparam, long &result);
void field_editor_color_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam);
bool field_color_color_control(HWND window, UINT message, WPARAM wparam, LPARAM lparam, long &result);
void field_field_data_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam);
void field_explanation_exchange(bool save, tag_field const *field, void *address, HWND parent_win, UINT message, WPARAM wparam, LPARAM lparam);

#endif // __PROPERTY_COMPLEX_FIELD_DEFS_H__
