#ifndef __VALIDATION_H__
#define __VALIDATION_H__
#pragma once

/* ---------- headers */

#include "sapien/ide_window_config.h"
#include "sapien/resource.h"

/* ---------- constants */

#define VALIDATION_H "e:\\h2v\\main\\source\\architect\\sapien\\validation.h"

/* ---------- types */

/* The window with the warnings about the map. */
class CWarningDlg : public CDialogImpl<CWarningDlg>, public CDialogResize<CWarningDlg>, public CIDEWindowConfig
{
public:
	enum { IDD = IDD_WARNINGS };

	CWarningDlg() :
		CIDEWindowConfig(L"warnings_window_rect")
	{
	}

	~CWarningDlg()
	{
		if (m_hWnd)
		{
			DestroyWindow();
		}
		m_hWnd = NULL;
	}

	BEGIN_DLGRESIZE_MAP(CWarningDlg)
		DLGRESIZE_CONTROL(IDOK, DLSZ_MOVE_X | DLSZ_MOVE_Y)
		DLGRESIZE_CONTROL(IDC_WARNINGS, DLSZ_SIZE_X | DLSZ_SIZE_Y)
		DLGRESIZE_CONTROL(IDC_WARNINGS_STATUS, DLSZ_SIZE_X | DLSZ_MOVE_Y)
	END_DLGRESIZE_MAP()

	BEGIN_MSG_MAP(CWarningDlg)
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
		MESSAGE_HANDLER(WM_DESTROY, OnDestroy)
		COMMAND_ID_HANDLER(IDOK, OnCloseCommand)
		COMMAND_ID_HANDLER(IDCANCEL, OnCloseCommand)
		CHAIN_MSG_MAP(CDialogResize<CWarningDlg>)
	match_end_msg_map(VALIDATION_H, 59)

	LRESULT OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		DlgResize_Init();
		m_warnings.Attach(GetDlgItem(IDC_WARNINGS));
		m_status.Attach(GetDlgItem(IDC_WARNINGS_STATUS));
		load_window_pref(*this);
		ShowWindow(SW_HIDE);

		return TRUE;
	}

	LRESULT OnCloseCommand(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		save_window_pref(*this);
		ShowWindow(SW_HIDE);

		return 0;
	}

	/* This window has no parent whose coordinates count. */
	void save_window_pref(HWND window)
	{
		CRect rect;

		::GetWindowRect(window, &rect);
		editor_set_registry_data(m_registry_name, rect);
	}

	LRESULT OnDestroy(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		save_window_pref(*this);

		return 0;
	}

	CTreeViewCtrlEx m_warnings;
	CStatic m_status;
};

/* ---------- prototypes */

bool validate_scenario_and_show_warnings(struct scenario *scenario, CWarningDlg *dialog);

#endif // __VALIDATION_H__
