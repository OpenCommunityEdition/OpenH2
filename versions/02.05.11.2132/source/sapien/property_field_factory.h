#ifndef __PROPERTY_FIELD_FACTORY_H__
#define __PROPERTY_FIELD_FACTORY_H__
#pragma once

/* ---------- headers */

#include "sapien/bit_vector.h"
#include "sapien/field_info_dialog_handler.h"
#include "sapien/utility_wrappers.h"

/* ---------- types */

class field_info_dialog_base;

typedef field_info_dialog_base *(*field_info_dialog_create_function)(field_information *field);

/* Creates the dialogs of the fields of one type, and uses those again that are not needed any more. */
class field_dialog_factory : public field_info_dialog_factory
{
public:
	field_dialog_factory(field_info_dialog_create_function func, short field_type);
	~field_dialog_factory();

	virtual int get_dialog_id(field_information *field);
	virtual field_info_dialog_handler *create(field_information *new_field_info, HWND window, property_view_interface *view);
	virtual void dispose(field_info_dialog_handler *handler);

private:
	short field_type;
	field_info_dialog_create_function func;
	dynamic_array_wrapper<field_info_dialog_base *> dialogs;
	bit_vector free_objects;
};

#endif // __PROPERTY_FIELD_FACTORY_H__
