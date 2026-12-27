/* ---------- headers */

#include "stdafx.h"
#include "sapien/autobackup_preferences.h"

#include "math/real_math.h"
#include "sapien/preferences.h"
#include "sapien/sapien_autobackup.h"

#include <shlobj.h>

/* ---------- code */

LRESULT CPreferencesAutobackupDlg::OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	m_group.Attach(GetDlgItem(IDC_AUTOBACKUP_GROUP));
	m_enable_button.Attach(GetDlgItem(IDC_AUTOBACKUP_ENABLE));
	m_interval_prefix.Attach(GetDlgItem(IDC_AUTOBACKUP_MINUTES_PREFIX));
	m_interval_edit.Attach(GetDlgItem(IDC_AUTOBACKUP_MINUTES));
	m_interval_suffix.Attach(GetDlgItem(IDC_AUTOBACKUP_MINUTES_SUFFIX));
	m_limit_prefix.Attach(GetDlgItem(IDC_AUTOBACKUP_MAXIMUM_FILES_PREFIX));
	m_limit_edit.Attach(GetDlgItem(IDC_AUTOBACKUP_MAXIMUM_FILES));
	m_limit_suffix.Attach(GetDlgItem(IDC_AUTOBACKUP_MAXIMUM_FILES_SUFFIX));
	m_path_label.Attach(GetDlgItem(IDC_AUTOBACKUP_FOLDER_LABEL));
	m_use_path_button.Attach(GetDlgItem(IDC_AUTOBACKUP_USE_SCENARIO_FOLDER));
	m_path_edit.Attach(GetDlgItem(IDC_AUTOBACKUP_FOLDER));
	m_browse_button.Attach(GetDlgItem(IDC_AUTOBACKUP_BROWSE));

	CString resource_string;

	if (resource_string.LoadString(IDS_AUTOBACKUP))
	{
		m_group.SetWindowText(resource_string);
	}
	if (resource_string.LoadString(IDS_AUTOBACKUP_ENABLE))
	{
		m_enable_button.SetWindowText(resource_string);
	}
	if (resource_string.LoadString(IDS_AUTOBACKUP_MINUTES_PREFIX))
	{
		m_interval_prefix.SetWindowText(resource_string);
	}
	if (resource_string.LoadString(IDS_AUTOBACKUP_MINUTES_SUFFIX))
	{
		m_interval_suffix.SetWindowText(resource_string);
	}
	if (resource_string.LoadString(IDS_AUTOBACKUP_MAXIMUM_FILES_PREFIX))
	{
		m_limit_prefix.SetWindowText(resource_string);
	}
	if (resource_string.LoadString(IDS_AUTOBACKUP_MAXIMUM_FILES_SUFFIX))
	{
		m_limit_suffix.SetWindowText(resource_string);
	}
	if (resource_string.LoadString(IDS_AUTOBACKUP_FOLDER_LABEL))
	{
		m_path_label.SetWindowText(resource_string);
	}
	if (resource_string.LoadString(IDS_AUTOBACKUP_USE_SCENARIO_FOLDER))
	{
		m_use_path_button.SetWindowText(resource_string);
	}

	s_sapien_autobackup_options *options = sapien_autobackup_get_options();

	if (options)
	{
		wchar_t buffer[20];
		BOOL handled;

		m_enable = options->enable;
		m_interval = options->interval;
		m_use_limit = options->use_limit;
		m_limit = options->limit;
		m_use_path = options->use_path;
		m_path = new wchar_t[MAX_PATH];
		if (m_path)
		{
			wcscpy_s(m_path, MAX_PATH, options->path);
		}

		m_enable_button.SetCheck(m_enable);
		_itow_s(m_interval, buffer, 10);
		m_interval_edit.SetWindowText(buffer);
		_itow_s(m_limit, buffer, 10);
		m_limit_edit.SetWindowText(buffer);
		m_use_path_button.SetCheck(m_use_path);
		m_path_edit.SetWindowText(m_path);

		OnEnable(WM_COMMAND, IDC_AUTOBACKUP_ENABLE, m_hWnd, handled);
		OnUseScenarioFolder(WM_COMMAND, IDC_AUTOBACKUP_ENABLE, m_hWnd, handled);
	}

	return 1;
}

