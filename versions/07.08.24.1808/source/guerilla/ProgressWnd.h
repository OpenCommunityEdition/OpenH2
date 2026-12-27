#ifndef __PROGRESSWND_H__
#define __PROGRESSWND_H__
#pragma once

// CProgressWnd: a popup window with a progress bar, a line of text and a cancel button.
//
// Written by Chris Maunder, Copyright 1998, published as "A Popup Progress Window":
// https://www.codeproject.com/Articles/73/A-Popup-Progress-Window
//
// The author allows any use in compiled form, and redistribution of the source as long as it is not sold
// for profit without the author's written consent and the author's name is included. It is provided "as is",
// without warranty of any kind.
//
// This copy has been changed: EnableCancelButton, and SetPos respects the lower limit.

/* ---------- types */

class CProgressWnd : public CWnd
{
public:
	CProgressWnd();
	CProgressWnd(CWnd* pParent, LPCTSTR pszTitle, BOOL bSmooth = FALSE);
	virtual ~CProgressWnd();

	BOOL Create(CWnd* pParent, LPCTSTR pszTitle, BOOL bSmooth = FALSE);
	BOOL GoModal(LPCTSTR pszTitle = _T("Progress"), BOOL bSmooth = FALSE);

	void SetRange(int nLower, int nUpper, int nStep = 1);
	int OffsetPos(int nPos);
	int StepIt();
	int SetStep(int nStep);
	int SetPos(int nPos);

	void SetText(LPCTSTR fmt, ...);

	void Clear();
	void Hide();
	void Show();

	BOOL Cancelled()
	{
		return m_bCancelled;
	}

	void EnableCancelButton(BOOL bEnable);

	void SetWindowSize(int nNumTextLines, int nWindowWidth = 390);

	void PeekAndPump(BOOL bCancelOnESCkey = TRUE);

	virtual BOOL DestroyWindow();

protected:
	void CommonConstruct();

	void GetPreviousSettings();
	void SaveCurrentSettings();

	CWnd* m_wRenenableWnd;

	BOOL m_bEnableCancel;
	BOOL m_bCancelled;
	BOOL m_bModal;
	BOOL m_bPersistantPosition;

	int m_nPrevPos;
	int m_nPrevPercent;
	int m_nStep;
	int m_nMaxValue;
	int m_nMinValue;
	int m_nNumTextLines;

	CStatic m_Text;
	CProgressCtrl m_wndProgress;
	CButton m_CancelButton;
	CString m_strTitle;
	CString m_strCancelLabel;
	CFont m_font;

	afx_msg BOOL OnEraseBkgnd(CDC* pDC);
	afx_msg void OnCancel();

	DECLARE_MESSAGE_MAP()
};

#endif // __PROGRESSWND_H__
