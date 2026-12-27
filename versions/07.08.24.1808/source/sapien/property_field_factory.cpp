/* ---------- headers */

#include "stdafx.h"
#include "sapien/property_field_factory.h"
#include "sapien/property_field_private_definitions.h"
#include "sapien/tag_resource.h"
#include "guerilla/tag_information.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\property_field_factory.cpp"

/* ---------- code */

field_dialog_factory::field_dialog_factory(field_info_dialog_create_function func, short field_type) :
	field_type(field_type),
	func(func)
{
	match_line_base(11);

	match_assert(THIS_FILE, __LINE__Var + 4, func);
}

field_dialog_factory::~field_dialog_factory()
{
}

int field_dialog_factory::get_dialog_id(field_information *field)
{
	return field_dialog_id[field->field->type];
}

field_info_dialog_handler *field_dialog_factory::create(field_information *new_field_info, HWND window, property_view_interface *view)
{
	match_line_base(30);

	match_assert(THIS_FILE, __LINE__Var + 1, field_type==new_field_info->field->type||field_type==NONE);

	field_info_dialog_base *dialog = func(new_field_info);

	match_assert(THIS_FILE, __LINE__Var + 3, dialog);

	dialog->create(new_field_info, window, view);

	return dialog;
}

void field_dialog_factory::dispose(field_info_dialog_handler *handler)
{
	delete handler;
}
