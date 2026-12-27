#ifndef __INPLACEEDITLIST_H__
#define __INPLACEEDITLIST_H__
#pragma once

// a list box with two columns, whose second column is edited in place; based on CInPlaceList of the MFC Grid Control:
//
// Written by Chris Maunder <cmaunder@mail.com>
// Copyright (c) 1998-2000. All Rights Reserved.
//
// The code contained in this file is based on the original
// CInPlaceList from http://www.codeguru.com/listview
//
// This code may be used in compiled form in any way you desire. This
// file may be redistributed unmodified by any means PROVIDING it is
// not sold for profit without the authors written consent, and
// providing that this notice and the authors name is included. If
// the source code in  this file is used in any commercial application
// then acknowledgement must be made to the author of this file
// (in whatever form you wish).
//
// This file is provided "as is" with no expressed or implied warranty.
// The author accepts no liability for any damage/loss of business that
// this product may cause.
//
// Expect bugs!
//
// Please use and enjoy. Please let me know of any bugs/mods/improvements
// that you have found/implemented and I will fix/incorporate them into this
// file.
//

/* ---------- constants */

#define IDC_LISTEDIT 1001

/* ---------- types */

class CTextValidator;

typedef CString (*CInPlaceEditTextProc)(CString text);

class CListEdit : public CEdit
{
public:
	CListEdit(CTextValidator* text_validator);
	virtual ~CListEdit();

	void set_text_validator(CTextValidator* text_validator);

	virtual BOOL PreTranslateMessage(MSG* message);

protected:
	bool update_and_verify();

	afx_msg void OnKillFocus(CWnd* new_window);
	afx_msg void OnKeyDown(UINT character, UINT repeat_count, UINT flags);
	afx_msg void OnKeyUp(UINT character, UINT repeat_count, UINT flags);
	afx_msg void OnChar(UINT character, UINT repeat_count, UINT flags);
	afx_msg LRESULT OnPaste(WPARAM wParam, LPARAM lParam);

	DECLARE_MESSAGE_MAP()

private:
	CTextValidator* m_text_validator;
};

class CInPlaceEditList : public CListBox
{
	friend class CListEdit;

public:
	CInPlaceEditList(CWnd* parent, CRect& rect, DWORD style, UINT id, int row, int column, CStringArray& names, CStringArray& values, UINT first_character, TCHAR separator, CTextValidator* text_validator, CInPlaceEditTextProc text_procedure = NULL);
	virtual ~CInPlaceEditList();

	virtual void DrawItem(LPDRAWITEMSTRUCT draw_item);
	virtual void MeasureItem(LPMEASUREITEMSTRUCT measure_item);

protected:
	virtual void PostNcDestroy();

	void EndEdit();
	bool check_for_exit(UINT character);

	afx_msg void OnKillFocus(CWnd* new_window);
	afx_msg void OnKeyDown(UINT character, UINT repeat_count, UINT flags);
	afx_msg void OnKeyUp(UINT character, UINT repeat_count, UINT flags);
	afx_msg void OnChar(UINT character, UINT repeat_count, UINT flags);
	afx_msg void OnSelchange();

	DECLARE_MESSAGE_MAP()

private:
	void update_edit_box(UINT character);

	int m_nNumLines;
	int m_nRow;
	int m_nCol;
	int m_name_width;
	UINT m_nLastChar;
	UINT m_nFirstChar;
	BOOL m_bExitOnArrows;
	int m_edited_item;
	CListEdit m_edit;
	CStringArray m_names;
	CStringArray m_values;
	TCHAR m_separator;
	CInPlaceEditTextProc m_text_procedure;
};

#endif // __INPLACEEDITLIST_H__
