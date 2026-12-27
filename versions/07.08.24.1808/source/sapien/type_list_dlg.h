#ifndef __TYPE_LIST_DLG_H__
#define __TYPE_LIST_DLG_H__
#pragma once

/* ---------- headers */

#include "sapien/resource.h"
#include "objects/object_scenario_definitions.h"
#include "toolbox/tag_helpers.h"

/* ---------- constants */

#define TYPE_LIST_DLG_H "e:\\h2v\\main\\source\\h2sapien\\type_list_dlg.h"

/* ---------- types */

/* The list of the tags in a palette of the scenario: a dialog of its own, or a page of CScenarioTypeListDlg. */
class CTypeListDlg : public CDialogImpl<CTypeListDlg>, public CMessageFilter
{
public:
	CTypeListDlg(tag_block &new_palette, char const *new_extension, unsigned long new_tag_group, int new_dialog_id);
	CTypeListDlg();

	void initialize(tag_block &new_palette, char const *new_extension, unsigned long new_tag_group, int new_dialog_id);

	INT_PTR DoModal(HWND hWndParent = ::GetActiveWindow(), LPARAM dwInitParam = NULL);
	BOOL EndDialog(int nRetCode);
	HWND Create(HWND hWndParent, LPARAM dwInitParam = NULL);

	void refresh_list(bool create_columns);

	virtual BOOL PreTranslateMessage(MSG *pMsg);

	BEGIN_MSG_MAP(CTypeListDlg)
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
		MESSAGE_HANDLER(WM_SHOWWINDOW, OnShowWindow)
		NOTIFY_CODE_HANDLER(NM_SETFOCUS, OnSetFocus)
		COMMAND_ID_HANDLER(IDOK, OnCloseCmd)
		COMMAND_ID_HANDLER(IDCANCEL, OnCloseCmd)
		COMMAND_ID_HANDLER(IDC_ADD_TYPE, OnAddType)
		COMMAND_ID_HANDLER(IDC_EDIT_TYPE, OnEditType)
		COMMAND_ID_HANDLER(IDC_DELETE_TYPE, OnDeleteType)
	match_end_msg_map(TYPE_LIST_DLG_H, 37)

	LRESULT OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled);
	LRESULT OnShowWindow(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled);
	LRESULT OnCloseCmd(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);
	LRESULT OnAddType(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);
	LRESULT OnDeleteType(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled);

	LRESULT OnSetFocus(int idCtrl, NMHDR *pnmh, BOOL &bHandled)
	{
		if (unknown_138 != NONE)
		{
			refresh_list(false);
		}

		return 0;
	}

	LRESULT OnEditType(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		return 0;
	}

	void add_selected_tags_to_palette(OPENFILENAME const &ofn);

	static UINT CALLBACK OFNHookProc(HWND hdlg, UINT uiMsg, WPARAM wParam, LPARAM lParam);

	int IDD;
	tag_block_wrapper<scenario_object_palette_entry> palette;
	char const *extension;
	char directory[MAX_PATH];
	unsigned long tag_group;
	short unknown_138;
};

#endif // __TYPE_LIST_DLG_H__
