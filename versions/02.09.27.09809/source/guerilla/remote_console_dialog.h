#ifndef __REMOTE_CONSOLE_DIALOG_H__
#define __REMOTE_CONSOLE_DIALOG_H__
#pragma once

/* ---------- headers */

#include <afxmt.h>
#include <winsock2.h>
#include <ws2tcpip.h>

/* The Platform SDK of Visual C++ 7.0 does not have these names yet, which the headers of MFC 7.1 use. */
#ifndef GetAddrInfo
typedef struct addrinfo ADDRINFOT;
#define GetAddrInfo getaddrinfo
#define FreeAddrInfo freeaddrinfo
#endif

#include <afxsock.h>

#include "guerilla/resource.h"

/* ---------- types */

class structured_resource_node;

/* Sends script expressions to the game on the Xbox and shows what the console of the game prints. */
class c_remote_console_dialog : public CDialog, public CAsyncSocket
{
	DECLARE_DYNAMIC(c_remote_console_dialog)

public:
	c_remote_console_dialog(CWnd* parent = NULL);
	virtual ~c_remote_console_dialog();

	enum
	{
		IDD = IDD_REMOTE_CONSOLE
	};

	void save_preferences(structured_resource_node& node) const;
	void load_preferences(structured_resource_node const& node);

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);
	virtual void OnOK();
	virtual void OnCancel();

	virtual void OnReceive(int error_code);
	virtual void OnConnect(int error_code);
	virtual void OnClose(int error_code);

	afx_msg void OnSize(UINT type, int width, int height);
	afx_msg void OnSizing(UINT side, LPRECT rect);
	afx_msg void OnClose();

	DECLARE_MESSAGE_MAP()

private:
	bool connect();
	void print(char const* text);
	void execute_command();

	CRichEditCtrl m_output;
	CStatic m_command_label;
	CComboBox m_command;
	COMBOBOXINFO m_command_info;
	CCriticalSection m_output_section;
	long unknown_1BC;
	bool m_choose_xbox;
	bool m_connecting;
	bool m_connected;
};

#endif // __REMOTE_CONSOLE_DIALOG_H__
