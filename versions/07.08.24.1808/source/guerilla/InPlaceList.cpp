// InPlaceList.cpp : implementation file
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
// 6 Aug 1998 - Added CComboEdit to subclass the edit control - code provided by
//              Roelf Werkman <rdw@inn.nl>. Added nID to the constructor param list.
// 29 Nov 1998 - bug fix in onkeydown (Markus Irtenkauf)
//
// This copy has been changed: the strings can come from a virtual string list.
//

/* ---------- headers */

#include "stdafx.h"
#include "guerilla/InPlaceList.h"

#include "guerilla/GridCtrl.h"

#undef THIS_FILE
static char THIS_FILE[] = ".\\InPlaceList.cpp";

/* ---------- message maps */

BEGIN_MESSAGE_MAP(CComboEdit, CEdit)
	ON_WM_KILLFOCUS()
	ON_WM_KEYDOWN()
	ON_WM_KEYUP()
END_MESSAGE_MAP()

BEGIN_MESSAGE_MAP(CInPlaceList, CComboBox)
	ON_WM_KILLFOCUS()
	ON_WM_KEYDOWN()
	ON_WM_KEYUP()
	ON_WM_CHAR()
	ON_WM_LBUTTONDBLCLK()
	ON_WM_LBUTTONUP()
	ON_CONTROL_REFLECT(CBN_CLOSEUP, OnCloseUp)
	ON_CONTROL_REFLECT(CBN_SELENDOK, OnSelendOK)
END_MESSAGE_MAP()

/* ---------- code */

CComboEdit::CComboEdit()
{
}

CComboEdit::~CComboEdit()
{
}

// Stoopid win95 accelerator key problem workaround - Matt Weagle.
BOOL CComboEdit::PreTranslateMessage(MSG* pMsg)
{
	// Make sure that the keystrokes continue to the appropriate handlers
	if (pMsg->message == WM_KEYDOWN || pMsg->message == WM_KEYUP)
	{
		::TranslateMessage(pMsg);
		::DispatchMessage(pMsg);
		return TRUE;
	}

	// Catch the Alt key so we don't choke if focus is going to an owner drawn button
	if (pMsg->message == WM_SYSCHAR)
	{
		return TRUE;
	}

	return CEdit::PreTranslateMessage(pMsg);
}

void CComboEdit::OnKillFocus(CWnd* pNewWnd)
{
	CEdit::OnKillFocus(pNewWnd);

	CInPlaceList* pOwner = (CInPlaceList*)GetOwner(); // This MUST be a CInPlaceList
	if (pOwner)
	{
		pOwner->EndEdit(true);
	}
}

void CComboEdit::OnKeyDown(UINT nChar, UINT nRepCnt, UINT nFlags)
{
	if ((nChar == VK_PRIOR || nChar == VK_NEXT || nChar == VK_DOWN || nChar == VK_UP || nChar == VK_RIGHT || nChar == VK_LEFT) &&
		(GetKeyState(VK_CONTROL) < 0 && GetDlgCtrlID() == IDC_COMBOEDIT))
	{
		CWnd* pOwner = GetOwner();
		if (pOwner)
		{
			pOwner->SendMessage(WM_KEYDOWN, nChar, nRepCnt + (((DWORD)nFlags) << 16));
		}
		return;
	}

	CEdit::OnKeyDown(nChar, nRepCnt, nFlags);
}

void CComboEdit::OnKeyUp(UINT nChar, UINT nRepCnt, UINT nFlags)
{
	if (nChar == VK_ESCAPE)
	{
		CWnd* pOwner = GetOwner();
		if (pOwner)
		{
			pOwner->SendMessage(WM_KEYUP, nChar, nRepCnt + (((DWORD)nFlags) << 16));
		}
		return;
	}

	if (nChar == VK_TAB || nChar == VK_RETURN || nChar == VK_ESCAPE)
	{
		CWnd* pOwner = GetOwner();
		if (pOwner)
		{
			pOwner->SendMessage(WM_KEYUP, nChar, nRepCnt + (((DWORD)nFlags) << 16));
		}
		return;
	}

	CEdit::OnKeyUp(nChar, nRepCnt, nFlags);
}

