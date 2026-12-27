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

/* ---------- headers */

#include "guerilla/stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/InPlaceEditList.h"
#include "guerilla/GridCtrl.h"
#include "guerilla/number_text_validators.h"

#undef THIS_FILE
static char THIS_FILE[] = ".\\InPlaceEditList.cpp";

/* ---------- message maps */

BEGIN_MESSAGE_MAP(CListEdit, CEdit)
	ON_WM_KILLFOCUS()
	ON_WM_KEYDOWN()
	ON_WM_KEYUP()
	ON_WM_CHAR()
	ON_MESSAGE(WM_PASTE, OnPaste)
END_MESSAGE_MAP()

BEGIN_MESSAGE_MAP(CInPlaceEditList, CListBox)
	ON_WM_KILLFOCUS()
	ON_WM_KEYDOWN()
	ON_WM_KEYUP()
	ON_WM_CHAR()
	ON_CONTROL_REFLECT(LBN_SELCHANGE, OnSelchange)
END_MESSAGE_MAP()

/* ---------- code */

CListEdit::CListEdit(CTextValidator* text_validator) :
	m_text_validator(text_validator)
{
}

CListEdit::~CListEdit()
{
}

BOOL CListEdit::PreTranslateMessage(MSG* message)
{
	// make sure that the keystrokes continue to the appropriate handlers
	if (message->message == WM_KEYDOWN || message->message == WM_KEYUP)
	{
		::TranslateMessage(message);
		::DispatchMessage(message);
		return TRUE;
	}

	// catch the Alt key so we don't choke if focus is going to an owner drawn button
	if (message->message == WM_SYSCHAR)
	{
		return TRUE;
	}

	return CEdit::PreTranslateMessage(message);
}

void CListEdit::OnKillFocus(CWnd* new_window)
{
	CEdit::OnKillFocus(new_window);

	CInPlaceEditList* owner = (CInPlaceEditList*)GetOwner();
	if (owner && owner != new_window)
	{
		owner->EndEdit();
	}
}

void CListEdit::OnKeyDown(UINT character, UINT repeat_count, UINT flags)
{
	if ((character == VK_PRIOR || character == VK_NEXT ||
		character == VK_DOWN || character == VK_UP ||
		character == VK_RIGHT || character == VK_LEFT) &&
		GetKeyState(VK_CONTROL) >= 0)
	{
		CWnd* owner = GetOwner();
		if (owner)
		{
			owner->SendMessage(WM_KEYDOWN, character, repeat_count + (((DWORD)flags) << 16));
		}
		return;
	}

	CEdit::OnKeyDown(character, repeat_count, flags);
}

void CListEdit::OnKeyUp(UINT character, UINT repeat_count, UINT flags)
{
	if (character == VK_ESCAPE)
	{
		CWnd* owner = GetOwner();
		if (owner)
		{
			owner->SendMessage(WM_KEYUP, character, repeat_count + (((DWORD)flags) << 16));
		}
		return;
	}

	if (character == VK_TAB || character == VK_RETURN || character == VK_ESCAPE)
	{
		CWnd* owner = GetOwner();
		if (owner)
		{
			owner->SendMessage(WM_KEYUP, character, repeat_count + (((DWORD)flags) << 16));
		}
		return;
	}

	CEdit::OnKeyUp(character, repeat_count, flags);
}

void CListEdit::OnChar(UINT character, UINT repeat_count, UINT flags)
{
	if (character == VK_TAB || character == VK_RETURN || character == VK_ESCAPE)
	{
		CWnd* owner = GetOwner();
		if (owner)
		{
			owner->SendMessage(WM_CHAR, character, repeat_count + (((DWORD)flags) << 16));
		}
		return;
	}

	update_and_verify();
}

LRESULT CListEdit::OnPaste(WPARAM wParam, LPARAM lParam)
{
	update_and_verify();

	return 0;
}

// nothing in the program calls it: the name is a guess
void CListEdit::set_text_validator(CTextValidator* text_validator)
{
	m_text_validator = text_validator;
}

bool CListEdit::update_and_verify()
{
	bool valid = true;

	if (m_text_validator)
	{
		int start_sel;
		int end_sel;
		CString old_text;

		GetWindowText(old_text);
		GetSel(start_sel, end_sel);

		Default();

		CString new_text;
		GetWindowText(new_text);

		valid = m_text_validator->IsValidText(new_text);
		if (!valid)
		{
			SetWindowText(old_text);
			SetSel(start_sel, end_sel);
		}
	}
	else
	{
		Default();
	}

	return valid;
}

