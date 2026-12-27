#ifndef __INPLACELIST_H__
#define __INPLACELIST_H__
#pragma once

// a list box from which the value of a cell is chosen in place; based on CInPlaceList of the MFC Grid Control:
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

#define IDC_COMBOEDIT 1001

/* ---------- types */

/* Turns the edited text into the text of the cell. selected_index is the selected string or CB_ERR. */
typedef CString (*CInPlaceListTextProc)(CString text, int selected_index);

class CInPlaceStringList
{
public:
	virtual ~CInPlaceStringList()
	{
	}

	virtual long get_string_count() = 0;
	virtual CString get_string(long index) = 0;
};

class CComboEdit : public CEdit
{
public:
	CComboEdit();
	virtual ~CComboEdit();

	virtual BOOL PreTranslateMessage(MSG* pMsg);

protected:
	afx_msg void OnKillFocus(CWnd* pNewWnd);
	afx_msg void OnKeyDown(UINT nChar, UINT nRepCnt, UINT nFlags);
	afx_msg void OnKeyUp(UINT nChar, UINT nRepCnt, UINT nFlags);

	DECLARE_MESSAGE_MAP()
};

class CInPlaceList : public CComboBox
{
	friend class CComboEdit;

public:
	CInPlaceList(CWnd* pParent, CRect& rect, DWORD dwStyle, UINT nID, int nRow, int nColumn, CStringArray& Items, CString sInitText, UINT nFirstChar, CInPlaceListTextProc text_procedure = NULL);
	CInPlaceList(CWnd* pParent, CRect& rect, DWORD dwStyle, UINT nID, int nRow, int nColumn, CInPlaceStringList* string_list, int selected_index, UINT nFirstChar, CInPlaceListTextProc text_procedure = NULL);
	virtual ~CInPlaceList();

	virtual void DrawItem(LPDRAWITEMSTRUCT draw_item);
	virtual void MeasureItem(LPMEASUREITEMSTRUCT measure_item);

	CComboEdit m_edit;

protected:
	virtual void PostNcDestroy();

	void EndEdit(bool use_window_text);
	bool check_for_exit(UINT nChar);

	afx_msg void OnKillFocus(CWnd* pNewWnd);
	afx_msg void OnKeyDown(UINT nChar, UINT nRepCnt, UINT nFlags);
	afx_msg void OnKeyUp(UINT nChar, UINT nRepCnt, UINT nFlags);
	afx_msg void OnChar(UINT nChar, UINT nRepCnt, UINT nFlags);
	afx_msg void OnLButtonDblClk(UINT nFlags, CPoint point);
	afx_msg void OnLButtonUp(UINT nFlags, CPoint point);
	afx_msg void OnCloseUp();
	afx_msg void OnSelendOK();

	DECLARE_MESSAGE_MAP()

private:
	CRect m_rect;
	int m_nNumLines;
	CString m_sInitText;
	int m_nRow;
	int m_nCol;
	UINT m_nLastChar;
	UINT m_nFirstChar;
	bool m_bExitOnArrows;
	bool m_bDroppedDown;
	CInPlaceStringList* m_string_list;
	CInPlaceListTextProc m_text_procedure;
};

#endif // __INPLACELIST_H__
