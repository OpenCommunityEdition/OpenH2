/* ---------- headers */

#include "stdafx.h"

#include <xboxdbg.h>

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "guerilla/guerilla_application.h"
#include "guerilla/remote_console_dialog.h"
#include "guerilla/structured_resource.h"
#include "guerilla/structured_resource_windows.h"
#include "networking/tools/remote_command.h"

/* ---------- constants */

enum
{
	k_remote_console_port = 23,
	k_maximum_command_history = 31,
	k_minimum_remote_console_size = 64,
	k_remote_console_margin = 4
};

/* ---------- message map */

IMPLEMENT_DYNAMIC(c_remote_console_dialog, CDialog)

BEGIN_MESSAGE_MAP(c_remote_console_dialog, CDialog)
	ON_WM_SIZE()
	ON_WM_SIZING()
	ON_WM_CLOSE()
END_MESSAGE_MAP()

/* ---------- code */

c_remote_console_dialog::~c_remote_console_dialog()
{
}

bool c_remote_console_dialog::connect()
{
	bool xbox_connected = check_xbox_connection(m_choose_xbox);

	m_choose_xbox = false;

	if (xbox_connected && !m_connected && !m_connecting)
	{
		unsigned long address;

		if (DmGetAltAddress(&address) == XBDM_NOERR)
		{
			char address_string[256];

			csnzprintf(address_string, sizeof(address_string), "%d.%d.%d.%d", (address >> 24) & 0xff, (address >> 16) & 0xff, (address >> 8) & 0xff, address & 0xff);
			Connect(address_string, k_remote_console_port);
		}
	}

	return xbox_connected;
}

void c_remote_console_dialog::OnCancel()
{
	ShowWindow(SW_HIDE);
}

void c_remote_console_dialog::OnClose()
{
	OnCancel();
}

void c_remote_console_dialog::OnConnect(int error_code)
{
	m_connected = error_code == 0;
	m_connecting = false;
}

void c_remote_console_dialog::OnClose(int error_code)
{
	m_connected = false;
	m_connecting = false;
	m_choose_xbox = true;
}

c_remote_console_dialog::c_remote_console_dialog(CWnd* parent) :
	m_choose_xbox(false),
	m_connecting(false),
	m_connected(false)
{
	CHARFORMAT cf;

	static_cast<CDialog*>(this)->Create(MAKEINTRESOURCE(IDD), parent);

	m_command_info.cbSize = sizeof(m_command_info);
	GetComboBoxInfo(m_command.m_hWnd, &m_command_info);

	cf.cbSize = sizeof(cf);
	m_output.SendMessage(EM_GETCHARFORMAT, SCF_DEFAULT, (LPARAM)&cf);
	cf.dwMask &= ~CFM_COLOR;
	csstrnzcpy(cf.szFaceName, "courier", sizeof(cf.szFaceName));
	m_output.SendMessage(EM_SETCHARFORMAT, SCF_ALL, (LPARAM)&cf);

	if (CAsyncSocket::Create(0, SOCK_STREAM, FD_READ | FD_WRITE | FD_OOB | FD_ACCEPT | FD_CONNECT | FD_CLOSE, NULL))
	{
		AsyncSelect(FD_READ | FD_WRITE | FD_OOB | FD_CONNECT | FD_CLOSE);
	}
}

void c_remote_console_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	CDialog::DoDataExchange(data_exchange);
	DDX_Control(data_exchange, IDC_REMOTE_CONSOLE_OUTPUT, m_output);
	DDX_Control(data_exchange, IDC_REMOTE_CONSOLE_COMMAND, m_command);
	DDX_Control(data_exchange, IDC_REMOTE_CONSOLE_COMMAND_LABEL, m_command_label);
}

/* The output follows the new text unless something is selected or the user reads another part of it. */
void c_remote_console_dialog::print(char const* text)
{
	CSingleLock output_lock(&m_output_section, TRUE);
	CHARRANGE current_cr;
	CHARRANGE cr = { -1, -2 };
	WORD selection_type = m_output.GetSelectionType();
	long text_length = m_output.GetWindowTextLength();

	m_output.GetSel(current_cr);
	m_output.SetSel(cr);
	m_output.ReplaceSel(text);

	if (selection_type == SEL_EMPTY && (current_cr.cpMin == text_length || GetFocus()->GetSafeHwnd() != m_output.GetSafeHwnd()))
	{
		m_output.SendMessage(WM_VSCROLL, SB_BOTTOM);
	}
	else
	{
		m_output.SetSel(current_cr);
	}

	SendDlgItemMessage(IDC_REMOTE_CONSOLE_OUTPUT, EM_SCROLLCARET);
}