CInPlaceEditList::CInPlaceEditList(CWnd* parent, CRect& rect, DWORD style, UINT id, int row, int column, CStringArray& names, CStringArray& values, UINT first_character, TCHAR separator, CTextValidator* text_validator, CInPlaceEditTextProc text_procedure) :
	m_edit(text_validator),
	m_separator(separator),
	m_text_procedure(text_procedure)
{
	match_afx_assert(THIS_FILE, 170, names.GetSize() == values.GetSize());

	m_names.Copy(names);
	m_values.Copy(values);
	m_nNumLines = values.GetSize();
	m_nRow = row;
	m_nCol = column;
	m_nLastChar = 0;
	m_nFirstChar = first_character;
	m_bExitOnArrows = FALSE;

	DWORD list_style = WS_BORDER | WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOINTEGRALHEIGHT | LBS_HASSTRINGS | LBS_OWNERDRAWFIXED | style;
	int item_height = rect.Height() / values.GetSize() + 2;
	rect.bottom = rect.top + m_nNumLines * item_height + 2;
	if (!Create(list_style, rect, parent, id))
	{
		return;
	}

	for (int i = 0; i < values.GetSize(); i++)
	{
		AddString(values[i]);
	}

	// get the maximum widths of the text strings
	int value_width = 0;
	m_name_width = 0;
	CClientDC dc(GetParent());
	CFont* old_font = dc.SelectObject(parent->GetFont());

	for (i = 0; i < values.GetSize(); i++)
	{
		value_width = max(value_width, dc.GetTextExtent(values[i]).cx);
		m_name_width = max(m_name_width, dc.GetTextExtent(names[i]).cx);
	}

	value_width += ::GetSystemMetrics(SM_CXVSCROLL) + dc.GetTextExtent(_T(" ")).cx * 2;
	dc.SelectObject(old_font);

	int width = m_name_width + value_width;
	if (width > rect.Width())
	{
		rect.right = rect.left + width;
	}

	MoveWindow(rect);

	SetFont(parent->GetFont());
	SetItemHeight(-1, item_height);
	SetHorizontalExtent(0);
	SetCurSel(0);

	m_edit.Create(WS_CHILD | ES_AUTOHSCROLL, CRect(), this, IDC_LISTEDIT);
	m_edit.SetFont(GetFont());
	m_edited_item = -1;
	update_edit_box(first_character);

	// a single value is edited at once: it gets the character that opened the list
	if (values.GetSize() == 1)
	{
		if (first_character < 0x80)
		{
			m_edit.PostMessage(WM_CHAR, first_character);
		}
		else
		{
			m_edit.PostMessage(WM_IME_CHAR, first_character);
		}
	}

	m_nLastChar = first_character;
}

CInPlaceEditList::~CInPlaceEditList()
{
}

void CInPlaceEditList::EndEdit()
{
	int selection = GetCurSel();
	if (selection != LB_ERR)
	{
		m_edit.GetWindowText(m_values[selection]);
	}

	// send notification to parent
	GV_LABELEDITINFO dispinfo;

	dispinfo.hdr.hwndFrom = GetSafeHwnd();
	dispinfo.hdr.idFrom = GetDlgCtrlID();
	dispinfo.hdr.code = GVN_ENDLABELEDIT;

	dispinfo.item.mask = LVIF_TEXT | LVIF_PARAM;
	dispinfo.item.row = m_nRow;
	dispinfo.item.col = m_nCol;
	dispinfo.item.lParam = 0;

	int i;
	int count = m_values.GetSize();

	for (i = 0; i < count; i++)
	{
		dispinfo.item.strText += m_values[i];
		if (i != count - 1)
		{
			dispinfo.item.strText += m_separator;
		}
	}

	if (m_text_procedure)
	{
		dispinfo.item.strText = m_text_procedure(dispinfo.item.strText);
	}

	dispinfo.uVirtualKey = m_nLastChar;

	CWnd* owner = GetOwner();
	if (IsWindow(owner->GetSafeHwnd()))
	{
		owner->SendMessage(WM_NOTIFY, GetDlgCtrlID(), (LPARAM)&dispinfo);
	}

	// close this window (PostNcDestroy will delete this)
	PostMessage(WM_CLOSE, 0, 0);
}

void CInPlaceEditList::PostNcDestroy()
{
	CListBox::PostNcDestroy();

	delete this;
}

