/* ---------- headers */

#include "stdafx.h"
#include "guerilla/tag_information.h"
#include "sapien/field_info_dialog_handler.h"
#include "sapien/property_field_dialog.h"
#include "sapien/property_field_factory_list.h"
#include "sapien/property_view_interface.h"
#include "math/real_math.h"

/* ---------- constants */

#define IDC_FIELD_VALUE 0x65
#define IDC_FIELD_NAME 0x154
#define IDC_FIELD_UNITS 0x17f

/* ---------- code */

void CFieldDialog::reset_address(void *address)
{
	handler->reset_address(address);
}

BOOL CFieldDialog::ProcessWindowMessage(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, LRESULT &lResult, DWORD dwMsgMapID)
{
	if (dwMsgMapID == 0)
	{
		if (!handler && field_type != NONE)
		{
			handler = get_field_class_factory(field_info)->create(field_info, *this, view);
		}

		if (handler && handler->ProcessWindowMessage(hWnd, uMsg, wParam, lParam, lResult, 0))
		{
			return TRUE;
		}
	}

	return FALSE;
}

BOOL CFieldDialog::PreTranslateMessage(MSG *pMsg)
{
	if (PIN(pMsg->message, WM_MOUSEFIRST, WM_MOUSELAST) != pMsg->message && IsDialogMessage(pMsg))
	{
		return TRUE;
	}

	return FALSE;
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
	if (m_hWnd)
	{
		SendMessage(WM_CLOSE);
		get_field_class_factory(field_info)->dispose(handler);
		field_info = NULL;
		handler = NULL;
		field_type = NONE;

		if (::DestroyWindow(m_hWnd))
		{
			m_hWnd = NULL;
		}
	}
}

void CFieldDialog::reset_field_name()
{
	if (field_info->field->type != _field_custom)
	{
		char buf[256];
		CWindow name = GetDlgItem(IDC_FIELD_NAME);

		if (name.m_hWnd)
		{
			name.SetWindowText(field_info->get_visible_name(buf, sizeof(buf) - 1));
		}

		CWindow units = GetDlgItem(IDC_FIELD_UNITS);

		if (units.m_hWnd)
		{
			units.SetWindowText(field_info->get_units(buf, sizeof(buf) - 1));
		}
	}
}

BOOL CTagStringEdit::PreTranslateMessage(MSG *pMsg)
{
	return FALSE;
}

CFieldDialog::CFieldDialog() :
	handler(NULL)
{
}

CFieldDialog::~CFieldDialog()
{
	Dispose();
}

HWND CFieldDialog::Create(field_information *field, HWND parent, property_view_interface *property_view)
{
	view = property_view;
	field_info = field;
	field_type = field->field->type;

	int dialog_id = get_field_class_factory(field_info)->get_dialog_id(field_info);
	HWND window = CDynamicIDDialogImpl<CFieldDialog>::Create(dialog_id, parent);

	if (window)
	{
		reset_field_name();

		HWND edit = GetDlgItem(IDC_FIELD_VALUE);

		if (edit)
		{
			string_edit.SubclassWindow(edit);
		}
	}

	return window;
}
