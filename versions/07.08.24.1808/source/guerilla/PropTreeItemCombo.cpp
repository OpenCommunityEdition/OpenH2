// PropTreeItemCombo.cpp : implementation file
//
//  Copyright (C) 1998-2001 Scott Ramsay
//	sramsay@gonavi.com
//	http://www.gonavi.com
//
//  This material is provided "as is", with absolutely no warranty expressed
//  or implied. Any use is at your own risk.
// 
//  Permission to use or copy this software for any purpose is hereby granted 
//  without fee, provided the above notices are retained on all copies.
//  Permission to modify the code and to distribute modified code is granted,
//  provided the above notices are retained, and a notice that the code was
//  modified is included with the above copyright notice.
// 
//	If you use this code, drop me an email.  I'd like to know if you find the code
//	useful.
//
//	This file was modified by Bungie: item text, the value is the index of the selection.

#include "stdafx.h"
#include "guerilla/PropTree.h"
#include "guerilla/PropTreeItemCombo.h"
#include "guerilla/resource.h"

#undef THIS_FILE
static char THIS_FILE[] = ".\\PropTreeItemCombo.cpp";

// MFC's TRACE with the line of the original
#define match_trace(line) ATL::CTraceFileAndLineInfo(".\\PropTreeItemCombo.cpp", line)
#define match_trace0(line, text) match_trace(line)(_T("%s"), _T(text))

#define DROPDOWN_HEIGHT			100

/////////////////////////////////////////////////////////////////////////////
// CPropTreeItemCombo

CPropTreeItemCombo::CPropTreeItemCombo() :
	m_lComboData(0),
	m_nDropHeight(DROPDOWN_HEIGHT),
	m_plResult(NULL)
{
}

CPropTreeItemCombo::~CPropTreeItemCombo()
{
}


BEGIN_MESSAGE_MAP(CPropTreeItemCombo, CComboBox)
	//{{AFX_MSG_MAP(CPropTreeItemCombo)
	ON_CONTROL_REFLECT(CBN_SELCHANGE, OnSelchange)
	ON_CONTROL_REFLECT(CBN_SELENDOK, OnSelchange)
	ON_CONTROL_REFLECT(CBN_KILLFOCUS, OnKillfocus)
	//}}AFX_MSG_MAP
END_MESSAGE_MAP()

/////////////////////////////////////////////////////////////////////////////
// CPropTreeItemCombo message handlers

void CPropTreeItemCombo::DrawAttribute(CDC* pDC, const RECT& rc)
{
	match_afx_assert(THIS_FILE, 61, m_pProp!=NULL);

	// verify the window has been created
	if (!IsWindow(m_hWnd))
	{
		match_trace0(66, "CPropTreeItemCombo::DrawAttribute() - The window has not been created\n");
		return;
	}

	pDC->SelectObject(IsReadOnly() ? m_pProp->GetNormalFont() : m_pProp->GetBoldFont());
	pDC->SetTextColor(RGB(0,0,0));
	pDC->SetBkMode(TRANSPARENT);

	CRect r = rc;
	CString s;

	s = GetItemText();

	pDC->DrawText(s, r, DT_SINGLELINE|DT_VCENTER);
}


CString CPropTreeItemCombo::GetItemText()
{
	CString s;
	LONG idx;

	if ((idx = GetCurSel())!=CB_ERR)
		GetLBText(idx, s);
	else
		s = _T("");

	return s;
}


void CPropTreeItemCombo::SetItemText(CString sText)
{
	SetCurSel(FindString(-1, sText));
	return;
}


LPARAM CPropTreeItemCombo::GetItemValue()
{
	return m_lComboData;
}


void CPropTreeItemCombo::SetItemValue(LPARAM lParam)
{
	m_lComboData = lParam;
	OnRefresh();
}