CInPlaceList::CInPlaceList(CWnd* pParent, CRect& rect, DWORD dwStyle, UINT nID, int nRow, int nColumn, CStringArray& Items, CString sInitText, UINT nFirstChar, CInPlaceListTextProc text_procedure) :
	m_rect(rect),
	m_text_procedure(text_procedure)
{
	m_string_list = NULL;
	m_nNumLines = 4;
	m_sInitText = sInitText;
	m_nRow = nRow;
	m_nCol = nColumn;
	m_nLastChar = 0;
	m_nFirstChar = nFirstChar;
	m_bExitOnArrows = false;

	// Create the combobox
	DWORD dwComboStyle = WS_BORDER | WS_CHILD | WS_VISIBLE | WS_VSCROLL | dwStyle;
	int nHeight = rect.Height();
	rect.bottom = rect.bottom + rect.Height() + m_nNumLines * nHeight + ::GetSystemMetrics(SM_CYHSCROLL);
	if (!Create(dwComboStyle, rect, pParent, nID))
	{
		return;
	}

	// Add the strings
	for (int i = 0; i < Items.GetSize(); i++)
	{
		AddString(Items[i]);
	}

	// Get the maximum width of the text strings
	int nMaxLength = 0;
	CClientDC dc(GetParent());
	CFont* pOldFont = dc.SelectObject(pParent->GetFont());

	for (i = 0; i < Items.GetSize(); i++)
	{
		nMaxLength = max(nMaxLength, dc.GetTextExtent(Items[i]).cx);
	}

	nMaxLength += (::GetSystemMetrics(SM_CXVSCROLL) + dc.GetTextExtent(_T(" ")).cx * 2);
	dc.SelectObject(pOldFont);

	if (nMaxLength > rect.Width())
	{
		rect.right = rect.left + nMaxLength;
	}

	// Resize the edit window and the drop down window
	MoveWindow(rect);

	SetFont(pParent->GetFont());
	SetItemHeight(-1, nHeight - ::GetSystemMetrics(SM_CYFRAME));

	SetDroppedWidth(nMaxLength);
	SetHorizontalExtent(0); // no horz scrolling

	// Set the initial text to m_sInitText
	if (SelectString(-1, m_sInitText) == CB_ERR)
	{
		SetWindowText(m_sInitText); // No text selected, so restore what was there before
	}

	// Subclass the combobox edit control if style includes CBS_DROPDOWN
	if ((dwStyle & CBS_DROPDOWNLIST) != CBS_DROPDOWNLIST && !(nFirstChar & 0x80000000))
	{
		m_edit.SubclassDlgItem(IDC_COMBOEDIT, this);
		SetFocus();

		switch (nFirstChar)
		{
		case VK_LBUTTON:
		case VK_RETURN:
			m_edit.SetSel((int)_tcslen(m_sInitText), -1);
			return;
		case VK_BACK:
			m_edit.SetSel((int)_tcslen(m_sInitText), -1);
			break;
		case VK_DOWN:
		case VK_UP:
		case VK_RIGHT:
		case VK_LEFT:
		case VK_NEXT:
		case VK_PRIOR:
		case VK_HOME:
		case VK_END:
			m_edit.SetSel(0, -1);
			return;
		default:
			m_edit.SetSel(0, -1);
		}

		m_bDroppedDown = false;
		SendMessage(WM_CHAR, nFirstChar);
	}
	else
	{
		m_edit.SubclassDlgItem(IDC_COMBOEDIT, this);
		m_bDroppedDown = true;
		ShowDropDown();
		SetFocus();
	}
}

