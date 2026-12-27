#ifndef __TAG_SELECT_DIALOG_H__
#define __TAG_SELECT_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/resource.h"

#include <deque>

/* ---------- types */

class tag_select_dialog : public CDialog
{
public:
	tag_select_dialog(CWnd* parent = NULL);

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
	std::deque<long> m_tags;
};

#endif // __TAG_SELECT_DIALOG_H__
