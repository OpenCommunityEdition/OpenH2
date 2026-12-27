/* ---------- headers */

#include "stdafx.h"
#include "property_field_default_dialogs.h"

#include "sapien/property_complex_field_defs.h"
#include "sapien/property_field_default_handler_list.h"
#include "sapien/property_field_private_definitions.h"
#include "math/real_math.h"

/* ---------- constants */

#define THIS_FILE "property_field_default_dialogs.cpp"

/* ---------- types */

/* The dialog of a field that needs nothing but the functions in the list of field handlers. */
class default_field_info_handler : public field_info_dialog_base, public CWindow
{
public:
	BEGIN_MSG_MAP(default_field_info_handler)
		MESSAGE_HANDLER(WM_CTLCOLOREDIT, OnColorControl)
		MESSAGE_HANDLER(WM_CTLCOLORSTATIC, OnColorControl)
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
		MESSAGE_HANDLER(WM_COMMAND, OnCommand)
	END_MSG_MAP()

	virtual void reset_address(void *address)
	{
		this->address = address;
		if (!updating)
		{
			void *data = NULL;

			if (address)
			{
				long size = tag_field_size(dialog_data.field_info->field);

				data = _alloca(size);
				csmemcpy(data, this->address, size);
			}
			updating = true;
			dialog_data.initialized = false;
			notify_handler(false, dialog_data.field_info->field, data, *this, 0, 0, 0);
			Invalidate();
			::EnumChildWindows(*this, EnumChildProc, is_field_writable(dialog_data.field_info, this->address));
			updating = false;
		}

		return;
	}

	static BOOL CALLBACK EnumChildProc(HWND window, LPARAM enable)
	{
		if (enable != ::IsWindowEnabled(window))
		{
			::InvalidateRect(window, NULL, TRUE);
			::EnableWindow(window, enable);
		}

		return TRUE;
	}

	virtual void create(field_information *field, HWND window, property_view_interface *view)
	{
		parent_view_ = view;
		m_hWnd = window;
		field_type = field->field->type;
		address = field->address;
		notify_handler = field_handlers[field_type].exchange;
		match_assert(THIS_FILE, 67, notify_handler);
		color_control_handler = field_handlers[field_type].color_control;
		updating = false;
		dialog_data.field_info = field;
		dialog_data.initialized = false;

		return;
	}

	LRESULT OnInitDialog(UINT message, WPARAM wparam, LPARAM lparam, BOOL &handled)
	{
		SetWindowLong(GWL_USERDATA, (LONG)&dialog_data);
		updating = true;
		::EnumChildWindows(*this, EnumChildProc, is_field_writable(dialog_data.field_info, address));

		void *data = NULL;

		if (address)
		{
			long size = tag_field_size(dialog_data.field_info->field);

			data = _alloca(size);
			csmemcpy(data, address, size);
		}
		notify_handler(false, dialog_data.field_info->field, data, *this, 0, 0, 0);
		updating = false;

		return TRUE;
	}

	LRESULT OnCommand(UINT message, WPARAM wparam, LPARAM lparam, BOOL &handled)
	{
		handled = !updating;
		if (!updating)
		{
			void *data = NULL;
			long size;
			bool changed;

			updating = true;
			size = tag_field_size(dialog_data.field_info->field);
			if (address)
			{
				data = _alloca(size);
				csmemcpy(data, address, size);
			}
			notify_handler(true, dialog_data.field_info->field, data, *this, message, wparam, lparam);
			changed = data && HIWORD(wparam) != EN_SETFOCUS ? csmemcmp(data, address, size) != 0 : false;
			::EnumChildWindows(*this, EnumChildProc, is_field_writable(dialog_data.field_info, address));
			if (changed)
			{
				parent_view()->update_field(dialog_data.field_info->field, address, data);
				parent_view()->set_modified();
			}
			updating = false;
		}

		return TRUE;
	}

	LRESULT OnColorControl(UINT message, WPARAM wparam, LPARAM lparam, BOOL &handled)
	{
		CWindow window = *this;
		LRESULT result = ::DefWindowProc(window, message, wparam, lparam);

		if (field_type != NONE)
		{
			CDCHandle dc = (HDC)wparam;

			dc.SetTextColor(parent_view()->can_display_field_data(dialog_data.field_info->field, address) ? dc.GetTextColor() : RGB(128, 128, 128));
			dc.SetBkMode(TRANSPARENT);
		}

		return result;
	}

private:
	short field_type;
	void *address;
	field_exchange_function notify_handler;
	field_color_control_function color_control_handler;
	bool updating;
	field_dialog_data dialog_data;
};

/* ---------- code */

field_info_dialog_base *create_default_dialog(field_information *field)
{
	return new default_field_info_handler;
}
