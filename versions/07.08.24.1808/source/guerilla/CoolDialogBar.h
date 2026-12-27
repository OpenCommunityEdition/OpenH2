#ifndef __COOLDIALOGBAR_H__
#define __COOLDIALOGBAR_H__
#pragma once

/* ---------- headers */

#include <afxpriv.h>

/* ---------- types */

/* a docking bar that holds a dialog and can be resized; the class was published on codeguru.com, see docs/project.md */
class CCoolDialogBar : public CControlBar
{
public:
	CCoolDialogBar();
	virtual ~CCoolDialogBar();

	virtual void OnUpdateCmdUI(CFrameWnd* pTarget, BOOL bDisableIfNoHndler);
	virtual CSize CalcFixedLayout(BOOL bStretch, BOOL bHorz);
	virtual CSize CalcDynamicLayout(int nLength, DWORD dwMode);
	virtual BOOL Create(CWnd* pParentWnd, CDialog* pDialog, const CString& pTitle, UINT nID, DWORD dwStyle = WS_CHILD | WS_VISIBLE | CBRS_LEFT);

	void StartTracking();
	void StopTracking(BOOL bAccept);
	void OnInvertTracker(const CRect& rect);

	BOOL IsHorz() const
	{
		return m_nDockBarID == AFX_IDW_DOCKBAR_TOP || m_nDockBarID == AFX_IDW_DOCKBAR_BOTTOM;
	}

	CPoint& ClientToWnd(CPoint& point)
	{
		if (m_nDockBarID == AFX_IDW_DOCKBAR_BOTTOM)
		{
			point.y += m_cxEdge;
		}
		else if (m_nDockBarID == AFX_IDW_DOCKBAR_RIGHT)
		{
			point.x += m_cxEdge;
		}

		return point;
	}

protected:
	void DrawGripper(CDC& dc);

	afx_msg void OnLButtonUp(UINT nFlags, CPoint point);
	afx_msg void OnMouseMove(UINT nFlags, CPoint point);
	afx_msg BOOL OnSetCursor(CWnd* pWnd, UINT nHitTest, UINT message);
	afx_msg void OnWindowPosChanged(WINDOWPOS* lpwndpos);
	afx_msg void OnNcPaint();
	afx_msg void OnNcLButtonDown(UINT nHitTest, CPoint point);
	afx_msg LRESULT OnNcHitTest(CPoint point);
	afx_msg void OnNcCalcSize(BOOL bCalcValidRects, NCCALCSIZE_PARAMS* lpncsp);
	afx_msg void OnLButtonDown(UINT nFlags, CPoint point);
	afx_msg void OnCaptureChanged(CWnd* pWnd);
	afx_msg void OnLButtonDblClk(UINT nFlags, CPoint point);
	afx_msg void OnNcLButtonDblClk(UINT nHitTest, CPoint point);
	afx_msg BOOL OnEraseBkgnd(CDC* pDC);
	afx_msg void OnNcLButtonUp(UINT nHitTest, CPoint point);

	DECLARE_MESSAGE_MAP()

	COLORREF m_clrBtnHilight;
	COLORREF m_clrBtnShadow;
	CSize m_sizeMin;
	CSize m_sizeHorz;
	CSize m_sizeVert;
	CSize m_sizeFloat;
	CRect m_rectBorder;
	CRect m_rectTracker;
	UINT m_nDockBarID;
	CPoint m_ptOld;
	BOOL m_bTracking;
	BOOL m_bInRecalcNC;
	BOOL m_bClosePressed;
	BOOL m_bUndockPressed;
	int m_cxEdge;
	CRect m_rectUndock;
	CRect m_rectClose;
	CRect m_rectGripper;
	int m_cxGripper;
	int m_cxBorder;
	CDialog* m_pDialog;
	CBrush m_brushBkgd;
	int m_cyBorder;
	int m_cxMin;
	int m_cyMin;
	int m_cyCaption;
};

#endif // __COOLDIALOGBAR_H__
