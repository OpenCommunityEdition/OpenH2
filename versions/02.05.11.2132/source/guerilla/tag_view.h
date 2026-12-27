#ifndef __TAG_VIEW_H__
#define __TAG_VIEW_H__
#pragma once

/* ---------- headers */

#include "guerilla/resource.h"

/* ---------- types */

class field_dialog;
class field_information;
class tag_document;

class tag_view_interface
{
public:
	virtual BOOL create_children_recursive(field_information* first_field, CWnd* parent, CSize* size, CPoint* position, field_dialog** out_first_field_dialog);
	virtual CRect get_field_dialog_rect_recursive(field_dialog* first_field_dialog, CWnd* window);
	virtual void on_child_size_change(field_dialog* child, const CSize& old_size, const CSize& new_size);

protected:
	virtual void resize_self_on_child_size_change(const CSize& old_size, const CSize& new_size) = 0;
};

class tag_view :
	public CFormView,
	public tag_view_interface
{
	DECLARE_DYNCREATE(tag_view)

public:
	enum
	{
		IDD = IDD_TAG_VIEW
	};

	virtual ~tag_view();

	virtual void OnInitialUpdate();

protected:
	friend class FieldCButton;
	friend class FieldCComboBox;
	friend class FieldCEdit;

	tag_view();

	virtual void resize_self_on_child_size_change(const CSize& old_size, const CSize& new_size);

	tag_document* GetDocument() { return reinterpret_cast<tag_document*>(m_pDocument); }

	afx_msg void OnPageDown();
	afx_msg void OnPageUp();
	afx_msg void OnEndKey();
	afx_msg void OnHomeKey();
	afx_msg void OnNextTag();
	afx_msg void OnFocusChange(CWnd* window);
	afx_msg void OnSetFocus(CWnd* old_window);
	afx_msg void OnPaint();
	afx_msg void OnUpdateEditImportTag(CCmdUI* command_ui);
	afx_msg void OnEditImportTag();
	afx_msg void OnUpdateEditUndo(CCmdUI* command_ui);
	afx_msg void OnEditUndo();
	afx_msg void OnUpdateEditRedo(CCmdUI* command_ui);
	afx_msg void OnEditRedo();
	afx_msg void OnUpdateShowBlockSizes(CCmdUI* command_ui);
	afx_msg void OnShowBlockSizes();
	afx_msg void OnFileGetTagReport();

	DECLARE_MESSAGE_MAP()

	field_dialog* m_first_field_dialog;
	CSize m_size;
	BOOL m_scroll_to_focus;
};

#endif // __TAG_VIEW_H__
