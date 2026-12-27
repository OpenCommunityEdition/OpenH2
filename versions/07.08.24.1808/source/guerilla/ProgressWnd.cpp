// CProgressWnd: a popup window with a progress bar, a line of text and a cancel button.
//
// Written by Chris Maunder, Copyright 1998. See ProgressWnd.h for the origin and the terms of use.

/* ---------- headers */

#include "stdafx.h"
#include "guerilla/ProgressWnd.h"

#undef THIS_FILE
static char THIS_FILE[] = ".\\ProgressWnd.cpp";

/* ---------- constants */

#define IDC_CANCEL 10
#define IDC_TEXT 11
#define IDC_PROGRESS 12

/* ---------- globals */

LPCTSTR szSection = _T("Settings");
LPCTSTR szEntryX = _T("X");
LPCTSTR szEntryY = _T("Y");

/* ---------- message map */

BEGIN_MESSAGE_MAP(CProgressWnd, CWnd)
	ON_WM_ERASEBKGND()
	ON_BN_CLICKED(IDC_CANCEL, OnCancel)
END_MESSAGE_MAP()

/* ---------- code */

CProgressWnd::CProgressWnd()
{
	CommonConstruct();
}

CProgressWnd::CProgressWnd(CWnd* pParent, LPCTSTR pszTitle, BOOL bSmooth)
{
	CommonConstruct();
	m_strTitle = pszTitle;

	Create(pParent, pszTitle, bSmooth);
}

void CProgressWnd::CommonConstruct()
{
	m_wRenenableWnd = NULL;

	m_nNumTextLines = 4;
	m_nPrevPos = 0;
	m_nPrevPercent = 0;
	m_nStep = 1;
	m_nMinValue = 0;
	m_nMaxValue = 100;

	m_strTitle = _T("Progress");
	m_strCancelLabel = _T(" Cancel ");
	m_bCancelled = FALSE;
	m_bModal = FALSE;
	m_bEnableCancel = TRUE;

	m_bPersistantPosition = TRUE;
}

CProgressWnd::~CProgressWnd()
{
	DestroyWindow();
}

BOOL CProgressWnd::Create(CWnd* pParent, LPCTSTR pszTitle, BOOL bSmooth)
{
	BOOL bSuccess;

	// Register window class
	CString csClassName(AfxRegisterWndClass(CS_OWNDC | CS_HREDRAW | CS_VREDRAW, ::LoadCursor(NULL, IDC_APPSTARTING), CBrush(::GetSysColor(COLOR_BTNFACE))));

	// Get the system window message font for use in the cancel button and text area
	// (that of the headers for Windows Vista, which has one more member at the end)
	struct NONCLIENTMETRICS_VISTA : NONCLIENTMETRICS
	{
		int iPaddedBorderWidth;
	};
	NONCLIENTMETRICS_VISTA ncm;
	ncm.cbSize = sizeof(ncm);
	match_afx_assert(THIS_FILE, 107, SystemParametersInfo(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0));
	m_font.CreateFontIndirect(&ncm.lfMessageFont);

	// If no parent supplied then try and get a pointer to it anyway
	if (!pParent)
	{
		pParent = AfxGetMainWnd();
	}

	// Create popup window
	bSuccess = CreateEx(WS_EX_DLGMODALFRAME, csClassName, pszTitle, WS_POPUP | WS_CAPTION, 0, 0, 390, 130, pParent->GetSafeHwnd(), 0, NULL);
	if (!bSuccess)
	{
		return FALSE;
	}

	// Now create the controls
	CRect TempRect(0, 0, 10, 10);

	bSuccess = m_Text.Create(_T(""), WS_CHILD | WS_VISIBLE | SS_NOPREFIX | SS_LEFTNOWORDWRAP, TempRect, this, IDC_TEXT);
	if (!bSuccess)
	{
		return FALSE;
	}

	DWORD dwProgressStyle = WS_CHILD | WS_VISIBLE;
	if (bSmooth)
	{
		dwProgressStyle |= PBS_SMOOTH;
	}

	bSuccess = m_wndProgress.Create(dwProgressStyle, TempRect, this, IDC_PROGRESS);
	if (!bSuccess)
	{
		return FALSE;
	}

	bSuccess = m_CancelButton.Create(m_strCancelLabel, (m_bEnableCancel ? WS_VISIBLE : 0) | WS_CHILD | WS_TABSTOP | BS_PUSHBUTTON, TempRect, this, IDC_CANCEL);
	if (!bSuccess)
	{
		return FALSE;
	}

	m_CancelButton.SetFont(&m_font, TRUE);
	m_Text.SetFont(&m_font, TRUE);

	// Resize the whole thing according to the number of text lines, desired window width and current font
	SetWindowSize(m_nNumTextLines, 390);

	// Center and show window
	if (m_bPersistantPosition)
	{
		GetPreviousSettings();
	}
	else
	{
		CenterWindow();
	}

	Show();

	return TRUE;
}

