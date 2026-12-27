/* ---------- headers */

#include "stdafx.h"

#define UTILITY_WRAPPERS_H "c:\\prophets\\source\\sapien\\utility_wrappers.h"

#include "sapien/property_field_factory.h"
#include "sapien/property_field_private_definitions.h"
#include "sapien/tag_resource.h"
#include "guerilla/tag_information.h"

/* ---------- constants */

#define THIS_FILE "property_field_factory.cpp"

/* ---------- code */

field_dialog_factory::field_dialog_factory(field_info_dialog_create_function func, short field_type) :
	field_type(field_type),
	func(func)
{
	match_assert(THIS_FILE, 15, func);
}

field_dialog_factory::~field_dialog_factory()
{
	for (long index = 0; index < dialogs.size(); index++)
	{
		delete dialogs[index];
	}

	dialogs.resize(0);
	free_objects.resize(0);
}

int field_dialog_factory::get_dialog_id(field_information *field)
{
	return field_dialog_id[field->field->type];
}

field_info_dialog_handler *field_dialog_factory::create(field_information *new_field_info, HWND window, property_view_interface *view)
{
	long index;

	for (index = 0; index < dialogs.size(); index++)
	{
		if (free_objects.get_flag(index))
		{
			break;
		}
	}

	if (index == dialogs.size())
	{
		index = dynamic_array_add_element(&dialogs);
		dialogs[index] = func(new_field_info);
		free_objects.resize(index + 1);
	}

	match_assert(THIS_FILE, 57, index!=NONE);
	match_assert(THIS_FILE, 58, field_type==new_field_info->field->type||field_type==NONE);

	free_objects.set_flag(index, false);
	dialogs[index]->create(new_field_info, window, view);

	return dialogs[index];
}

void field_dialog_factory::dispose(field_info_dialog_handler *handler)
{
	long index;

	for (index = 0; index < dialogs.size(); index++)
	{
		if (dialogs[index] == handler)
		{
			match_assert(THIS_FILE, 73, !free_objects.get_flag(index));
			break;
		}
	}

	match_assert(THIS_FILE, 78, index!=NONE);

	free_objects.set_flag(index, false);
}
