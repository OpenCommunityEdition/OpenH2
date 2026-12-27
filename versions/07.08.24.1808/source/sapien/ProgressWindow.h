// ProgressWindow.h : header file
//
// Written by Chris Maunder (chrismaunder@codeguru.com)
// Copyright 1998.
//
// CProgressWnd is a drop-in popup progress window for use in
// programs that a time consuming. Check out the accompanying HTML 
// doc file for details.
//
// This code may be used in compiled form in any way you desire. This
// file may be redistributed by any means PROVIDING it is not sold for
// profit without the authors written consent, and providing that this
// notice and the authors name is included. If the source code in 
// this file is used in any commercial application then an email to 
// me would be nice.
//
// This file is provided "as is" with no expressed or implied warranty.
// The author accepts no liability if it causes any damage to your
// computer, causes your pet cat to fall ill, increases baldness or
// makes you car start emitting strange noises when you start it up.
//
// Expect bugs.
// 
// Please use and enjoy. Please let me know of any bugs/mods/improvements 
// that you have found/implemented and I will fix/incorporate them into this
// file. 
//
// Changed for sapien: uses WTL instead of MFC.

#ifndef __PROGRESS_WINDOW_H__
#define __PROGRESS_WINDOW_H__
#pragma once

/////////////////////////////////////////////////////////////////////////////
// CProgressWindow window

class CProgressWindow : public CWindowImpl<CProgressWindow>
{
// Construction/Destruction
public:
    CProgressWindow();
    CProgressWindow(HWND hWndParent, LPCTSTR pszTitle, BOOL bSmooth = FALSE);
    virtual ~CProgressWindow();

    BOOL Create(HWND hWndParent, LPCTSTR pszTitle, BOOL bSmooth = FALSE);

    DECLARE_WND_CLASS_EX(_T("ProgressWindow"), CS_OWNDC|CS_HREDRAW|CS_VREDRAW, COLOR_BTNFACE)

protected:
    void CommonConstruct();

// Operations
public:
    void SetRange(int nLower, int nUpper, int nStep = 1);
                                                    // Set range and step size
    int SetPos(int nPos);                           // Same as CProgressCtrl
    int OffsetPos(int nPos);                        // Same as CProgressCtrl
    int SetStep(int nStep);                         // Same as CProgressCtrl
    int StepIt();                                   // Same as CProgressCtrl

    void __cdecl SetText(LPCTSTR fmt, ...);         // Set text in text area

    void Clear();                                   // Clear text, reset bar
    void Hide();                                    // Hide window
    void Show();                                    // Show window

    void EnableCancelButton(BOOL bEnable);          // Show or hide "Cancel"
    BOOL Cancelled() { return m_bCancelled; }       // Was "Cancel" hit?

    void SetWindowSize(int nNumTextLines, int nWindowWidth = 390);

// Implementation
protected:
    BOOL m_bCancelButton;
    BOOL m_bCancelled;
    BOOL m_bModal;
    BOOL m_bPersistantPosition;
    int  m_nPrevPos, m_nPrevPercent;
    int  m_nStep;
    int  m_nMaxValue, m_nMinValue;
    int  m_nNumTextLines;

    CStatic          m_Text;
    CProgressBarCtrl m_wndProgress;
    CButton          m_CancelButton;
    CString          m_strTitle,
                     m_strCancelLabel;
    CFont            m_font;

// Message map functions
protected:
    virtual BOOL ProcessWindowMessage(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, LRESULT& lResult, DWORD dwMsgMapID = 0);

    LRESULT OnEraseBkgnd(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
    LRESULT OnCancel(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL& bHandled)
    {
        m_bCancelled = TRUE;
        Hide();

        if (m_bModal)
            PostMessage(WM_CLOSE);

        return 0;
    }
};

#endif // __PROGRESS_WINDOW_H__
