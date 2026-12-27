/* ---------- headers */

#include "stdafx.h"
#include "architect/h2alang/h2alang.h"
#include "guerilla/remote_command_field_dialog.h"
#include "guerilla/guerilla_application.h"
#include "guerilla/tag_remote_command_view.h"
#include "hs/hs_remote.h"

/* ---------- code */

IMPLEMENT_DYNAMIC(c_remote_command_field_dialog, CDialog)

c_remote_command_field_dialog::~c_remote_command_field_dialog()
{
}

bool c_remote_command_field_dialog::create(tag_remote_command_view* view, UINT template_id, c_hs_remote_command_field* field)
{
	bool result = false;

	m_view = view;
	m_field = field;
	if (Create(template_id, view))
	{
		result = true;
	}

	return result;
}

bool c_remote_command_field_dialog::size_recursive(tag_remote_command_view* view, CPoint* position)
{
	SetWindowPos(NULL, position->x, position->y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_SHOWWINDOW);

	return true;
}

void c_remote_command_field_dialog::update(bool active, bool* changed)
{
	if (UpdateData(TRUE))
	{
		m_field->update(active, changed);
	}
}

void c_remote_command_field_dialog::on_change()
{
	m_view->on_change(this);
}

BOOL c_remote_command_field_dialog::OnInitDialog()
{
	BOOL result = CDialog::OnInitDialog();

	if (result && m_name.GetSafeHwnd())
	{
		m_name.SetWindowText(c_string_converter(m_field->get_name()).get_wide());
	}

	return result;
}

void c_remote_command_field_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	HWND wnd;

	GetDlgItem(IDC_REMOTE_COMMAND_NAME, &wnd);
	if (wnd != m_name.GetSafeHwnd())
	{
		DDX_Control(data_exchange, IDC_REMOTE_COMMAND_NAME, m_name);
	}
}

BOOL c_remote_command_field_dialog::PreTranslateMessage(MSG* message)
{
	HACCEL accelerators = LoadAccelerators(AfxGetApp()->m_hInstance, MAKEINTRESOURCE(IDR_FIELD_DIALOG));

	if (accelerators && TranslateAccelerator(m_hWnd, accelerators, message))
	{
		return TRUE;
	}

	return CDialog::PreTranslateMessage(message);
}

void c_remote_command_field_dialog::remove_control(int control_id)
{
	CWnd* control = GetDlgItem(control_id);

	if (control)
	{
		CRect removed_rect;

		control->GetWindowRect(&removed_rect);
		ScreenToClient(&removed_rect);

		for (CWnd* child = GetWindow(GW_CHILD); child; child = child->GetNextWindow())
		{
			if (child->GetSafeHwnd() != control->GetSafeHwnd())
			{
				CRect child_rect;

				child->GetWindowRect(&child_rect);
				ScreenToClient(&child_rect);
				if (child_rect.left >= removed_rect.right)
				{
					child_rect.OffsetRect(-removed_rect.Width(), 0);
					child->MoveWindow(&child_rect);
				}
			}
		}

		CRect dialog_rect;

		GetWindowRect(dialog_rect);
		GetParent()->ScreenToClient(dialog_rect);
		dialog_rect.right -= removed_rect.Width();
		MoveWindow(dialog_rect);
		control->DestroyWindow();
	}
}
