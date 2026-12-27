/* ---------- headers */

#include "stdafx.h"
#include "guerilla/CoolDialogBar.h"

#undef THIS_FILE
static char THIS_FILE[] = ".\\CoolDialogBar.cpp";

/* ---------- message map */

BEGIN_MESSAGE_MAP(CCoolDialogBar, CControlBar)
	ON_WM_LBUTTONUP()
	ON_WM_MOUSEMOVE()
	ON_WM_SETCURSOR()
	ON_WM_WINDOWPOSCHANGED()
	ON_WM_NCPAINT()
	ON_WM_NCLBUTTONDOWN()
	ON_WM_NCHITTEST()
	ON_WM_NCCALCSIZE()
	ON_WM_LBUTTONDOWN()
	ON_WM_CAPTURECHANGED()
	ON_WM_LBUTTONDBLCLK()
	ON_WM_NCLBUTTONDBLCLK()
	ON_WM_ERASEBKGND()
	ON_WM_SIZE()
	ON_WM_NCLBUTTONUP()
END_MESSAGE_MAP()

/* ---------- code */

CCoolDialogBar::CCoolDialogBar() :
	m_clrBtnHilight(::GetSysColor(COLOR_BTNHILIGHT)),
	m_clrBtnShadow(::GetSysColor(COLOR_BTNSHADOW))
{
	m_sizeMin = CSize(32, 32);
	m_sizeHorz = CSize(200, 200);
	m_sizeVert = CSize(200, 200);
	m_sizeFloat = CSize(200, 200);
	m_bTracking = FALSE;
	m_bInRecalcNC = FALSE;
	m_cxEdge = 6;
	m_cxBorder = 3;
	m_cxGripper = 20;
	m_pDialog = NULL;
	m_brushBkgd.CreateSolidBrush(::GetSysColor(COLOR_BTNFACE));
	m_cyBorder = 3;
	m_cyCaption = ::GetSystemMetrics(SM_CYSMCAPTION);
	m_cxMin = ::GetSystemMetrics(SM_CXMIN);
	m_cyMin = ::GetSystemMetrics(SM_CYMIN);
}

CCoolDialogBar::~CCoolDialogBar()
{
}

void CCoolDialogBar::OnUpdateCmdUI(CFrameWnd* pTarget, BOOL bDisableIfNoHndler)
{
	UpdateDialogControls(pTarget, bDisableIfNoHndler);
}

CSize CCoolDialogBar::CalcFixedLayout(BOOL bStretch, BOOL bHorz)
{
	CRect rc;

	m_pDockSite->GetControlBar(AFX_IDW_DOCKBAR_TOP)->GetWindowRect(rc);
	int nHorzDockBarWidth = bStretch ? 32767 : rc.Width() + 4;
	m_pDockSite->GetControlBar(AFX_IDW_DOCKBAR_LEFT)->GetWindowRect(rc);
	int nVertDockBarHeight = bStretch ? 32767 : rc.Height() + 4;

	if (IsFloating())
	{
		return m_sizeFloat;
	}
	else if (bHorz)
	{
		return CSize(nHorzDockBarWidth, m_sizeHorz.cy);
	}
	else
	{
		return CSize(m_sizeVert.cx, nVertDockBarHeight);
	}
}

