/* ---------- headers */

#include "stdafx.h"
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
		if (m_field->needs_connection())
		{
			check_xbox_connection();
		}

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
		m_name.SetWindowText(m_field->get_name());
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
		CRect rect;
		CWnd* child;

		control->GetWindowRect(&removed_rect);
		ScreenToClient(&removed_rect);

		for (child = GetWindow(GW_CHILD); child; child = child->GetNextWindow())
		{
			if (child->GetSafeHwnd() != control->GetSafeHwnd())
			{
				child->GetWindowRect(&rect);
				ScreenToClient(&rect);
				if (rect.left >= removed_rect.right)
				{
					rect.OffsetRect(removed_rect.left - removed_rect.right, 0);
					child->MoveWindow(&rect);
				}
			}
		}

		GetWindowRect(&rect);
		GetParent()->ScreenToClient(&rect);
		rect.right += removed_rect.left - removed_rect.right;
		MoveWindow(&rect);
		control->DestroyWindow();
	}
}
