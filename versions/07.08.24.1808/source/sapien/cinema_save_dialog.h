#ifndef __CINEMA_SAVE_DIALOG_H__
#define __CINEMA_SAVE_DIALOG_H__
#pragma once

/* ---------- headers */

#include "sapien/resource.h"

/* ---------- types */

/* Asks for the name of something new that is about to be saved. */
class CCinemaSaveDlg : public CDialogImpl<CCinemaSaveDlg>, public CWinDataExchange<CCinemaSaveDlg>
{
public:
	enum
	{
		IDD = IDD_CINEMA_SAVE
	};

	BEGIN_MSG_MAP(CCinemaSaveDlg)
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
		COMMAND_ID_HANDLER(ID_APP_ABOUT, OnAppAbout)
		COMMAND_ID_HANDLER(IDOK, OnOK)
		COMMAND_ID_HANDLER(IDCANCEL, OnCancel)
	match_end_msg_map("e:\\h2v\\main\\source\\h2sapien\\cinema_save_dialog.h", 16)

	BEGIN_DDX_MAP(CCinemaSaveDlg)
		DDX_TEXT(IDC_CINEMA_NAME, m_name)
	END_DDX_MAP()

	LRESULT OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		CenterWindow();
		SetWindowText("Save " + m_type + "?");

		HICON hIcon = (HICON)::LoadImage(_Module.GetResourceInstance(), MAKEINTRESOURCE(IDI_SAPIEN), IMAGE_ICON, ::GetSystemMetrics(SM_CXICON), ::GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR);
		SetIcon(hIcon, TRUE);

		HICON hIconSmall = (HICON)::LoadImage(_Module.GetResourceInstance(), MAKEINTRESOURCE(IDI_SAPIEN), IMAGE_ICON, ::GetSystemMetrics(SM_CXSMICON), ::GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR);
		SetIcon(hIconSmall, FALSE);

		DoDataExchange(FALSE);

		return TRUE;
	}

	LRESULT OnAppAbout(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		CSimpleDialog<IDD_ABOUTBOX, FALSE> dlg;

		dlg.DoModal();

		return 0;
	}

	LRESULT OnOK(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		if (DoDataExchange(TRUE))
		{
			EndDialog(wID);
		}

		return 0;
	}

	LRESULT OnCancel(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		EndDialog(wID);

		return 0;
	}

	CString m_name;
	CString m_type;
};

#endif // __CINEMA_SAVE_DIALOG_H__
