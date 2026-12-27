#ifndef __PROPERTY_FIELD_DEFAULT_HANDLER_LIST_H__
#define __PROPERTY_FIELD_DEFAULT_HANDLER_LIST_H__
#pragma once

/* ---------- headers */

#include "tag_files/tag_groups.h"

/* ---------- structures */

typedef void (*field_exchange_function)(bool save, const tag_field *field, void *address, HWND window, UINT message, UINT wparam, long lparam);
typedef bool (*field_color_control_function)(HWND window, UINT message, UINT wparam, long lparam, long &result);

/* What a dialog does with a field of one type: exchange its value with the controls, and choose the color of a control. */
struct field_notify_handler
{
	field_exchange_function exchange;
	field_color_control_function color_control;
};

/* ---------- globals */

extern field_notify_handler field_handlers[NUMBER_OF_TAG_FIELD_TYPES];

#endif // __PROPERTY_FIELD_DEFAULT_HANDLER_LIST_H__