LRESULT CPreferencesAutobackupDlg::OnDestroy(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	delete[] m_path;

	return 1;
}

LRESULT CPreferencesAutobackupDlg::OnEnable(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	m_enable = m_enable_button.GetCheck() != 0;

	m_interval_prefix.EnableWindow(m_enable);
	m_interval_edit.EnableWindow(m_enable);
	m_interval_suffix.EnableWindow(m_enable);
	m_limit_prefix.EnableWindow(m_enable);
	m_limit_edit.EnableWindow(m_enable);
	m_limit_suffix.EnableWindow(m_enable);
	m_path_label.EnableWindow(m_enable);
	m_use_path_button.EnableWindow(FALSE);
	m_path_edit.EnableWindow(m_enable && !m_use_path);
	m_browse_button.EnableWindow(m_enable && !m_use_path);
	m_parent->enable_apply();

	return 1;
}

LRESULT CPreferencesAutobackupDlg::OnMinutes(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	BOOL conversion_success;
	unsigned int interval = GetDlgItemInt(IDC_AUTOBACKUP_MINUTES, &conversion_success, FALSE);

	if (conversion_success)
	{
		m_interval = interval;
	}
	m_parent->enable_apply();

	return 1;
}

LRESULT CPreferencesAutobackupDlg::OnMaximumFiles(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	BOOL conversion_success;
	unsigned int limit = GetDlgItemInt(IDC_AUTOBACKUP_MAXIMUM_FILES, &conversion_success, FALSE);

	if (conversion_success)
	{
		m_limit = limit;
	}
	m_parent->enable_apply();

	return 1;
}

LRESULT CPreferencesAutobackupDlg::OnUseScenarioFolder(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	m_use_path = m_use_path_button.GetCheck() != 0;

	m_path_edit.EnableWindow(!m_use_path);
	m_browse_button.EnableWindow(!m_use_path);

	if (m_use_path)
	{
		s_sapien_autobackup_options *options = sapien_autobackup_get_options();

		if (options)
		{
			sapien_autobackup_reset_path();
			wcscpy_s(m_path, MAX_PATH, options->path);
			m_path_edit.SetWindowText(m_path);
		}
	}
	m_parent->enable_apply();

	return 1;
}

LRESULT CPreferencesAutobackupDlg::OnFolder(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	GetDlgItemText(IDC_AUTOBACKUP_FOLDER, m_path, MAX_PATH);
	m_parent->enable_apply();

	return 1;
}

LRESULT CPreferencesAutobackupDlg::OnBrowse(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
{
	s_sapien_autobackup_options *options = sapien_autobackup_get_options();

	if (options)
	{
		CString browsed_path;
		BROWSEINFO folder_info = { 0 };

		folder_info.lpszTitle = L"Auto-Backup Folder";

		LPITEMIDLIST item = SHBrowseForFolder(&folder_info);

		if (item)
		{
			SHGetPathFromIDList(item, browsed_path.GetBuffer(MAX_PATH));
			browsed_path.ReleaseBuffer();

			int index = browsed_path.Find(L"\\tags\\");

			if (index != -1)
			{
				wcscpy_s(m_path, MAX_PATH, browsed_path);
				m_path_edit.SetWindowText(m_path);
				m_parent->enable_apply();
			}
			else
			{
				MessageBox(L"Not a valid tags folder", L"Autobackup Error", MB_OK);
			}
		}
	}

	return 1;
}

bool CPreferencesAutobackupDlg::apply()
{
	s_sapien_autobackup_options *options = sapien_autobackup_get_options();

	if (options)
	{
		options->enable = m_enable;
		options->interval = m_interval;
		options->use_limit = m_use_limit;
		options->limit = m_limit;
		options->use_path = m_use_path;
		wcscpy_s(options->path, MAX_PATH, m_path);
		sapien_autobackup_save_options();

		return true;
	}

	return false;
}
