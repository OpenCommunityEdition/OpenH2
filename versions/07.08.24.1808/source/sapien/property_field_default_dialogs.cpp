/* ---------- headers */

#include "stdafx.h"
#include "property_field_default_dialogs.h"

#include "sapien/property_complex_field_defs.h"
#include "sapien/property_field_default_handler_list.h"
#include "sapien/property_field_private_definitions.h"
#include "sapien/resource.h"
#include "sapien/selection_updater.h"
#include "math/real_math.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\property_field_default_dialogs.cpp"

/* the control of the first bit of a field of flags */
#define FIRST_FLAG_CONTROL_ID 10000

/* ---------- globals */

static ATOM edit_window_class = 0;

/* ---------- types */

/* Sets only the part of the field that the user changed: one flag, or one coordinate of a point. */
class c_diff_selection_updater : public c_selection_updater
{
public:
	c_diff_selection_updater(tag_field const *field, void const *old_data, void const *new_data, long control_id) :
		m_field(field),
		m_data(new_data),
		m_offset(NONE),
		m_size(NONE)
	{
		switch (m_field->type)
		{
		case _field_real_point3d:
		{
			real_point3d const *old_point = static_cast<real_point3d const *>(old_data);
			real_point3d const *new_point = static_cast<real_point3d const *>(m_data);

			m_size = sizeof(real);

			switch (control_id)
			{
			case IDC_REAL_POINT3D_X:
				m_offset = 0;
				break;
			case IDC_REAL_POINT3D_Y:
				m_offset = 1 * sizeof(real);
				break;
			case IDC_REAL_POINT3D_Z:
				m_offset = 2 * sizeof(real);
				break;
			default:
				m_offset = !realcmp(old_point->z, new_point->z) ? 2 * sizeof(real) :
					!realcmp(old_point->y, new_point->y) ? 1 * sizeof(real) :
					!realcmp(old_point->x, new_point->x) ? 0 : NONE;
				break;
			}
			break;
		}
		case _field_long_flags:
		case _field_word_flags:
		case _field_byte_flags:
		case _field_long_block_flags:
		case _field_word_block_flags:
		case _field_byte_block_flags:
			m_offset = control_id - FIRST_FLAG_CONTROL_ID;
			m_size = tag_field_test_flag(field, new_data, m_offset) ? 1 : 0;
			break;
		}
	}

	virtual void update(tag_field const *field, void *data) const
	{
		if (data != m_data)
		{
			switch (m_field->type)
			{
			case _field_real_point3d:
				match_assert(THIS_FILE, 75, m_size!=NONE);
				if (m_offset != NONE)
				{
					csmemcpy(offset_pointer(data, m_offset), offset_pointer(m_data, m_offset), m_size);
				}
				break;
			case _field_long_flags:
			case _field_word_flags:
			case _field_byte_flags:
			case _field_long_block_flags:
			case _field_word_block_flags:
			case _field_byte_block_flags:
				if (m_offset != NONE)
				{
					tag_field_set_flag(field, data, m_offset, m_size != 0);
				}
				break;
			default:
				tag_field_copy(field, data, m_data);
				break;
			}
		}
	}

private:
	tag_field const *m_field;
	void const *m_data;

	/* the index of a flag, or where the coordinate is */
	long m_offset;

	/* the value of a flag, or the size of the coordinate */
	long m_size;
};

/* The dialog of a field that needs nothing but the functions in the list of field handlers. */
class default_field_info_handler : public field_info_dialog_base, public CWindow
{
public:
	BEGIN_MSG_MAP(default_field_info_handler)
		MESSAGE_HANDLER(WM_CTLCOLOREDIT, OnColorControl)
		MESSAGE_HANDLER(WM_CTLCOLORSTATIC, OnColorControl)
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
		MESSAGE_HANDLER(WM_COMMAND, OnCommand)

		if (color_control_handler && color_control_handler(hWnd, uMsg, wParam, lParam, lResult))
		{
			return TRUE;
		}
	match_end_msg_map(THIS_FILE, 147)

	virtual void reset_address(void *address)
	{
		this->address = address;
		if (!updating)
		{
			byte *data = NULL;

			if (this->address)
			{
				long size = FLOOR(tag_field_size(dialog_data.field_info->field), 1);

				data = new byte[size];
				memcpy_s(data, size, this->address, size);
			}
			updating = true;
			dialog_data.initialized = false;
			notify_handler(false, dialog_data.field_info->field, data, *this, 0, 0, 0);
			InvalidateRect(NULL);
			::EnumChildWindows(*this, EnumChildProc, is_field_writable(dialog_data.field_info, this->address));
			delete[] data;
			updating = false;
		}

		return;
	}

