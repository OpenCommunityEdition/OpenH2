#ifndef __TAG_SELECT_CUSTOM_LIST_DIALOG_H__
#define __TAG_SELECT_CUSTOM_LIST_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/resource.h"
#include "guerilla/tag_dependencies.h"

#include <deque>

/* ---------- types */

/* Like tag_select_dialog, but for any tags, open or not. In guerilla of 2004 the linker removed most of it, that of 2007 has all.
	Only the name of the class is known; those of its members follow tag_select_dialog. */
class tag_select_custom_list_dialog : public CDialog
{
public:
	tag_select_custom_list_dialog(const std::deque<c_tag_description>& tags, CWnd* parent = NULL);

	enum
	{
		IDD = IDD_TAG_SELECT
	};

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);
	virtual BOOL OnInitDialog();
	virtual void OnOK();

	afx_msg void OnItemchangedTagList(NMHDR* header, LRESULT* result);

	DECLARE_MESSAGE_MAP()

	CButton m_ok_button;
	CListCtrl m_tag_list;

public:
	/* OnOK removes those that the user unchecked */
	std::deque<c_tag_description> m_tags;
};

#endif // __TAG_SELECT_CUSTOM_LIST_DIALOG_H__