CInPlaceList::CInPlaceList(CWnd* pParent, CRect& rect, DWORD dwStyle, UINT nID, int nRow, int nColumn, CInPlaceStringList* string_list, int selected_index, UINT nFirstChar, CInPlaceListTextProc text_procedure) :
	m_rect(rect),
	m_text_procedure(text_procedure)
{
	m_string_list = string_list;
	m_nNumLines = 20;
	m_sInitText = m_string_list->get_string(selected_index);
	m_nRow = nRow;
	m_nCol = nColumn;
	m_nLastChar = 0;
	m_nFirstChar = nFirstChar;
	m_bExitOnArrows = false;

	// Create the combobox
	DWORD dwComboStyle = WS_BORDER | WS_CHILD | WS_VSCROLL | dwStyle | CBS_OWNERDRAWFIXED;
	int nHeight = rect.Height();
	rect.bottom = rect.bottom + rect.Height() + m_nNumLines * nHeight + ::GetSystemMetrics(SM_CYHSCROLL);
	if (!Create(dwComboStyle, rect, pParent, nID))
	{
		return;
	}

	// The strings are drawn by DrawItem, the combobox holds only empty ones
	int string_count = m_string_list->get_string_count();
	InitStorage(string_count, 2);
	for (int i = 0; i < string_count; i++)
	{
		AddString(_T(""));
	}
	SetCurSel(selected_index);

	// Get the width of the last string
	int nMaxLength = 0;
	CClientDC dc(GetParent());
	CFont* pOldFont = dc.SelectObject(pParent->GetFont());

	nMaxLength = max(nMaxLength, dc.GetTextExtent(m_string_list->get_string(string_count - 1)).cx + 10);

	nMaxLength += (::GetSystemMetrics(SM_CXVSCROLL) + dc.GetTextExtent(_T(" ")).cx * 2);
	dc.SelectObject(pOldFont);

	if (nMaxLength > rect.Width())
	{
		rect.right = rect.left + nMaxLength;
	}

	// Resize the edit window and the drop down window
	MoveWindow(rect);

	SetFont(pParent->GetFont());
	SetItemHeight(-1, nHeight - ::GetSystemMetrics(SM_CYFRAME));

	SetDroppedWidth(nMaxLength);
	SetHorizontalExtent(0); // no horz scrolling

	// Set the initial text to m_sInitText
	if (SelectString(-1, m_sInitText) == CB_ERR)
	{
		SetWindowText(m_sInitText); // No text selected, so restore what was there before
	}

	// Subclass the combobox edit control if style includes CBS_DROPDOWN
	if ((dwStyle & CBS_DROPDOWNLIST) != CBS_DROPDOWNLIST && !(nFirstChar & 0x80000000))
	{
		m_edit.SubclassDlgItem(IDC_COMBOEDIT, this);
		SetFocus();

		switch (nFirstChar)
		{
		case VK_LBUTTON:
		case VK_RETURN:
			m_edit.SetSel((int)_tcslen(m_sInitText), -1);
			return;
		case VK_BACK:
			m_edit.SetSel((int)_tcslen(m_sInitText), -1);
			break;
		case VK_DOWN:
		case VK_UP:
		case VK_RIGHT:
		case VK_LEFT:
		case VK_NEXT:
		case VK_PRIOR:
		case VK_HOME:
		case VK_END:
			m_edit.SetSel(0, -1);
			return;
		default:
			m_edit.SetSel(0, -1);
		}

		m_bDroppedDown = false;
		SendMessage(WM_CHAR, nFirstChar);
	}
	else
	{
		m_edit.SubclassDlgItem(IDC_COMBOEDIT, this);
		m_bDroppedDown = true;
		ShowDropDown();
		SetFocus();
	}
}

CInPlaceList::~CInPlaceList()
{
	if (m_string_list)
	{
		delete m_string_list;
		m_string_list = NULL;
	}
}

void CInPlaceList::EndEdit(bool use_window_text)
{
	if (GetCurSel() != CB_ERR || (GetStyle() & CBS_DROPDOWNLIST) != CBS_DROPDOWNLIST)
	{
		CString str;

		if (use_window_text || GetCurSel() == CB_ERR)
		{
			GetWindowText(str);
		}
		else if (m_string_list)
		{
			str = m_string_list->get_string(GetCurSel());
		}
		else
		{
			GetLBText(GetCurSel(), str);
		}

		// Send Notification to parent
		GV_LABELEDITINFO dispinfo;

		dispinfo.hdr.hwndFrom = GetSafeHwnd();
		dispinfo.hdr.idFrom = GetDlgCtrlID();
		dispinfo.hdr.code = GVN_ENDLABELEDIT;

		dispinfo.item.mask = LVIF_TEXT | LVIF_PARAM;
		dispinfo.item.row = m_nRow;
		dispinfo.item.col = m_nCol;
		dispinfo.item.strText = m_text_procedure ? m_text_procedure(str, GetCurSel()) : str;
		dispinfo.item.lParam = (LPARAM)GetCurSel();
		dispinfo.uVirtualKey = m_nLastChar;

		CWnd* pOwner = GetOwner();
		if (IsWindow(pOwner->GetSafeHwnd()))
		{
			pOwner->SendMessage(WM_NOTIFY, GetDlgCtrlID(), (LPARAM)&dispinfo);
		}
	}

	// Close this window (PostNcDestroy will delete this)
	PostMessage(WM_CLOSE, 0, 0);
}

void CInPlaceList::PostNcDestroy()
{
	CComboBox::PostNcDestroy();

	delete this;
}

