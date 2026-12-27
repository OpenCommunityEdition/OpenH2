/* ---------- headers */

#include "stdafx.h"
#include "guerilla/tag_information.h"
#include "sapien/field_info_dialog_handler.h"
#include "sapien/property_field_dialog.h"
#include "sapien/property_field_factory_list.h"
#include "sapien/property_view_interface.h"
#include "math/real_math.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\property_field_dialog.cpp"

#define IDC_FIELD_VALUE 0x65
#define IDC_FIELD_NAME 0x154
#define IDC_FIELD_UNITS 0x17f

/* ---------- code */

BOOL CFieldDialog::ProcessWindowMessage(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, LRESULT &lResult, DWORD dwMsgMapID)
{
	match_line_base(18);
	BOOL bHandled = TRUE;

	switch (dwMsgMapID)
	{
	case 0:
		if (!handler && field_type != NONE)
		{
			handler = get_field_class_factory(field_info)->create(field_info, *this, view);
		}

		if (handler && handler->ProcessWindowMessage(hWnd, uMsg, wParam, lParam, lResult, 0))
		{
			return TRUE;
		}
	match_end_msg_map(THIS_FILE, __LINE__Var + 9)

CFieldDialog::CFieldDialog() :
	handler(NULL)
{
}

CFieldDialog::~CFieldDialog()
{
	Dispose();
}

BOOL CFieldDialog::PreTranslateMessage(MSG *pMsg)
{
	return PIN(pMsg->message, WM_MOUSEFIRST, WM_MOUSELAST) != pMsg->message && IsDialogMessage(pMsg);
}

HWND CFieldDialog::Create(field_information *new_field_info, HWND hWndParent, property_view_interface *property_view)
{
	match_line_base(45);

	match_assert(THIS_FILE, __LINE__Var + 1, new_field_info);
	match_assert(THIS_FILE, __LINE__Var + 2, hWndParent);
	view = property_view;
	field_info = new_field_info;
	field_type = new_field_info->field->type;

	int dialog_id = get_field_class_factory(field_info)->get_dialog_id(field_info);
	HWND retval = CDynamicIDDialogImpl<CFieldDialog>::Create(dialog_id, hWndParent);

	match_assert(THIS_FILE, __LINE__Var + 16, retval);
	if (retval)
	{
		reset_field_name();

		HWND edit = GetDlgItem(IDC_FIELD_VALUE);

		if (edit)
		{
			string_edit.SubclassWindow(edit);
		}
	}

	return retval;
}

void CFieldDialog::reset_address(void *address)
{
	handler->reset_address(address);
}

void CFieldDialog::reset_field_name()
{
	if (field_info->field->type != _field_custom)
	{
		HWND name_window = GetDlgItem(IDC_FIELD_NAME);

		if (name_window)
		{
			CStatic name(name_window);
			TCHAR buf[256];

			name.SetWindowText(field_info->get_visible_name(buf, NUMBEROF(buf) - 1));
		}

		HWND units_window = GetDlgItem(IDC_FIELD_UNITS);

		if (units_window)
		{
			CStatic name(units_window);
			TCHAR buf[256];

			name.SetWindowText(field_info->get_units(buf, NUMBEROF(buf) - 1));
		}
	}
}

bool CFieldDialog::handle_activate()
{
	bool handled = false;

	if (m_hWnd && field_info->address && field_info->is_block_name())
	{
		SetFocus();
		handled = true;
	}

	return handled;
}

void CFieldDialog::Dispose()
{
	match_line_base(113);

	if (m_hWnd)
	{
		SendMessage(WM_CLOSE);
		get_field_class_factory(field_info)->dispose(handler);
		field_info = NULL;
		handler = NULL;
		field_type = NONE;

		if (DestroyWindow())
		{
			m_hWnd = NULL;
		}
		else
		{
			match_assert(THIS_FILE, __LINE__Var + 15, 0);
		}
	}
}
