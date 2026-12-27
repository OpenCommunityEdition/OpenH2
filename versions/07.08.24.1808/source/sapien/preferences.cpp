/* ---------- headers */

#include "stdafx.h"
#include "sapien/preferences.h"

#include "math/real_math.h"
#include "sapien/autobackup_preferences.h"

/* ---------- code */

LRESULT CPreferencesDlg::OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	CString dialog_title;

	if (dialog_title.LoadString(IDS_PREFERENCES_TITLE))
	{
		SetWindowText(dialog_title);
	}

	m_tree.Attach(GetDlgItem(IDC_PREFERENCES_TREE));
	m_apply_button.Attach(GetDlgItem(IDC_PREFERENCES_APPLY));
	m_autobackup_page = new CPreferencesAutobackupDlg;
	m_autobackup_page->m_parent = this;
	m_tree.DeleteAllItems();

	CString option_name;

	if (option_name.LoadString(IDS_AUTOBACKUP))
	{
		m_autobackup_item = m_tree.InsertItem(option_name, TVI_ROOT, TVI_LAST);
	}
	m_tree.SelectItem(m_autobackup_item);
	m_page = NULL;

	BOOL success;

	OnSelectPage(WM_COMMAND, 0, m_hWnd, success);
	m_apply_button.EnableWindow(FALSE);
	ShowWindow(SW_SHOW);

	return 1;
}

void CPreferencesDlg::enable_apply()
{
	m_apply_button.EnableWindow(TRUE);
}

LRESULT CPreferencesDlg::OnClose(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	BOOL success;

	OnCancel(WM_COMMAND, 0, m_hWnd, success);

	return 1;
}

LRESULT CPreferencesDlg::OnSelectPage(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	if (m_page)
	{
		m_page->DestroyWindow();
	}

	CTreeItem selection = m_tree.GetSelectedItem();

	if (selection == m_autobackup_item)
	{
		m_autobackup_page->Create(m_hWnd);
		m_autobackup_page->MoveWindow(164, 6, 310, 320);
		m_autobackup_page->ShowWindow(SW_SHOW);
		m_page = m_autobackup_page;
	}

	return 1;
}

LRESULT CPreferencesDlg::OnOk(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	m_autobackup_page->apply();
	ShowWindow(SW_HIDE);
	DestroyWindow();

	return 1;
}

LRESULT CPreferencesDlg::OnCancel(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	ShowWindow(SW_HIDE);
	DestroyWindow();
	delete m_autobackup_page;

	return 0;
}

LRESULT CPreferencesDlg::OnApply(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	m_autobackup_page->apply();
	m_apply_button.EnableWindow(FALSE);

	return 1;
}
