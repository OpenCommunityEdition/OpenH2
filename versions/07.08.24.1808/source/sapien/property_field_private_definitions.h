#ifndef __PROPERTY_FIELD_PRIVATE_DEFINITIONS_H__
#define __PROPERTY_FIELD_PRIVATE_DEFINITIONS_H__
#pragma once

/* ---------- headers */
#include "editor.h"
#include "field_info_dialog_handler.h"
#include "property_view_interface.h"
#include "guerilla/tag_information.h"

/* ---------- types */

/* The dialog of a field in the property view; the derived classes add the window. */
class ATL_NO_VTABLE field_info_dialog_base : public field_info_dialog_handler
{
public:
	field_info_dialog_base() :
		parent_view_(NULL)
	{
	}

	virtual void create(field_information *field, HWND window, property_view_interface *view)
	{
		parent_view_ = view;
	}

protected:
	property_view_interface *parent_view()
	{
		match_assert("e:\\h2v\\main\\source\\h2sapien\\property_field_private_definitions.h", 41, parent_view_);

		return parent_view_;
	}

	bool is_field_writable(const field_information *field, const void *address)
	{
		return address && field && (editor_globals.expert_mode || !field->is_read_only()) && parent_view()->can_edit_field_data(field->field, address);
	}

	property_view_interface *parent_view_;
};

#endif // __PROPERTY_FIELD_PRIVATE_DEFINITIONS_H__
