#ifndef __TAG_SELECT_CUSTOM_LIST_DIALOG_H__
#define __TAG_SELECT_CUSTOM_LIST_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/resource.h"
#include "guerilla/tag_dependencies.h"

#include <deque>

/* ---------- types */

/* Nothing in guerilla.exe uses this class, so the linker removed it: only its CButton, its CListCtrl and
	its deque of tag descriptions are left. The rest follows tag_select_dialog and is a guess. */
class tag_select_custom_list_dialog : public CDialog
{
public:
	tag_select_custom_list_dialog(CWnd* parent = NULL);

	enum
	{
		IDD = IDD_TAG_SELECT
	};

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);
	virtual BOOL OnInitDialog();
	virtual void OnOK();

	DECLARE_MESSAGE_MAP()

	CButton m_ok_button;
	CListCtrl m_tag_list;

public:
	std::deque<c_tag_description> m_tags;
	std::deque<c_tag_description> m_selected_tags;
};

#endif // __TAG_SELECT_CUSTOM_LIST_DIALOG_H__
