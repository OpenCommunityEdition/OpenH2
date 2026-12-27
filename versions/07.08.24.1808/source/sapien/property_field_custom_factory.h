#ifndef __PROPERTY_FIELD_CUSTOM_FACTORY_H__
#define __PROPERTY_FIELD_CUSTOM_FACTORY_H__
#pragma once

/* ---------- headers */

#include <map>

#include "sapien/field_info_dialog_handler.h"

/* ---------- types */

typedef std::map<unsigned long, field_info_dialog_factory *> field_info_dialog_factory_map;

/* Makes the dialogs of the fields whose definition has a factory of its own. */
class custom_dialog_factory : public field_info_dialog_factory
{
public:
	custom_dialog_factory(void (*initialize_factories)(field_info_dialog_factory_map *factories), short field_type);

	virtual int get_dialog_id(field_information *field);
	virtual field_info_dialog_handler *create(field_information *field, HWND window, property_view_interface *view);
	virtual void dispose(field_info_dialog_handler *handler);

	bool can_handle_field(field_information const *field);

private:
	unsigned long get_key(field_information const *field);
	field_info_dialog_factory *get_factory(field_information const *field);

	short field_type;
	std::map<field_info_dialog_handler *, unsigned long> handler_keys;
	field_info_dialog_factory_map factories;
};

#endif // __PROPERTY_FIELD_CUSTOM_FACTORY_H__
