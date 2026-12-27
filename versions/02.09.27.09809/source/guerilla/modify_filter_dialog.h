#ifndef __MODIFY_FILTER_DIALOG_H__
#define __MODIFY_FILTER_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/resource.h"
#include "guerilla/tag_filter.h"

#include <vector>

/* ---------- types */

class modify_filter_dialog : public CDialog
{
public:
	modify_filter_dialog(CWnd *parent = NULL);

	virtual BOOL PreTranslateMessage(MSG *message);

	enum
	{
		IDD = IDD_MODIFY_FILTER
	};

	CListCtrl filter_list;
	CListCtrl tag_list;
	CButton delete_button;
	CButton add_button;
	std::vector<tag_filter> filters;

protected:
	virtual void DoDataExchange(CDataExchange *data_exchange);
	virtual BOOL OnInitDialog();
	virtual void OnOK();

	void save_tag_selection(long filter_index);

	afx_msg void OnItemchangedTagList(NMHDR *notification, LRESULT *result);
	afx_msg void OnSize(UINT type, int width, int height);
	afx_msg void OnItemchangedFilterList(NMHDR *notification, LRESULT *result);
	afx_msg void OnFiltersActivate();
	afx_msg void OnTagsActivate();
	afx_msg void OnAddFilter();
	afx_msg void OnDeleteFilter();
	afx_msg void OnEndlabeleditFilterList(NMHDR *notification, LRESULT *result);

	DECLARE_MESSAGE_MAP()
};

#endif // __MODIFY_FILTER_DIALOG_H__