BOOL CProgressWnd::GoModal(LPCTSTR pszTitle, BOOL bSmooth)
{
	CWnd* pMainWnd = AfxGetMainWnd();

	if (!::IsWindow(m_hWnd) && !Create(pMainWnd, pszTitle, bSmooth))
	{
		return FALSE;
	}

	// Find the main window: the last parent that is enabled
	CWnd* wnd = this;
	do
	{
		CWnd* parent = wnd->GetParent();

		if (!parent || !parent->IsWindowEnabled())
		{
			m_wRenenableWnd = wnd;
			m_wRenenableWnd->EnableWindow(FALSE);
			break;
		}

		wnd = parent;
	} while (1);

	// Re-enable this window
	EnableWindow(TRUE);

	m_bModal = TRUE;

	return TRUE;
}

void CProgressWnd::SetWindowSize(int nNumTextLines, int nWindowWidth)
{
	int nMargin = 10;
	CSize EdgeSize(::GetSystemMetrics(SM_CXEDGE), ::GetSystemMetrics(SM_CYEDGE));

	CRect TextRect, CancelRect, ProgressRect;
	CSize CancelSize(0, 0);

	// Set up a default size for the text area in case things go wrong
	TextRect.SetRect(nMargin, nMargin, nWindowWidth - 2 * nMargin, 100 + 2 * nMargin);

	// Get DrawText to tell us how tall the text area will be (while we're at it, we'll see how big the word
	// "Cancel" is)
	CDC* pDC = GetDC();
	if (pDC)
	{
		CFont* pOldFont = pDC->SelectObject(&m_font);
		CString str = _T("M");
		for (int i = 0; i < nNumTextLines - 1; i++)
		{
			str += _T("\nM");
		}
		pDC->DrawText(str, TextRect, DT_CALCRECT | DT_NOCLIP | DT_NOPREFIX);
		TextRect.right = TextRect.left + nWindowWidth;
		CancelSize = pDC->GetTextExtent(m_strCancelLabel + _T("  ")) + CSize(EdgeSize.cx * 4, EdgeSize.cy * 3);
		pDC->SelectObject(pOldFont);
		ReleaseDC(pDC);
	}

	// Work out how big (and where) the cancel button should be
	CancelRect.SetRect(TextRect.right - CancelSize.cx, TextRect.bottom + nMargin, TextRect.right, TextRect.bottom + nMargin + CancelSize.cy);
	if (!m_bEnableCancel)
	{
		CancelRect.left = CancelRect.right;
	}

	// Work out how big (and where) the progress control should be
	ProgressRect.SetRect(TextRect.left, CancelRect.top + EdgeSize.cy, CancelRect.left - nMargin, CancelRect.bottom - EdgeSize.cy);

	// Resize the main window to fit the controls
	CSize ClientSize(nMargin + TextRect.Width() + nMargin, nMargin + TextRect.Height() + nMargin + CancelRect.Height() + nMargin);

	CRect WndRect, ClientRect;
	GetWindowRect(WndRect);
	GetClientRect(ClientRect);
	WndRect.right = WndRect.left + WndRect.Width() - ClientRect.Width() + ClientSize.cx;
	WndRect.bottom = WndRect.top + WndRect.Height() - ClientRect.Height() + ClientSize.cy;
	MoveWindow(WndRect);

	// Now reposition the controls
	m_wndProgress.MoveWindow(ProgressRect);
	m_CancelButton.MoveWindow(CancelRect);
	m_Text.MoveWindow(TextRect);
}

