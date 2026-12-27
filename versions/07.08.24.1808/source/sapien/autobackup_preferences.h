#ifndef __AUTOBACKUP_PREFERENCES_H__
#define __AUTOBACKUP_PREFERENCES_H__
#pragma once

/* ---------- headers */

#include "sapien/resource.h"

/* ---------- constants */

#define AUTOBACKUP_PREFERENCES_H "e:\\h2v\\main\\source\\architect\\sapien\\autobackup_preferences.h"

/* the dialog and its controls; the names are ours */
#define IDD_AUTOBACKUP_PREFERENCES 103
#define IDC_AUTOBACKUP_MAXIMUM_FILES 1129
#define IDC_AUTOBACKUP_MINUTES 1077
#define IDC_AUTOBACKUP_GROUP 1121
#define IDC_AUTOBACKUP_ENABLE 1122
#define IDC_AUTOBACKUP_FOLDER_LABEL 1124
#define IDC_AUTOBACKUP_FOLDER 1125
#define IDC_AUTOBACKUP_BROWSE 1126
#define IDC_AUTOBACKUP_USE_SCENARIO_FOLDER 1127
#define IDC_AUTOBACKUP_MINUTES_PREFIX 1130
#define IDC_AUTOBACKUP_MINUTES_SUFFIX 1131
#define IDC_AUTOBACKUP_MAXIMUM_FILES_PREFIX 1132
#define IDC_AUTOBACKUP_MAXIMUM_FILES_SUFFIX 1133

/* texts in sapien's resources */
#define IDS_AUTOBACKUP 129
#define IDS_PREFERENCES_TITLE 130
#define IDS_AUTOBACKUP_ENABLE 131
#define IDS_AUTOBACKUP_MAXIMUM_FILES_PREFIX 132
#define IDS_AUTOBACKUP_MAXIMUM_FILES_SUFFIX 133
#define IDS_AUTOBACKUP_MINUTES_PREFIX 134
#define IDS_AUTOBACKUP_MINUTES_SUFFIX 135
#define IDS_AUTOBACKUP_FOLDER_LABEL 136
#define IDS_AUTOBACKUP_USE_SCENARIO_FOLDER 137

/* ---------- types */

class CPreferencesDlg;

/* The page of the preferences about automatic backups. */
class CPreferencesAutobackupDlg : public CDialogImpl<CPreferencesAutobackupDlg>
{
public:
	enum { IDD = IDD_AUTOBACKUP_PREFERENCES };

	BEGIN_MSG_MAP(CPreferencesAutobackupDlg)
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
		MESSAGE_HANDLER(WM_DESTROY, OnDestroy)
		COMMAND_ID_HANDLER(IDC_AUTOBACKUP_ENABLE, OnEnable)
		COMMAND_ID_HANDLER(IDC_AUTOBACKUP_MINUTES, OnMinutes)
		COMMAND_ID_HANDLER(IDC_AUTOBACKUP_MAXIMUM_FILES, OnMaximumFiles)
		COMMAND_ID_HANDLER(IDC_AUTOBACKUP_USE_SCENARIO_FOLDER, OnUseScenarioFolder)
		COMMAND_ID_HANDLER(IDC_AUTOBACKUP_FOLDER, OnFolder)
		COMMAND_ID_HANDLER(IDC_AUTOBACKUP_BROWSE, OnBrowse)
	match_end_msg_map(AUTOBACKUP_PREFERENCES_H, 22)

	LRESULT OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled);
	LRESULT OnDestroy(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled);
	LRESULT OnEnable(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);
	LRESULT OnMinutes(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);
	LRESULT OnMaximumFiles(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);
	LRESULT OnUseScenarioFolder(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);
	LRESULT OnFolder(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);
	LRESULT OnBrowse(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);

	/* puts what the page shows into the options and saves them */
	bool apply();

	CWindow m_group;
	CButton m_enable_button;
	CStatic m_interval_prefix;
	CEdit m_interval_edit;
	CStatic m_interval_suffix;
	CStatic m_limit_prefix;
	CEdit m_limit_edit;
	CStatic m_limit_suffix;
	CStatic m_path_label;
	CButton m_use_path_button;
	CEdit m_path_edit;
	CButton m_browse_button;
	bool m_enable;
	bool m_use_path;
	wchar_t *m_path;
	unsigned int m_interval;
	bool m_use_limit;
	unsigned int m_limit;
	CPreferencesDlg *m_parent;
};

#endif // __AUTOBACKUP_PREFERENCES_H__
