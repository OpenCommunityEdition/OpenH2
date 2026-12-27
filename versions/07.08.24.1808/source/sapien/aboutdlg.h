#ifndef __ABOUTDLG_H__
#define __ABOUTDLG_H__
#pragma once

/* ---------- headers */

#include "sapien/resource.h"

/* ---------- constants */

#define ABOUTDLG_H "e:\\h2v\\main\\source\\h2sapien\\aboutdlg.h"

/* ---------- types */

class CAboutDlg : public CDialogImpl<CAboutDlg>
{
public:
	enum
	{
		IDD = IDD_ABOUTBOX
	};

	BEGIN_MSG_MAP(CAboutDlg)
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
		COMMAND_ID_HANDLER(IDOK, OnCloseCmd)
		COMMAND_ID_HANDLER(IDCANCEL, OnCloseCmd)
	match_end_msg_map(ABOUTDLG_H, 17)

	LRESULT OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		CenterWindow(GetParent());

		return TRUE;
	}

	LRESULT OnCloseCmd(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		EndDialog(wID);

		return 0;
	}
};

#endif // __ABOUTDLG_H__
