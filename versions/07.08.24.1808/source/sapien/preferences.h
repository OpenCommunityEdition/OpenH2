#ifndef __PREFERENCES_H__
#define __PREFERENCES_H__
#pragma once

/* ---------- headers */

#include "sapien/resource.h"

/* ---------- constants */

#define PREFERENCES_H "e:\\h2v\\main\\source\\architect\\sapien\\preferences.h"

/* ---------- types */

class CPreferencesAutobackupDlg;

/* The dialog with the preferences: a tree on the left, the page of the selected item on the right. */
class CPreferencesDlg : public CDialogImpl<CPreferencesDlg>
{
public:
	enum { IDD = IDD_PREFERENCES };

	BEGIN_MSG_MAP(CPreferencesDlg)
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
		MESSAGE_HANDLER(WM_CLOSE, OnClose)
		COMMAND_ID_HANDLER(IDC_PREFERENCES_TREE, OnSelectPage)
		COMMAND_ID_HANDLER(IDC_PREFERENCES_OK, OnOk)
		COMMAND_ID_HANDLER(IDC_PREFERENCES_CANCEL, OnCancel)
		COMMAND_ID_HANDLER(IDC_PREFERENCES_APPLY, OnApply)
	match_end_msg_map(PREFERENCES_H, 29)

	LRESULT OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled);
	LRESULT OnClose(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled);
	LRESULT OnSelectPage(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);
	LRESULT OnOk(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);
	LRESULT OnCancel(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);
	LRESULT OnApply(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);

	void enable_apply();

	CTreeViewCtrlEx m_tree;
	CTreeItem m_autobackup_item;
	CButton m_apply_button;
	CPreferencesAutobackupDlg *m_autobackup_page;
	/* the page that is shown */
	CWindow *m_page;
};

#endif // __PREFERENCES_H__
