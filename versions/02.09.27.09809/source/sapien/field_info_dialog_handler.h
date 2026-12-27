#ifndef __FIELD_INFO_DIALOG_HANDLER_H__
#define __FIELD_INFO_DIALOG_HANDLER_H__
#pragma once

/* ---------- types */

class field_information;
class property_view_interface;

/* The messages of the dialog of a field, and the address of the data that it edits. */
class ATL_NO_VTABLE field_info_dialog_handler : public CMessageMap
{
public:
	virtual ~field_info_dialog_handler()
	{
	}

	virtual void reset_address(void *address) = 0;
};

class ATL_NO_VTABLE field_info_dialog_factory
{
public:
	virtual int get_dialog_id(field_information *field) = 0;
	virtual field_info_dialog_handler *create(field_information *field, HWND window, property_view_interface *view) = 0;
	virtual void dispose(field_info_dialog_handler *handler) = 0;
};

#endif // __FIELD_INFO_DIALOG_HANDLER_H__
