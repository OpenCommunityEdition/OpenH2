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

field_info_dialog_factory *custom_dialog_factory::get_factory(field_information const *field)
{
	field_info_dialog_factory *factory;
	void const *definition = (void const *)field->field->id;

	if (factories.find(definition) != factories.end())
	{
		factory = factories[definition];
	}
	else
	{
		factory = &default_field_info_handler_class_factory;
	}

	return factory;
}

bool custom_dialog_factory::can_handle_field(field_information const *field)
{
	return get_factory(field) != &default_field_info_handler_class_factory;
}

int custom_dialog_factory::get_dialog_id(field_information *field)
{
	return get_factory(field)->get_dialog_id(field);
}

field_info_dialog_handler *custom_dialog_factory::create(field_information *field, HWND window, property_view_interface *view)
{
	field_info_dialog_handler *handler = get_factory(field)->create(field, window, view);
	void const *definition = (void const *)field->field->id;

	handler_definitions[handler] = definition;

	return handler;
}

void custom_dialog_factory::dispose(field_info_dialog_handler *handler)
{
	void const *definition = handler_definitions[handler];

	if (definition)
	{
		if (factories.find(definition) != factories.end())
		{
			factories[definition]->dispose(handler);
		}
		else
		{
			default_field_info_handler_class_factory.dispose(handler);
		}
	}
}