	/* Edit controls get a mark, so that EnumChildProc makes them read only. */
	static BOOL CALLBACK MarkEditControlsProc(HWND window, LPARAM)
	{
		WINDOWINFO wi = { sizeof(wi) };

		if (::GetWindowInfo(window, &wi) && wi.atomWindowType == edit_window_class)
		{
			::SetWindowLong(window, GWL_USERDATA, TRUE);
		}

		return TRUE;
	}

	static BOOL CALLBACK EnumChildProc(HWND window, LPARAM enable)
	{
		if (::GetWindowLong(window, GWL_USERDATA) == TRUE)
		{
			CEdit(window).SetReadOnly(enable == 0);
		}
		else if (enable != ::IsWindowEnabled(window))
		{
			::InvalidateRect(window, NULL, TRUE);
			::EnableWindow(window, enable);
		}

		return TRUE;
	}

	virtual void create(field_information *field, HWND window, property_view_interface *view)
	{
		field_info_dialog_base::create(field, window, view);
		Attach(window);
		field_type = field->field->type;
		address = field->address;
		notify_handler = field_handlers[field_type].exchange;
		match_assert(THIS_FILE, 175, notify_handler);
		color_control_handler = field_handlers[field_type].color_control;
		updating = false;
		dialog_data.field_info = field;
		dialog_data.initialized = false;

		if (!edit_window_class)
		{
			WNDCLASS edit_class;

			if (::GetClassInfo(NULL, _T("Edit"), &edit_class))
			{
				edit_window_class = ::RegisterClass(&edit_class);
			}
		}

		return;
	}

	LRESULT OnInitDialog(UINT message, WPARAM wparam, LPARAM lparam, BOOL &handled)
	{
		::EnumChildWindows(*this, MarkEditControlsProc, 0);
		SetWindowLong(GWL_USERDATA, (LONG)&dialog_data);
		updating = true;
		::EnumChildWindows(*this, EnumChildProc, is_field_writable(dialog_data.field_info, address));

		byte *data = NULL;

		if (address)
		{
			long size = FLOOR(tag_field_size(dialog_data.field_info->field), 1);

			data = new byte[size];
			memcpy_s(data, size, address, size);
		}
		notify_handler(false, dialog_data.field_info->field, data, *this, 0, 0, 0);
		delete[] data;
		updating = false;

		return TRUE;
	}

	LRESULT OnCommand(UINT message, WPARAM wparam, LPARAM lparam, BOOL &handled)
	{
		if (HIWORD(wparam) == EN_KILLFOCUS || HIWORD(wparam) == 0)
		{
			handled = !updating;
			if (!updating)
			{
				updating = true;

				bool changed = false;
				byte *data = NULL;
				long size = tag_field_size(dialog_data.field_info->field);

				if (address)
				{
					data = new byte[size];
					memcpy_s(data, size, address, size);
				}
				notify_handler(true, dialog_data.field_info->field, data, *this, message, wparam, lparam);
				changed = data && HIWORD(wparam) != EN_SETFOCUS ? csmemcmp(data, address, size) != 0 : false;
				::EnumChildWindows(*this, EnumChildProc, is_field_writable(dialog_data.field_info, address));
				if (changed)
				{
					c_diff_selection_updater updater(dialog_data.field_info->field, address, data, LOWORD(wparam));

					parent_view()->update_field(dialog_data.field_info->field, address, &updater);
					parent_view()->set_modified();
				}
				if (data)
				{
					delete[] data;
				}
				updating = false;
			}
		}

		return TRUE;
	}

	LRESULT OnColorControl(UINT message, WPARAM wparam, LPARAM lparam, BOOL &handled)
	{
		LRESULT result = ::DefWindowProc(*this, message, wparam, lparam);

		if (field_type != NONE)
		{
			CDCHandle dc = (HDC)wparam;

			COLORREF color = parent_view()->can_display_field_data(dialog_data.field_info->field, address) ? RGB(0, 0, 0) : RGB(128, 128, 128);

			dc.SetTextColor(color);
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

	/* nothing uses these: only the constructor and the size are known */
	struct s_unknown
	{
		s_unknown() :
			unknown0(0)
		{
		}

		long unknown0;
		long unknown4[6];
	} unknown28;
};

/* ---------- code */

field_info_dialog_base *create_default_dialog(field_information *field)
{
	return new default_field_info_handler;
}
