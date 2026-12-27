/* ---------- headers */

#include "stdafx.h"
#include "sapien/property_field_custom_factory.h"

#include "guerilla/tag_information.h"
#include "sapien/property_field_factory.h"

/* ---------- globals */

extern field_dialog_factory default_field_info_handler_class_factory;

/* ---------- code */

custom_dialog_factory::custom_dialog_factory(void (*initialize_factories)(field_info_dialog_factory_map *factories), short field_type) :
	field_type(field_type)
{
	initialize_factories(&factories);
}

int custom_dialog_factory::get_dialog_id(field_information *field)
{
	return get_factory(field)->get_dialog_id(field);
}

bool custom_dialog_factory::can_handle_field(field_information const *field)
{
	return get_factory(field) != &default_field_info_handler_class_factory;
}

field_info_dialog_handler *custom_dialog_factory::create(field_information *field, HWND window, property_view_interface *view)
{
	field_info_dialog_factory *factory = get_factory(field);
	field_info_dialog_handler *handler = factory->create(field, window, view);
	unsigned long key = get_key(field);

	handler_keys[handler] = key;

	return handler;
}

void custom_dialog_factory::dispose(field_info_dialog_handler *handler)
{
	unsigned long key = handler_keys[handler];

	if (key)
	{
		if (factories.find(key) != factories.end())
		{
			factories[key]->dispose(handler);
		}
		else
		{
			default_field_info_handler_class_factory.dispose(handler);
		}
	}
}

unsigned long custom_dialog_factory::get_key(field_information const *field)
{
	return field->field->id;
}

field_info_dialog_factory *custom_dialog_factory::get_factory(field_information const *field)
{
	unsigned long key = get_key(field);
	field_info_dialog_factory *factory = NULL;

	if (factories.find(key) != factories.end())
	{
		factory = factories[key];
	}
	else
	{
		factory = &default_field_info_handler_class_factory;
	}

	return factory;
}