void CProgressWnd::Clear()
{
	SetText(_T(""));
	SetPos(0);
	m_bCancelled = FALSE;
	m_nPrevPos = 0;

	if (::IsWindow(GetSafeHwnd()))
	{
		UpdateWindow();
	}
}

void CProgressWnd::Hide()
{
	if (!::IsWindow(GetSafeHwnd()))
	{
		return;
	}

	if (IsWindowVisible())
	{
		ShowWindow(SW_HIDE);
		ModifyStyle(WS_VISIBLE, 0);
	}
}

void CProgressWnd::Show()
{
	if (!::IsWindow(GetSafeHwnd()))
	{
		return;
	}

	if (!IsWindowVisible())
	{
		ModifyStyle(0, WS_VISIBLE);
		ShowWindow(SW_SHOWNA);
		RedrawWindow(NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_UPDATENOW | RDW_FRAME);
	}
}

void CProgressWnd::EnableCancelButton(BOOL bEnable)
{
	m_bEnableCancel = bEnable;

	if (m_CancelButton.GetSafeHwnd())
	{
		m_CancelButton.ShowWindow(bEnable ? SW_SHOW : SW_HIDE);
	}
}

void CProgressWnd::SetRange(int nLower, int nUpper, int nStep)
{
	if (!::IsWindow(GetSafeHwnd()))
	{
		return;
	}

	// the message takes the whole range of an int, CProgressCtrl::SetRange that of a short
	match_afx_assert(THIS_FILE, 317, -0x7FFFFFFF <= nLower && nLower <= 0x7FFFFFFF);
	match_afx_assert(THIS_FILE, 318, -0x7FFFFFFF <= nUpper && nUpper <= 0x7FFFFFFF);
	m_wndProgress.SendMessage(PBM_SETRANGE32, (WPARAM)nLower, (LPARAM)nUpper);
	m_nMaxValue = nUpper;
	m_nMinValue = nLower;
	m_nStep = nStep;
	m_wndProgress.SetStep(nStep);
}

int CProgressWnd::OffsetPos(int nPos)
{
	if (!::IsWindow(GetSafeHwnd()))
	{
		return m_nPrevPos;
	}

	Show();

	return SetPos(m_nPrevPos + nPos);
}

int CProgressWnd::StepIt()
{
	if (!::IsWindow(GetSafeHwnd()))
	{
		return m_nPrevPos;
	}

	Show();

	return SetPos(m_nPrevPos + m_nStep);
}

int CProgressWnd::SetStep(int nStep)
{
	int nOldStep = m_nStep;

	m_nStep = nStep;
	if (!::IsWindow(GetSafeHwnd()))
	{
		return nOldStep;
	}

	return m_wndProgress.SetStep(nStep);
}

int CProgressWnd::SetPos(int nPos)
{
	match_afx_assert(THIS_FILE, 366, -0x7FFFFFFF <= nPos && nPos <= 0x7FFFFFFF);

	if (!::IsWindow(GetSafeHwnd()))
	{
		return m_nPrevPos;
	}

	Show();

	CString strTitle;
	int nPercentage;

	m_nPrevPos = nPos;

	if (m_nMaxValue > m_nMinValue)
	{
		nPercentage = (int)((nPos - m_nMinValue) * 100.0 / (m_nMaxValue - m_nMinValue) + 0.5);
	}
	else
	{
		nPercentage = 0;
	}

	if (nPercentage != m_nPrevPercent)
	{
		m_nPrevPercent = nPercentage;
		strTitle.Format(_T("%s [%d%%]"), m_strTitle, nPercentage);
		SetWindowText(strTitle);
	}

	return m_wndProgress.SetPos(nPos);
}

