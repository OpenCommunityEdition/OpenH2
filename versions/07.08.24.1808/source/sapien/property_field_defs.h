#ifndef __PROPERTY_FIELD_DEFS_H__
#define __PROPERTY_FIELD_DEFS_H__
#pragma once

/* ---------- headers */

#include "tag_files/tag_groups.h"

/* ---------- prototypes */

/* Move a value between its address and a control of the dialog; without an address the control is emptied. */
void field_real_handler(void *address, bool save, tag_field const *field, HWND window, int control_id);
void field_angle_handler(void *address, bool save, tag_field const *field, HWND window, int control_id);
void field_string_handler(void *address, bool save, tag_field const *field, HWND window, int control_id);

void field_string_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam);
void field_char_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam);
void field_short_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam);
void field_long_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam);
void field_real_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam);
void field_real_fraction_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam);
void field_angle_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam);
void field_pad_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam);
void field_point2d_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam);
void field_rectangle2d_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam);
void field_real_point2d_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam);
void field_real_point3d_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam);
void field_real_vector2d_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam);
void field_real_vector3d_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam);
void field_real_euler_angles2d_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam);
void field_real_euler_angles3d_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam);
void field_angle_bounds_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam);
void field_real_bounds_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam);
void field_real_fraction_bounds_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam);
void field_short_integer_bounds_exchange(bool save, tag_field const *field, void *address, HWND window, UINT message, WPARAM wparam, LPARAM lparam);

#endif // __PROPERTY_FIELD_DEFS_H__