void c_remote_console_dialog::OnSize(UINT type, int width, int height)
{
	CDialog::OnSize(type, width, height);

	if (m_command.GetSafeHwnd())
	{
		HDWP positions = BeginDeferWindowPos(3);
		CRect rcCmd;
		CRect rcStaticCmd;
		CRect rcOut;

		m_command.GetWindowRect(&rcCmd);
		ScreenToClient(&rcCmd);

		int command_height = rcCmd.Height();
		int command_width = width - rcCmd.left - k_remote_console_margin;
		int command_top = height - command_height - k_remote_console_margin;

		DeferWindowPos(positions, m_command.GetSafeHwnd(), NULL, rcCmd.left, command_top, command_width, command_height, SWP_NOZORDER);

		m_command_label.GetWindowRect(&rcStaticCmd);
		ScreenToClient(&rcStaticCmd);
		DeferWindowPos(positions, m_command_label.GetSafeHwnd(), NULL, k_remote_console_margin, command_top + (command_height - rcStaticCmd.Height()) / 2 - 1, 0, 0, SWP_NOSIZE | SWP_NOZORDER);

		m_output.GetWindowRect(&rcOut);
		ScreenToClient(&rcOut);

		int output_width = width - rcOut.left - k_remote_console_margin;
		int output_height = command_top - rcOut.top - k_remote_console_margin;

		DeferWindowPos(positions, m_output.GetSafeHwnd(), NULL, 0, 0, output_width, output_height, SWP_NOMOVE | SWP_NOZORDER);

		EndDeferWindowPos(positions);
	}
}

void c_remote_console_dialog::OnSizing(UINT side, LPRECT rect)
{
	if (rect->right - rect->left < k_minimum_remote_console_size)
	{
		if (side == WMSZ_BOTTOMLEFT || side == WMSZ_LEFT || side == WMSZ_TOPLEFT)
		{
			rect->left = rect->right - k_minimum_remote_console_size;
		}
		else
		{
			rect->right = rect->left + k_minimum_remote_console_size;
		}
	}

	if (rect->bottom - rect->top < k_minimum_remote_console_size)
	{
		if (side == WMSZ_TOP || side == WMSZ_TOPLEFT || side == WMSZ_TOPRIGHT)
		{
			rect->top = rect->bottom - k_minimum_remote_console_size;
		}
		else
		{
			rect->bottom = rect->top + k_minimum_remote_console_size;
		}
	}

	CDialog::OnSizing(side, rect);
}

void c_remote_console_dialog::OnReceive(int error_code)
{
	char buffer[1024 + 1];
	unsigned long length = Receive(buffer, 1024);

	if (length != SOCKET_ERROR)
	{
		buffer[MIN(1024, length)] = 0;
		print(buffer);
	}
}

void c_remote_console_dialog::execute_command()
{
	CString combo_text;

	m_command.GetWindowText(combo_text);

	if (!combo_text.IsEmpty() && connect() && remote_hs_expression_send(combo_text))
	{
		int history_index = m_command.FindStringExact(0, combo_text);

		if (history_index != CB_ERR)
		{
			m_command.DeleteString(history_index);
		}

		while (m_command.GetCount() > k_maximum_command_history)
		{
			m_command.DeleteString(m_command.GetCount() - 1);
		}

		m_command.InsertString(0, combo_text);
		m_command.SetWindowText("");
	}
}

void c_remote_console_dialog::OnOK()
{
	if (GetFocus()->GetSafeHwnd() == m_command_info.hwndItem)
	{
		execute_command();
	}
}

void c_remote_console_dialog::save_preferences(structured_resource_node& node) const
{
	try
	{
		structured_resource_node& console_node = node["REMOTE_CON"];
		WINDOWPLACEMENT window_placement;

		GetWindowPlacement(&window_placement);

		if (!IsWindowVisible())
		{
			window_placement.showCmd = SW_HIDE;
		}

		console_node["WINDOWPLACEMENT"] << window_placement;

		for (int command_index = 0, command_count = m_command.GetCount(); command_index < command_count; command_index++)
		{
			CString command_text;

			m_command.GetLBText(command_index, command_text);
			*console_node.add_child("COMMAND_HISTORY") << command_text;
		}
	}
	catch (...)
	{
		error(_error_silent, "couldn't save preferences");
	}
}

void c_remote_console_dialog::load_preferences(structured_resource_node const& node)
{
	try
	{
		structured_resource_node const& console_node = node["REMOTE_CON"];
		structured_resource_node::const_iterator command_prefs = console_node.get_first_child("COMMAND_HISTORY");
		WINDOWPLACEMENT window_placement;

		try
		{
			console_node["WINDOWPLACEMENT"] >> window_placement;
			SetWindowPlacement(&window_placement);
		}
		catch (...)
		{
		}

		m_command.ResetContent();

		for (; command_prefs; ++command_prefs)
		{
			CString command_text;

			*command_prefs >> command_text;
			m_command.AddString(command_text);
		}
	}
	catch (...)
	{
	}
}