bool CInPlaceEditList::check_for_exit(UINT character)
{
	UINT first_character = m_nFirstChar;

	m_nFirstChar = 0;

	// the key that opened the list is still on its way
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

void CInPlaceEditList::update_edit_box(UINT character)
{
	int selection = GetCurSel();

	if (selection != m_edited_item)
	{
		if (m_edited_item != -1)
		{
			m_edit.GetWindowText(m_values[m_edited_item]);
		}

		m_edited_item = selection;
		m_edit.ShowWindow(SW_HIDE);
		m_edit.SetWindowText(m_values[m_edited_item]);

		switch (character)
		{
		case VK_LBUTTON:
		case VK_RETURN:
			m_edit.SetSel((int)_tcslen(m_values[0]), -1);
		case VK_BACK:
			m_edit.SetSel((int)_tcslen(m_values[0]), -1);
		case VK_DOWN:
		case VK_UP:
		case VK_RIGHT:
		case VK_LEFT:
		case VK_NEXT:
		case VK_PRIOR:
		case VK_HOME:
		case VK_END:
			m_edit.SetSel(0, -1);
		default:
			m_edit.SetSel(0, -1);
		}

		CRect rc;
		GetItemRect(m_edited_item, rc);
		rc.left += m_name_width;
		rc.DeflateRect(0, 1);
		m_edit.SetWindowPos(NULL, rc.left, rc.top, rc.Width(), rc.Height(), SWP_NOZORDER | SWP_SHOWWINDOW | SWP_NOOWNERZORDER);
		m_edit.SetFocus();
	}
}

void CInPlaceEditList::OnKillFocus(CWnd* new_window)
{
	CListBox::OnKillFocus(new_window);

	if (GetSafeHwnd() == new_window->GetSafeHwnd() || m_edit.GetSafeHwnd() == new_window->GetSafeHwnd())
	{
		return;
	}

	EndEdit();
}

// if an arrow key (or associated) is pressed, then exit if
//  a) the Ctrl key was down, or
//  b) m_bExitOnArrows == TRUE
void CInPlaceEditList::OnKeyDown(UINT character, UINT repeat_count, UINT flags)
{
	if ((character == VK_PRIOR || character == VK_NEXT ||
		character == VK_DOWN || character == VK_UP ||
		character == VK_RIGHT || character == VK_LEFT) &&
		(m_bExitOnArrows || GetKeyState(VK_CONTROL) < 0))
	{
		m_nLastChar = character;
		GetParent()->SetFocus();
		return;
	}

	if (!check_for_exit(character))
	{
		CListBox::OnKeyDown(character, repeat_count, flags);
		update_edit_box(character);
	}
}

void CInPlaceEditList::OnKeyUp(UINT character, UINT repeat_count, UINT flags)
{
	if (!check_for_exit(character))
	{
		CListBox::OnKeyUp(character, repeat_count, flags);
	}
}

void CInPlaceEditList::OnChar(UINT character, UINT repeat_count, UINT flags)
{
	if (!check_for_exit(character))
	{
		CListBox::OnChar(character, repeat_count, flags);
		update_edit_box(character);
	}
}

void CInPlaceEditList::OnSelchange()
{
	update_edit_box(0);
}

void CInPlaceEditList::DrawItem(LPDRAWITEMSTRUCT draw_item)
{
	if (draw_item->itemID >= 0 && draw_item->itemID < m_values.GetSize())
	{
		CDC dc;
		int item = draw_item->itemID;
		dc.Attach(draw_item->hDC);
		int saved_dc = dc.SaveDC();

		COLORREF old_text_color = dc.GetTextColor();
		COLORREF old_background_color = dc.GetBkColor();
		if (draw_item->itemState & ODS_SELECTED)
		{
			dc.SetTextColor(::GetSysColor(COLOR_HIGHLIGHTTEXT));
			dc.SetBkColor(::GetSysColor(COLOR_HIGHLIGHT));
		}

		{
			CBrush brush(dc.GetBkColor());
			CPen pen(PS_SOLID, 1, dc.GetBkColor());
			CBrush* old_brush = dc.SelectObject(&brush);
			CPen* old_pen = dc.SelectObject(&pen);
			dc.Rectangle(&draw_item->rcItem);
			dc.SelectObject(old_brush);
			dc.SelectObject(old_pen);
		}

		CRect rc = draw_item->rcItem;
		rc.right = rc.left + m_name_width;
		dc.DrawText(m_names[item], -1, &rc, DT_SINGLELINE | DT_RIGHT);

		rc = draw_item->rcItem;
		rc.left += m_name_width;
		dc.DrawText(m_values[item], -1, &rc, DT_SINGLELINE);

		if (draw_item->itemState & ODS_FOCUS)
		{
			dc.DrawFocusRect(&draw_item->rcItem);
		}

		dc.SetTextColor(old_text_color);
		dc.SetBkColor(old_background_color);
		dc.RestoreDC(saved_dc);
		dc.Detach();
	}
}

void CInPlaceEditList::MeasureItem(LPMEASUREITEMSTRUCT measure_item)
{
	measure_item->itemHeight -= ::GetSystemMetrics(SM_CYSIZEFRAME);
}
