#ifndef __INPLACECHECKLIST_H__
#define __INPLACECHECKLIST_H__
#pragma once

// a list of check boxes, one for each bit of a value; based on CInPlaceList of the MFC Grid Control:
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

/* ---------- types */

class CInPlaceCheckList : public CCheckListBox
{
public:
	CInPlaceCheckList(CWnd* parent, CRect& rect, DWORD style, UINT id, int row, int column, CStringArray& items, DWORD checked_items, UINT first_character);
	virtual ~CInPlaceCheckList();

protected:
	virtual void PostNcDestroy();

	void EndEdit();
	bool check_for_exit(UINT character);

	afx_msg void OnKillFocus(CWnd* new_window);
	afx_msg void OnKeyDown(UINT character, UINT repeat_count, UINT flags);
	afx_msg void OnKeyUp(UINT character, UINT repeat_count, UINT flags);
	afx_msg void OnChar(UINT character, UINT repeat_count, UINT flags);

	DECLARE_MESSAGE_MAP()

private:
	int m_nNumLines;
	int m_nRow;
	int m_nCol;
	UINT m_nLastChar;
	UINT m_nFirstChar;
	BOOL m_bExitOnArrows;
};

#endif // __INPLACECHECKLIST_H__