void CProgressWnd::SetText(LPCTSTR fmt, ...)
{
	if (!::IsWindow(GetSafeHwnd()))
	{
		return;
	}

	va_list args;
	TCHAR buffer[512];

	va_start(args, fmt);
	_vstprintf_s(buffer, sizeof(buffer), fmt, args);
	va_end(args);

	m_Text.SetWindowText(buffer);
}

BOOL CProgressWnd::OnEraseBkgnd(CDC* pDC)
{
	// Fill background with dialog background color
	CBrush backBrush(GetSysColor(COLOR_BTNFACE));
	CBrush* pOldBrush = pDC->SelectObject(&backBrush);

	CRect rect;
	pDC->GetClipBox(&rect);
	pDC->PatBlt(rect.left, rect.top, rect.Width(), rect.Height(), PATCOPY);
	pDC->SelectObject(pOldBrush);

	return TRUE;
}

void CProgressWnd::OnCancel()
{
	if (m_bPersistantPosition)
	{
		SaveCurrentSettings();
	}

	m_bCancelled = TRUE;
	Hide();

	if (m_bModal)
	{
		PostMessage(WM_CLOSE);
	}

	CWnd* pWnd = AfxGetMainWnd();
	if (pWnd && ::IsWindow(pWnd->m_hWnd))
	{
		pWnd->SetForegroundWindow();
	}
}

BOOL CProgressWnd::DestroyWindow()
{
	if (m_bPersistantPosition)
	{
		SaveCurrentSettings();
	}

	if (m_bModal)
	{
		m_bModal = FALSE;

		CWnd* pMainWnd = AfxGetMainWnd();

		if (m_wRenenableWnd)
		{
			m_wRenenableWnd->EnableWindow(TRUE);
		}
	}

	return CWnd::DestroyWindow();
}

void CProgressWnd::PeekAndPump(BOOL bCancelOnESCkey)
{
	if (m_bModal && ::GetFocus() != m_hWnd)
	{
		SetFocus();
	}

	MSG msg;
	while (!m_bCancelled && ::PeekMessage(&msg, NULL, 0, 0, PM_NOREMOVE))
	{
		if (bCancelOnESCkey && msg.message == WM_CHAR && msg.wParam == VK_ESCAPE)
		{
			OnCancel();
		}

		// Cancel button disabled if modal, so we fake it
		if (m_bModal && msg.message == WM_LBUTTONUP)
		{
			CRect rect;
			m_CancelButton.GetWindowRect(rect);
			if (rect.PtInRect(msg.pt))
			{
				OnCancel();
			}
		}

		if (!AfxGetApp()->PumpMessage())
		{
			::PostQuitMessage(0);
			return;
		}
	}
}

void CProgressWnd::GetPreviousSettings()
{
	int x = AfxGetApp()->GetProfileInt(szSection, szEntryX, -1);
	int y = AfxGetApp()->GetProfileInt(szSection, szEntryY, -1);

	if (x >= 0 && x < GetSystemMetrics(SM_CXSCREEN) && y >= 0 && y < GetSystemMetrics(SM_CYSCREEN))
	{
		SetWindowPos(NULL, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
	}
	else
	{
		CenterWindow();
	}
}

void CProgressWnd::SaveCurrentSettings()
{
	if (!::IsWindow(m_hWnd))
	{
		return;
	}

	CRect rect;
	GetWindowRect(rect);

	AfxGetApp()->WriteProfileInt(szSection, szEntryX, rect.left);
	AfxGetApp()->WriteProfileInt(szSection, szEntryY, rect.top);
}