CSize CCoolDialogBar::CalcDynamicLayout(int nLength, DWORD dwMode)
{
	if (IsFloating())
	{
		GetParent()->GetParent()->ModifyStyle(MFS_4THICKFRAME, 0);
	}

	if (dwMode & (LM_HORZDOCK | LM_VERTDOCK))
	{
		SetWindowPos(NULL, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
		m_pDockSite->RecalcLayout();
		return CControlBar::CalcDynamicLayout(nLength, dwMode);
	}

	if (dwMode & LM_MRUWIDTH)
	{
		return m_sizeFloat;
	}

	if (dwMode & LM_COMMIT)
	{
		m_sizeFloat.cx = nLength;
		return m_sizeFloat;
	}

	if (IsFloating())
	{
		RECT window_rect;
		POINT cursor_pt;

		GetCursorPos(&cursor_pt);
		GetParent()->GetParent()->GetWindowRect(&window_rect);

		switch (m_pDockContext->m_nHitTest)
		{
		case HTTOPLEFT:
			m_sizeFloat.cx = max(window_rect.right - cursor_pt.x, m_cxMin) - m_cxBorder;
			m_sizeFloat.cy = max(window_rect.bottom - m_cyCaption - cursor_pt.y, m_cyMin) - 1;
			m_pDockContext->m_rectFrameDragHorz.top = min(cursor_pt.y, window_rect.bottom - m_cyCaption - m_cyMin) - m_cyBorder;
			m_pDockContext->m_rectFrameDragHorz.left = min(cursor_pt.x, window_rect.right - m_cxMin) - 1;
			return m_sizeFloat;

		case HTTOPRIGHT:
			m_sizeFloat.cx = max(cursor_pt.x - window_rect.left, m_cxMin);
			m_sizeFloat.cy = max(window_rect.bottom - m_cyCaption - cursor_pt.y, m_cyMin) - 1;
			m_pDockContext->m_rectFrameDragHorz.top = min(cursor_pt.y, window_rect.bottom - m_cyCaption - m_cyMin) - m_cyBorder;
			return m_sizeFloat;

		case HTBOTTOMLEFT:
			m_sizeFloat.cx = max(window_rect.right - cursor_pt.x, m_cxMin) - m_cxBorder;
			m_sizeFloat.cy = max(cursor_pt.y - window_rect.top - m_cyCaption, m_cyMin);
			m_pDockContext->m_rectFrameDragHorz.left = min(cursor_pt.x, window_rect.right - m_cxMin) - 1;
			return m_sizeFloat;

		case HTBOTTOMRIGHT:
			m_sizeFloat.cx = max(cursor_pt.x - window_rect.left, m_cxMin);
			m_sizeFloat.cy = max(cursor_pt.y - window_rect.top - m_cyCaption, m_cyMin);
			return m_sizeFloat;
		}
	}

	if (dwMode & LM_LENGTHY)
	{
		return CSize(m_sizeFloat.cx, m_sizeFloat.cy = max(m_sizeMin.cy, nLength));
	}
	else
	{
		return CSize(max(m_sizeMin.cx, nLength), m_sizeFloat.cy);
	}
}

BOOL CCoolDialogBar::Create(CWnd* pParentWnd, CDialog* pDialog, const CString& pTitle, UINT nID, DWORD dwStyle)
{
	::AfxAssertValidObject(pParentWnd, THIS_FILE, 75);
	match_afx_assert(THIS_FILE, 76, !((dwStyle & CBRS_SIZE_FIXED) && (dwStyle & CBRS_SIZE_DYNAMIC)));

	m_dwStyle = dwStyle & CBRS_ALL;

	CString wndclass = ::AfxRegisterWndClass(CS_DBLCLKS, ::LoadCursor(NULL, IDC_ARROW), m_brushBkgd, 0);

	if (!CWnd::Create(wndclass, pTitle, dwStyle, CRect(0, 0, 0, 0), pParentWnd, 0))
	{
		return FALSE;
	}

	m_pDialog = pDialog;
	m_pDialog->Create(nID, this);

	CRect rc;

	m_pDialog->GetWindowRect(rc);
	m_sizeHorz = m_sizeVert = m_sizeFloat = rc.Size();
	m_sizeHorz.cy += m_cxEdge + m_cxBorder;
	m_sizeVert.cx += m_cxEdge + m_cxBorder;
	SetDlgCtrlID(nID);

	return TRUE;
}

void CCoolDialogBar::OnWindowPosChanged(WINDOWPOS* lpwndpos)
{
	CControlBar::OnWindowPosChanged(lpwndpos);

	if (!::IsWindow(m_hWnd) || !m_pDialog)
	{
		return;
	}

	if (!::IsWindow(m_pDialog->m_hWnd))
	{
		return;
	}

	if (m_bInRecalcNC)
	{
		CRect rc;

		GetClientRect(rc);
		m_pDialog->MoveWindow(rc);
		return;
	}

	UINT nDockBarID = GetParent()->GetDlgCtrlID();

	if (nDockBarID == m_nDockBarID && (lpwndpos->flags & SWP_NOSIZE) && (m_dwStyle & CBRS_BORDER_ANY) != CBRS_BORDER_ANY)
	{
		return;
	}

	m_nDockBarID = nDockBarID;
	m_bInRecalcNC = TRUE;
	SetWindowPos(NULL, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOZORDER | SWP_FRAMECHANGED);
	m_bInRecalcNC = FALSE;
}

BOOL CCoolDialogBar::OnSetCursor(CWnd* pWnd, UINT nHitTest, UINT message)
{
	if (nHitTest != HTSIZE || m_bTracking)
	{
		return CControlBar::OnSetCursor(pWnd, nHitTest, message);
	}

	if (IsHorz())
	{
		SetCursor(::LoadCursor(NULL, IDC_SIZENS));
	}
	else
	{
		SetCursor(::LoadCursor(NULL, IDC_SIZEWE));
	}

	return TRUE;
}

void CCoolDialogBar::OnLButtonUp(UINT nFlags, CPoint point)
{
	if (!m_bTracking)
	{
		CControlBar::OnLButtonUp(nFlags, point);
	}
	else
	{
		ClientToWnd(point);
		StopTracking(TRUE);
	}
}

void CCoolDialogBar::OnMouseMove(UINT nFlags, CPoint point)
{
	if (IsFloating() || !m_bTracking)
	{
		CControlBar::OnMouseMove(nFlags, point);
		return;
	}

	CPoint cpt = m_rectTracker.CenterPoint();

	ClientToWnd(point);

	if (IsHorz())
	{
		if (cpt.y != point.y)
		{
			OnInvertTracker(m_rectTracker);
			m_rectTracker.OffsetRect(0, point.y - cpt.y);
			OnInvertTracker(m_rectTracker);
		}
	}
	else
	{
		if (cpt.x != point.x)
		{
			OnInvertTracker(m_rectTracker);
			m_rectTracker.OffsetRect(point.x - cpt.x, 0);
			OnInvertTracker(m_rectTracker);
		}
	}
}

void CCoolDialogBar::OnCaptureChanged(CWnd* pWnd)
{
	if (m_bTracking && pWnd != this)
	{
		StopTracking(FALSE);
	}

	CControlBar::OnCaptureChanged(pWnd);
}

void CCoolDialogBar::OnNcCalcSize(BOOL bCalcValidRects, NCCALCSIZE_PARAMS* lpncsp)
{
	GetWindowRect(m_rectBorder);
	m_rectBorder = CRect(0, 0, m_rectBorder.Width(), m_rectBorder.Height());

	DWORD dwBorderStyle = m_dwStyle | CBRS_BORDER_ANY;

	switch (m_nDockBarID)
	{
	case AFX_IDW_DOCKBAR_TOP:
		dwBorderStyle &= ~CBRS_BORDER_BOTTOM;
		lpncsp->rgrc[0].left += m_cxGripper;
		lpncsp->rgrc[0].bottom += -m_cxEdge;
		lpncsp->rgrc[0].top += m_cxBorder;
		lpncsp->rgrc[0].right += -m_cxBorder;
		m_rectBorder.top = m_rectBorder.bottom - m_cxEdge;
		break;

	case AFX_IDW_DOCKBAR_BOTTOM:
		dwBorderStyle &= ~CBRS_BORDER_TOP;
		lpncsp->rgrc[0].left += m_cxGripper;
		lpncsp->rgrc[0].top += m_cxEdge;
		lpncsp->rgrc[0].bottom += -m_cxBorder;
		lpncsp->rgrc[0].right += -m_cxBorder;
		m_rectBorder.bottom = m_rectBorder.top + m_cxEdge;
		break;

	case AFX_IDW_DOCKBAR_LEFT:
		dwBorderStyle &= ~CBRS_BORDER_RIGHT;
		lpncsp->rgrc[0].right += -m_cxEdge;
		lpncsp->rgrc[0].left += m_cxBorder;
		lpncsp->rgrc[0].bottom += -m_cxBorder;
		lpncsp->rgrc[0].top += m_cxGripper;
		m_rectBorder.left = m_rectBorder.right - m_cxEdge;
		break;

	case AFX_IDW_DOCKBAR_RIGHT:
		dwBorderStyle &= ~CBRS_BORDER_LEFT;
		lpncsp->rgrc[0].left += m_cxEdge;
		lpncsp->rgrc[0].right += -m_cxBorder;
		lpncsp->rgrc[0].bottom += -m_cxBorder;
		lpncsp->rgrc[0].top += m_cxGripper;
		m_rectBorder.right = m_rectBorder.left + m_cxEdge;
		break;

	default:
		m_rectBorder.SetRectEmpty();
		break;
	}

	SetBarStyle(dwBorderStyle);
}

void CCoolDialogBar::OnNcPaint()
{
	EraseNonClient();

	CWindowDC dc(this);

	dc.Draw3dRect(m_rectBorder, ::GetSysColor(COLOR_BTNHIGHLIGHT), ::GetSysColor(COLOR_BTNSHADOW));
	DrawGripper(dc);
}

void CCoolDialogBar::OnNcLButtonDown(UINT nHitTest, CPoint point)
{
	if (m_bTracking)
	{
		return;
	}

	m_bClosePressed = FALSE;
	m_bUndockPressed = FALSE;

	if (nHitTest == HTSYSMENU && !IsFloating())
	{
		m_bClosePressed = TRUE;
	}
	else if (nHitTest == HTMINBUTTON && !IsFloating())
	{
		m_bUndockPressed = TRUE;
	}
	else if (nHitTest == HTCAPTION && !IsFloating() && m_pDockBar)
	{
		match_afx_assert(THIS_FILE, 380, m_pDockContext != NULL);
		m_pDockContext->StartDrag(point);
	}
	else if (nHitTest == HTSIZE && !IsFloating())
	{
		StartTracking();
	}
	else
	{
		CControlBar::OnNcLButtonDown(nHitTest, point);
	}
}

void CCoolDialogBar::OnNcLButtonUp(UINT nHitTest, CPoint point)
{
	if (m_bClosePressed && nHitTest == HTSYSMENU && !IsFloating())
	{
		GetDockingFrame()->ShowControlBar(this, FALSE, FALSE);
	}
	else if (m_bUndockPressed && nHitTest == HTMINBUTTON && !IsFloating())
	{
		m_pDockContext->ToggleDocking();
	}
	else
	{
		CControlBar::OnNcLButtonUp(nHitTest, point);
	}

	m_bClosePressed = FALSE;
	m_bUndockPressed = FALSE;
}

LRESULT CCoolDialogBar::OnNcHitTest(CPoint point)
{
	if (IsFloating())
	{
		return CControlBar::OnNcHitTest(point);
	}

	CRect rc;

	GetWindowRect(rc);
	point.Offset(-rc.left, -rc.top);

	if (m_rectClose.PtInRect(point))
	{
		return HTSYSMENU;
	}
	else if (m_rectUndock.PtInRect(point))
	{
		return HTMINBUTTON;
	}
	else if (m_rectGripper.PtInRect(point))
	{
		return HTCAPTION;
	}
	else if (m_rectBorder.PtInRect(point))
	{
		return HTSIZE;
	}
	else
	{
		return CControlBar::OnNcHitTest(point);
	}
}

void CCoolDialogBar::OnLButtonDown(UINT nFlags, CPoint point)
{
	if (m_pDockBar)
	{
		match_afx_assert(THIS_FILE, 435, m_pDockContext != NULL);
		ClientToScreen(&point);
		m_pDockContext->StartDrag(point);
	}
	else
	{
		CWnd::OnLButtonDown(nFlags, point);
	}
}

void CCoolDialogBar::OnLButtonDblClk(UINT nFlags, CPoint point)
{
	if (m_pDockBar)
	{
		match_afx_assert(THIS_FILE, 451, m_pDockContext != NULL);
		m_pDockContext->ToggleDocking();
	}
	else
	{
		CWnd::OnLButtonDblClk(nFlags, point);
	}
}

void CCoolDialogBar::StartTracking()
{
	SetCapture();
	RedrawWindow(NULL, NULL, RDW_ALLCHILDREN | RDW_UPDATENOW);
	m_pDockSite->LockWindowUpdate();

	m_ptOld = m_rectBorder.CenterPoint();
	m_bTracking = TRUE;
	m_rectTracker = m_rectBorder;

	if (!IsHorz())
	{
		m_rectTracker.bottom -= 4;
	}

	OnInvertTracker(m_rectTracker);
}

void CCoolDialogBar::StopTracking(BOOL bAccept)
{
	OnInvertTracker(m_rectTracker);
	m_pDockSite->UnlockWindowUpdate();
	m_bTracking = FALSE;
	ReleaseCapture();

	if (!bAccept)
	{
		return;
	}

	int maxsize, minsize, newsize;
	CRect rcc;

	m_pDockSite->GetWindowRect(rcc);
	newsize = IsHorz() ? m_sizeHorz.cy : m_sizeVert.cx;
	maxsize = newsize + (IsHorz() ? rcc.Height() : rcc.Width());
	minsize = IsHorz() ? m_sizeMin.cy : m_sizeMin.cx;

	CPoint point = m_rectTracker.CenterPoint();

	switch (m_nDockBarID)
	{
	case AFX_IDW_DOCKBAR_TOP:
		newsize += point.y - m_ptOld.y;
		break;

	case AFX_IDW_DOCKBAR_BOTTOM:
		newsize += -point.y + m_ptOld.y;
		break;

	case AFX_IDW_DOCKBAR_LEFT:
		newsize += point.x - m_ptOld.x;
		break;

	case AFX_IDW_DOCKBAR_RIGHT:
		newsize += -point.x + m_ptOld.x;
		break;
	}

	newsize = max(minsize, min(maxsize, newsize));

	if (IsHorz())
	{
		m_sizeHorz.cy = newsize;
	}
	else
	{
		m_sizeVert.cx = newsize;
	}

	m_pDockSite->RecalcLayout();
}

void CCoolDialogBar::OnInvertTracker(const CRect& rect)
{
	::AfxAssertValidObject(this, THIS_FILE, 527);
	match_afx_assert(THIS_FILE, 528, !rect.IsRectEmpty());
	match_afx_assert(THIS_FILE, 529, m_bTracking);

	CRect rct = rect;
	CRect rcc;
	CRect rcf;

	GetWindowRect(rcc);
	m_pDockSite->GetWindowRect(rcf);
	rct.OffsetRect(rcc.left - rcf.left, rcc.top - rcf.top);
	rct.DeflateRect(1, 1);

	CDC* pDC = m_pDockSite->GetDCEx(NULL, DCX_WINDOW | DCX_CACHE | DCX_LOCKWINDOWUPDATE);
	CBrush* pBrush = CDC::GetHalftoneBrush();
	HBRUSH hOldBrush = NULL;

	if (pBrush)
	{
		hOldBrush = (HBRUSH)::SelectObject(pDC->m_hDC, pBrush->m_hObject);
	}

	pDC->PatBlt(rct.left, rct.top, rct.Width(), rct.Height(), PATINVERT);

	if (hOldBrush)
	{
		::SelectObject(pDC->m_hDC, hOldBrush);
	}

	m_pDockSite->ReleaseDC(pDC);
}

void CCoolDialogBar::DrawGripper(CDC& dc)
{
	if (m_dwStyle & CBRS_FLOATING)
	{
		return;
	}

	m_pDockSite->RecalcLayout();

	CRect gripper;

	GetWindowRect(gripper);
	ScreenToClient(gripper);
	gripper.OffsetRect(-gripper.left, -gripper.top);

	if (m_dwStyle & CBRS_ORIENT_HORZ)
	{
		m_rectGripper.top = gripper.top + 40;
		m_rectGripper.bottom = gripper.bottom;
		m_rectGripper.left = gripper.left;
		m_rectGripper.right = gripper.left + 20;

		m_rectClose.left = gripper.left + 7;
		m_rectClose.right = m_rectClose.left + 12;
		m_rectClose.top = gripper.top + 10;
		m_rectClose.bottom = m_rectClose.top + 12;
		dc.DrawFrameControl(m_rectClose, DFC_CAPTION, DFCS_CAPTIONCLOSE);

		m_rectUndock = m_rectClose;
		m_rectUndock.OffsetRect(0, 13);

		gripper.top += 24;
		gripper.bottom -= 10;
		gripper.left += 10;
		gripper.right = gripper.left + 3;
		dc.Draw3dRect(gripper, m_clrBtnHilight, m_clrBtnShadow);
		gripper.OffsetRect(4, 0);
		dc.Draw3dRect(gripper, m_clrBtnHilight, m_clrBtnShadow);
	}
	else
	{
		m_rectGripper.top = gripper.top;
		m_rectGripper.bottom = gripper.top + 20;
		m_rectGripper.left = gripper.left;
		m_rectGripper.right = gripper.right - 40;

		m_rectClose.right = gripper.right - 10;
		m_rectClose.left = m_rectClose.right - 11;
		m_rectClose.top = gripper.top + 7;
		m_rectClose.bottom = m_rectClose.top + 11;
		dc.DrawFrameControl(m_rectClose, DFC_CAPTION, DFCS_CAPTIONCLOSE);

		m_rectUndock = m_rectClose;
		m_rectUndock.OffsetRect(-13, 0);

		gripper.right -= 24;
		gripper.left += 10;
		gripper.top += 10;
		gripper.bottom = gripper.top + 3;
		dc.Draw3dRect(gripper, m_clrBtnHilight, m_clrBtnShadow);
		gripper.OffsetRect(0, 4);
		dc.Draw3dRect(gripper, m_clrBtnHilight, m_clrBtnShadow);
	}
}

void CCoolDialogBar::OnNcLButtonDblClk(UINT nHitTest, CPoint point)
{
	if (m_pDockBar && nHitTest == HTCAPTION)
	{
		match_afx_assert(THIS_FILE, 658, m_pDockContext != NULL);
		m_pDockContext->ToggleDocking();
	}
	else
	{
		CWnd::OnNcLButtonDblClk(nHitTest, point);
	}
}

BOOL CCoolDialogBar::OnEraseBkgnd(CDC* pDC)
{
	CRect rc;

	m_pDialog->GetWindowRect(&rc);
	ScreenToClient(&rc);
	ValidateRect(&rc);
	InvalidateRect(&rc, FALSE);

	return CControlBar::OnEraseBkgnd(pDC);
}