bool CInPlaceList::check_for_exit(UINT nChar)
{
	UINT nFirstChar = m_nFirstChar;

	m_nFirstChar = 0;

	// The key which started the editing does not end it
	if (nChar != nFirstChar || nChar != VK_RETURN)
	{
		if (nChar == VK_TAB || nChar == VK_RETURN || nChar == VK_ESCAPE)
		{
			m_nLastChar = nChar;
			GetParent()->SetFocus(); // This will destroy this window
			return true;
		}
	}

	return false;
}

void CInPlaceList::OnKillFocus(CWnd* pNewWnd)
{
	CComboBox::OnKillFocus(pNewWnd);

	if (GetSafeHwnd() == pNewWnd->GetSafeHwnd())
	{
		return;
	}

	// Only end editing on change of focus if we're using the CBS_DROPDOWNLIST style
	if ((GetStyle() & CBS_DROPDOWNLIST) == CBS_DROPDOWNLIST)
	{
		EndEdit(false);
	}
}

// If an arrow key (or associated) is pressed, then exit if
//  a) The Ctrl key was down, or
//  b) m_bExitOnArrows == TRUE
void CInPlaceList::OnKeyDown(UINT nChar, UINT nRepCnt, UINT nFlags)
{
	if ((nChar == VK_PRIOR || nChar == VK_NEXT || nChar == VK_DOWN || nChar == VK_UP || nChar == VK_RIGHT || nChar == VK_LEFT) &&
		(m_bExitOnArrows || GetKeyState(VK_CONTROL) < 0))
	{
		m_nLastChar = nChar;
		GetParent()->SetFocus();
		return;
	}

	if (!check_for_exit(nChar))
	{
		CComboBox::OnKeyDown(nChar, nRepCnt, nFlags);
	}
}

// Need to keep a lookout for Tabs, Esc and Returns.
void CInPlaceList::OnKeyUp(UINT nChar, UINT nRepCnt, UINT nFlags)
{
	if (nChar == VK_ESCAPE)
	{
		SetWindowText(m_sInitText); // restore previous text
	}

	if (!check_for_exit(nChar))
	{
		CComboBox::OnKeyUp(nChar, nRepCnt, nFlags);
	}
}

void CInPlaceList::OnChar(UINT nChar, UINT nRepCnt, UINT nFlags)
{
	if (!check_for_exit(nChar))
	{
		CComboBox::OnChar(nChar, nRepCnt, nFlags);
	}
}

void CInPlaceList::OnLButtonDblClk(UINT nFlags, CPoint point)
{
	CComboBox::OnLButtonDblClk(nFlags, point);
	GetParent()->SetFocus();
}

void CInPlaceList::OnLButtonUp(UINT nFlags, CPoint point)
{
	CComboBox::OnLButtonUp(nFlags, point);

	if (m_bDroppedDown)
	{
		GetParent()->SetFocus();
	}
}

void CInPlaceList::OnCloseUp()
{
	if (m_bDroppedDown)
	{
		ShowWindow(SW_HIDE);
		GetParent()->SetFocus();
	}
}

void CInPlaceList::OnSelendOK()
{
	ShowWindow(SW_HIDE);
	GetParent()->SetFocus();

	// A list without an edit control ends when it loses the focus
	if ((GetStyle() & CBS_DROPDOWNLIST) != CBS_DROPDOWNLIST)
	{
		EndEdit(false);
	}
}

void CInPlaceList::MeasureItem(LPMEASUREITEMSTRUCT measure_item)
{
	if (m_string_list)
	{
		if (measure_item->itemID == -1)
		{
			measure_item->itemHeight = m_rect.Height() - ::GetSystemMetrics(SM_CYFRAME);
		}
		else
		{
			measure_item->itemHeight = m_rect.Height() - ::GetSystemMetrics(SM_CYFRAME);
		}
	}
}

void CInPlaceList::DrawItem(LPDRAWITEMSTRUCT draw_item)
{
	if (m_string_list && draw_item->itemID >= 0 && draw_item->itemID < m_string_list->get_string_count())
	{
		CDC dc;
		int index = draw_item->itemID;

		dc.Attach(draw_item->hDC);

		int saved_dc = dc.SaveDC();
		COLORREF text_color = dc.GetTextColor();
		COLORREF background_color = dc.GetBkColor();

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

		dc.DrawText(m_string_list->get_string(index), -1, &draw_item->rcItem, DT_SINGLELINE);

		if (draw_item->itemState & ODS_FOCUS)
		{
			dc.DrawFocusRect(&draw_item->rcItem);
		}

		dc.SetTextColor(text_color);
		dc.SetBkColor(background_color);
		dc.RestoreDC(saved_dc);
		dc.Detach();
	}
}
