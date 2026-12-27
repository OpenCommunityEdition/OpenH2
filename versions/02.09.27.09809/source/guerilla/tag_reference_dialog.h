#ifndef __TAG_REFERENCE_DIALOG_H__
#define __TAG_REFERENCE_DIALOG_H__
#pragma once

/* ---------- headers */

#include "guerilla/FieldCButton.h"
#include "guerilla/FieldCEdit.h"
#include "guerilla/field_dialog_named.h"
#include "guerilla/resource.h"
#include "guerilla/tag_information.h"

/* ---------- constants */

enum
{
	MAXIMUM_TAG_REFERENCE_PATH_LENGTH = 256
};

/* ---------- types */

class tag_reference_dialog;
struct tag_group;
struct tag_reference;
struct tag_reference_definition;

class c_tag_reference_edit : public FieldCEdit
{
public:
	c_tag_reference_edit(tag_reference_dialog* dialog) :
		m_dialog(dialog)
	{
	}

	afx_msg LRESULT OnCopy(WPARAM wparam, LPARAM lparam);
	afx_msg void OnChar(UINT character, UINT repeat_count, UINT flags);
	afx_msg LRESULT OnPaste(WPARAM wparam, LPARAM lparam);

protected:
	DECLARE_MESSAGE_MAP()

	tag_reference_dialog* m_dialog;
};

class tag_reference_dialog : public field_dialog_named
{
	DECLARE_DYNCREATE(tag_reference_dialog)

public:
	enum
	{
		IDD = IDD_TAG_REFERENCE
	};

	tag_reference_dialog();

	virtual int create(CWnd* parent, field_information* field_info);
	virtual void enable_control(CWnd* window);

	void on_reference_copy();
	void on_reference_paste();
	CString get_reference_string();

	afx_msg void OnBnClickedTagReferenceImport();

protected:
	virtual void DoDataExchange(CDataExchange* data_exchange);

	short build_groups(short maximum_group_count, const tag_group** const groups);

	afx_msg void OnBrowse();
	afx_msg void OnOpen();
	afx_msg HBRUSH OnCtlColor(CDC* dc, CWnd* window, UINT control_color);
	afx_msg void OnTagReferenceClear();
	afx_msg BOOL OnToolTipNotify(UINT id, NMHDR* header, LRESULT* result);

	DECLARE_MESSAGE_MAP()

	CButton m_clear;
	c_tag_reference_edit m_reference;
	FieldCButton m_browse;
	FieldCButton m_open;
	FieldCButton m_import;
	/* the name with the extension; the edit box shows as much of it as it has room for */
	char m_path_text[MAXIMUM_TAG_REFERENCE_PATH_LENGTH];
};

#endif // __TAG_REFERENCE_DIALOG_H__
