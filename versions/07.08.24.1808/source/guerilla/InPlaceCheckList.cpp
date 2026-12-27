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

/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/InPlaceCheckList.h"
#include "guerilla/GridCtrl.h"

#undef THIS_FILE
static char THIS_FILE[] = ".\\InPlaceCheckList.cpp";

/* ---------- constants */

enum
{
	MINIMUM_VISIBLE_LINES = 2
};

/* ---------- message map */

BEGIN_MESSAGE_MAP(CInPlaceCheckList, CCheckListBox)
	ON_WM_KILLFOCUS()
	ON_WM_KEYDOWN()
	ON_WM_KEYUP()
	ON_WM_CHAR()
END_MESSAGE_MAP()

/* ---------- code */

CInPlaceCheckList::CInPlaceCheckList(CWnd* parent, CRect& rect, DWORD style, UINT id, int row, int column, CStringArray& items, DWORD checked_items, UINT first_character)
{
	m_nNumLines = FLOOR(items.GetSize(), MINIMUM_VISIBLE_LINES);
	m_nRow = row;
	m_nCol = column;
	m_nLastChar = 0;
	m_nFirstChar = first_character;
	m_bExitOnArrows = FALSE;

	DWORD list_style = WS_BORDER | WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS | style;
	int item_height = rect.Height() / items.GetSize();

	// not below the bottom of the parent
	{
		CRect parent_client_rect;

		parent->GetClientRect(&parent_client_rect);
		rect.bottom = MIN(parent_client_rect.bottom, rect.top + m_nNumLines * item_height + ::GetSystemMetrics(SM_CYHSCROLL));
	}

	if (!Create(list_style, rect, parent, id))
	{
		return;
	}

	for (int i = 0; i < items.GetSize(); i++)
	{
		AddString(items[i]);
	}

	// the width of the widest item
	int maximum_width = 0;
	CClientDC dc(GetParent());
	CFont* old_font = dc.SelectObject(parent->GetFont());

	for (i = 0; i < items.GetSize(); i++)
	{
		maximum_width = max(maximum_width, dc.GetTextExtent(items[i]).cx);
	}

	maximum_width += ::GetSystemMetrics(SM_CXVSCROLL) + dc.GetTextExtent(_T(" ")).cx * 2;
	dc.SelectObject(old_font);

	if (maximum_width > rect.Width())
	{
		rect.right = rect.left + maximum_width;
	}

	MoveWindow(rect);

	SetFont(parent->GetFont());
	SetItemHeight(-1, item_height);
	SetHorizontalExtent(0);
	SetCurSel(0);

	int item_count = items.GetSize();

	for (int item_index = 0; item_index < item_count; item_index++)
	{
		if (checked_items & (1 << item_index))
		{
			SetCheck(item_index, 1);
		}
	}

	SetFocus();
}

CInPlaceCheckList::~CInPlaceCheckList()
{
}

void CInPlaceCheckList::EndEdit()
{
	CString str;

	GetWindowText(str);

	// tell the parent
	GV_LABELEDITINFO dispinfo;

	dispinfo.hdr.hwndFrom = GetSafeHwnd();
	dispinfo.hdr.idFrom = GetDlgCtrlID();
	dispinfo.hdr.code = GVN_ENDLABELEDIT;

	dispinfo.item.mask = LVIF_TEXT | LVIF_PARAM;
	dispinfo.item.row = m_nRow;
	dispinfo.item.col = m_nCol;
	dispinfo.item.lParam = 0;

	int i;
	int item_count = GetCount();

	for (i = 0; i < item_count; i++)
	{
		if (GetCheck(i))
		{
			dispinfo.item.lParam |= 1 << i;
		}
	}

	dispinfo.item.strText.Format(_T("%d"), dispinfo.item.lParam);
	dispinfo.uVirtualKey = m_nLastChar;

	CWnd* owner = GetOwner();

	if (IsWindow(owner->GetSafeHwnd()))
	{
		owner->SendMessage(WM_NOTIFY, GetDlgCtrlID(), (LPARAM)&dispinfo);
	}

	// close this window; PostNcDestroy deletes it
	PostMessage(WM_CLOSE, 0, 0);
}

void CInPlaceCheckList::PostNcDestroy()
{
	CCheckListBox::PostNcDestroy();

	delete this;
}

void CInPlaceCheckList::OnKillFocus(CWnd* new_window)
{
	CCheckListBox::OnKillFocus(new_window);

	if (GetSafeHwnd() == new_window->GetSafeHwnd())
	{
		return;
	}

	EndEdit();
}

// the character that started the edit is still held down when the list appears: its first message is not an exit
bool CInPlaceCheckList::check_for_exit(UINT character)
{
	UINT first_character = m_nFirstChar;

	m_nFirstChar = 0;

	if (character != first_character || character != VK_RETURN)
	{
		if (character == VK_TAB || character == VK_RETURN || character == VK_ESCAPE)
		{
			m_nLastChar = character;
			GetParent()->SetFocus();

			return true;
		}
	}

	return false;
}

// an arrow key ends the edit if the control key is down, or if m_bExitOnArrows is set
void CInPlaceCheckList::OnKeyDown(UINT character, UINT repeat_count, UINT flags)
{
	if ((character == VK_PRIOR || character == VK_NEXT || character == VK_DOWN || character == VK_UP || character == VK_RIGHT || character == VK_LEFT) &&
		(m_bExitOnArrows || GetKeyState(VK_CONTROL) < 0))
	{
		m_nLastChar = character;
		GetParent()->SetFocus();

		return;
	}

	if (!check_for_exit(character))
	{
		CCheckListBox::OnKeyDown(character, repeat_count, flags);
	}
}

void CInPlaceCheckList::OnKeyUp(UINT character, UINT repeat_count, UINT flags)
{
	if (!check_for_exit(character))
	{
		CCheckListBox::OnKeyUp(character, repeat_count, flags);
	}
}

void CInPlaceCheckList::OnChar(UINT character, UINT repeat_count, UINT flags)
{
	if (!check_for_exit(character))
	{
		CCheckListBox::OnChar(character, repeat_count, flags);
	}
}