void CPropTreeItemCombo::OnMove()
{
	if (IsWindow(m_hWnd) && IsWindowVisible())
		SetWindowPos(NULL, m_rc.left, m_rc.top, m_rc.Width() + 1, m_rc.Height(), SWP_NOZORDER|SWP_SHOWWINDOW);
}


void CPropTreeItemCombo::OnRefresh()
{
	int nIndex = m_lComboData;

	if (nIndex!=CB_ERR)
		SetCurSel(nIndex);
}


void CPropTreeItemCombo::OnCommit()
{
	LONG idx;
	
	// store the index of the selection
	if ((idx = GetCurSel())==CB_ERR)
		m_lComboData = 0;
	else
		m_lComboData = idx;

	if (m_plResult)
		*m_plResult = idx;
}


void CPropTreeItemCombo::OnActivate()
{
	// activate the combo box
	SetWindowPos(NULL, m_rc.left, m_rc.top, m_rc.Width() + 1, m_rc.Height() + m_nDropHeight, SWP_NOZORDER|SWP_SHOWWINDOW);
	SetFocus();

	if (GetCount())
		ShowDropDown(TRUE);
}


BOOL CPropTreeItemCombo::CreateComboBox(DWORD dwStyle, LONG* plResult)
{
	match_afx_assert(THIS_FILE, 161, m_pProp!=NULL);

	if (IsWindow(m_hWnd))
		DestroyWindow();

	// force as not visible child window
	dwStyle = (WS_CHILD|WS_VSCROLL|dwStyle) & ~WS_VISIBLE;

	if (!Create(dwStyle, CRect(0,0,0,0), m_pProp->GetCtrlParent(), GetCtrlID()))
	{
		match_trace0(171, "CPropTreeItemCombo::CreateComboBox() - failed to create combo box\n");
		return FALSE;
	}

	SendMessage(WM_SETFONT, (WPARAM)m_pProp->GetNormalFont()->m_hObject);

	m_plResult = plResult;

	return TRUE;
}


BOOL CPropTreeItemCombo::CreateComboBoxBool()
{
	match_afx_assert(THIS_FILE, 185, m_pProp!=NULL);

	if (IsWindow(m_hWnd))
		DestroyWindow();

	// force as a non-visible child window
	DWORD dwStyle = WS_CHILD|WS_VSCROLL|CBS_SORT|CBS_DROPDOWNLIST;

	if (!Create(dwStyle, CRect(0,0,0,0), m_pProp->GetCtrlParent(), GetCtrlID()))
	{
		match_trace0(195, "CPropTreeItemCombo::CreateComboBoxBool() - failed to create combo box\n");
		return FALSE;
	}

	SendMessage(WM_SETFONT, (WPARAM)m_pProp->GetNormalFont()->m_hObject);

	// populate combo box
	LONG nIdx;
	CString s;

	if (!s.LoadString(IDS_TRUE))
		s = "";
	nIdx = AddString(s);
	SetItemData(nIdx, TRUE);

	if (!s.LoadString(IDS_FALSE))
		s = "";
	nIdx = AddString(s);
	SetItemData(nIdx, FALSE);

	return TRUE;
}


LONG CPropTreeItemCombo::FindCBData(LPARAM lParam)
{
	for (LONG nIdx=0; nIdx<GetCount(); nIdx++)
	{
		if (GetItemData(nIdx)==(DWORD)lParam)
			return nIdx;
	}

	return -1L;
}



void CPropTreeItemCombo::OnSelchange() 
{
	CommitChanges();
	m_bCommitOnce = FALSE;
}


void CPropTreeItemCombo::OnKillfocus() 
{
	CommitChanges();
	ShowWindow(SW_HIDE);
}


void CPropTreeItemCombo::SetResult(LONG* plResult)
{
	m_plResult = plResult;
}


void CPropTreeItemCombo::SetDropHeight(LONG nDropHeight)
{
	m_nDropHeight = nDropHeight;
}


LONG CPropTreeItemCombo::GetDropHeight()
{
	return m_nDropHeight;
}
