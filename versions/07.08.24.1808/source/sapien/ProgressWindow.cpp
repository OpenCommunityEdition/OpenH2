//
// Written by Chris Maunder (chrismaunder@codeguru.com)
// Copyright 1998.
//
// CProgressWnd is a drop-in popup progress window for use in
// programs that a time consuming. Check out the header file
// or the accompanying HTML doc file for details.
//
// This code may be used in compiled form in any way you desire. This
// file may be redistributed by any means PROVIDING it is not sold for
// profit without the authors written consent, and providing that this
// notice and the authors name is included. If the source code in 
// this file is used in any commercial application then an email to
// the me would be nice.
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
// Updated May 18 1998 - added PeekAndPump function to allow modal operation,
//                       with optional "Cancel on ESC" (Michael <mbh-ep@post5.tele.dk>)
//         Nov 27 1998 - Removed modal stuff from PeekAndPump
//         Dec 18 1998 - added WS_EX_TOPMOST to the creation flag
//
// Changed for sapien: uses WTL instead of MFC.

#include "stdafx.h"
#include "sapien/ProgressWindow.h"
#include "math/real_math.h"

#include "architect/h2alang/h2alang.h"

#include <new>

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\progresswindow.cpp"

#define IDC_CANCEL   10
#define IDC_TEXT     11
#define IDC_PROGRESS 12

LPCTSTR szSection = _T("Settings");
LPCTSTR szEntryX  = _T("X");
LPCTSTR szEntryY  = _T("Y");

/////////////////////////////////////////////////////////////////////////////
// CProgressWindow

CProgressWindow::CProgressWindow()
{
    CommonConstruct();
}

CProgressWindow::CProgressWindow(HWND hWndParent, LPCTSTR pszTitle, BOOL bSmooth /* = FALSE */)
{
    CommonConstruct();
    m_strTitle = pszTitle;

    Create(hWndParent, pszTitle, bSmooth);
}

void CProgressWindow::CommonConstruct()
{
    m_nNumTextLines  = 4;
    m_nPrevPos       = 0;
    m_nPrevPercent   = 0;
    m_nStep          = 1;
    m_nMinValue      = 0;
    m_nMaxValue      = 100;

    m_strTitle       = _T("Progress");
    m_strCancelLabel = _T(" Cancel ");
    m_bCancelled     = FALSE;
    m_bModal         = FALSE;
    m_bCancelButton  = TRUE;

    m_bPersistantPosition = TRUE;   // saves and restores position automatically
}

CProgressWindow::~CProgressWindow()
{
    DestroyWindow();
}

BOOL CProgressWindow::Create(HWND hWndParent, LPCTSTR pszTitle, BOOL bSmooth /* = FALSE */)
{
    match_line_base(96);
    BOOL bSuccess;

    // Get the system window message font for use in the cancel button and text area
    NONCLIENTMETRICS ncm;
    ncm.cbSize = sizeof(NONCLIENTMETRICS);
    match_warn(THIS_FILE, __LINE__Var + 6, SystemParametersInfo(SPI_GETNONCLIENTMETRICS, sizeof(NONCLIENTMETRICS), &ncm, 0));
    m_font.CreateFontIndirect(&(ncm.lfMessageFont)); 

    // Create popup window
    CRect rc(0,0,390,130);
    m_hWnd = CWindowImpl<CProgressWindow>::Create(hWndParent, rc, pszTitle,
                                                  WS_POPUP|WS_BORDER|WS_CAPTION,
                                                  WS_EX_DLGMODALFRAME);
    if (!m_hWnd) return FALSE;

    // Now create the controls
    CRect TempRect(0,0,10,10);

    bSuccess = m_Text.Create(*this, TempRect, NULL,
                             WS_CHILD|WS_VISIBLE|SS_NOPREFIX|SS_LEFTNOWORDWRAP) != NULL;
    if (!bSuccess) return FALSE;
    m_Text.SetDlgCtrlID(IDC_TEXT);

    DWORD dwProgressStyle = WS_CHILD|WS_VISIBLE;
#ifdef PBS_SMOOTH    
    if (bSmooth)
       dwProgressStyle |= PBS_SMOOTH;
#endif
    bSuccess = m_wndProgress.Create(*this, TempRect, NULL, dwProgressStyle) != NULL;
    if (!bSuccess) return FALSE;
    m_wndProgress.SetDlgCtrlID(IDC_PROGRESS);

    bSuccess = m_CancelButton.Create(*this, TempRect, m_strCancelLabel, 
                                     (m_bCancelButton ? WS_VISIBLE : 0)|WS_CHILD|WS_TABSTOP|BS_PUSHBUTTON) != NULL;
    if (!bSuccess) return FALSE;
    m_CancelButton.SetDlgCtrlID(IDC_CANCEL);

    m_CancelButton.SetFont(m_font, TRUE);
    m_Text.SetFont(m_font, TRUE);

    // Resize the whole thing according to the number of text lines, desired window
    // width and current font.
    SetWindowSize(m_nNumTextLines, 390);

    // Center and show window
    CenterWindow();

    Show();

    return TRUE;
}

void CProgressWindow::SetWindowSize(int nNumTextLines, int nWindowWidth /*=390*/)
{
    int nMargin = 10;
    CSize EdgeSize(::GetSystemMetrics(SM_CXEDGE), ::GetSystemMetrics(SM_CYEDGE));

    CRect TextRect, CancelRect, ProgressRect;
    CSize CancelSize;

    // Set up a default size for the text area in case things go wrong
    TextRect.SetRect(nMargin,nMargin, nWindowWidth-2*nMargin, 100+2*nMargin);

    // Get DrawText to tell us how tall the text area will be (while we're at
    // it, we'll see how big the word "Cancel" is)
    if (CDC dc = GetDC()) {
        CFont pOldFont = dc.SelectFont(m_font);
        CString str = _T("M");
        for (int i = 0; i < nNumTextLines-1; i++) str += _T("\nM");
        dc.DrawText(str, str.GetLength(), TextRect, DT_CALCRECT|DT_NOCLIP|DT_NOPREFIX);
        TextRect.right = TextRect.left + nWindowWidth;
        CString text_string = m_strCancelLabel + _T("  ");
        dc.GetTextExtent(text_string, text_string.GetLength(), &CancelSize);
        CancelSize += CSize(EdgeSize.cx*4, EdgeSize.cy*3);
        dc.SelectFont(pOldFont);
    }
    
    // Work out how big (and where) the cancel button should be
    CancelRect.SetRect(TextRect.right-CancelSize.cx, TextRect.bottom+nMargin, 
                       TextRect.right, TextRect.bottom+nMargin + CancelSize.cy);
    if (!m_bCancelButton)
        CancelRect.left = CancelRect.right;

    // Work out how big (and where) the progress control should be
    ProgressRect.SetRect(TextRect.left, CancelRect.top + EdgeSize.cy, 
                         CancelRect.left-nMargin, CancelRect.bottom - EdgeSize.cy);

    // Resize the main window to fit the controls
    CSize ClientSize(nMargin + TextRect.Width() + nMargin,
                     nMargin + TextRect.Height() + nMargin + CancelRect.Height() + nMargin);

    CRect WndRect, ClientRect;
    GetWindowRect(WndRect); GetClientRect(ClientRect);
    WndRect.right = WndRect.left + WndRect.Width()-ClientRect.Width()+ClientSize.cx;
    WndRect.bottom = WndRect.top + WndRect.Height()-ClientRect.Height()+ClientSize.cy;
    MoveWindow(WndRect);

    // Now reposition the controls...
    m_wndProgress.MoveWindow(ProgressRect);
    m_CancelButton.MoveWindow(CancelRect);
    m_Text.MoveWindow(TextRect);
}

void CProgressWindow::EnableCancelButton(BOOL bEnable)
{
    m_bCancelButton = bEnable;

    if (m_CancelButton.m_hWnd)
        m_CancelButton.ShowWindow(bEnable ? SW_SHOW : SW_HIDE);
}

void CProgressWindow::Hide()  
{ 
    if (!::IsWindow(m_hWnd)) 
        return;

    if (IsWindowVisible())
    {
        ShowWindow(SW_HIDE);
        ModifyStyle(WS_VISIBLE, 0);
    }
}

void CProgressWindow::Show()  
{ 
    if (!::IsWindow(m_hWnd))
        return;

    if (!IsWindowVisible())
    {
        ModifyStyle(0, WS_VISIBLE);
        ShowWindow(SW_SHOWNA);
        RedrawWindow(NULL,NULL,RDW_ERASE|RDW_FRAME|RDW_INVALIDATE|RDW_UPDATENOW);
    }
}

void CProgressWindow::Clear() 
{ 
    SetText(_T(""));
    SetPos(0);
    m_bCancelled = FALSE; 
    m_nPrevPos = 0;

    if (::IsWindow(m_hWnd)) 
        UpdateWindow();
}

void CProgressWindow::SetRange(int nLower, int nUpper, int nStep /* = 1 */)    
{
    match_line_base(273);

    if (!::IsWindow(m_hWnd)) 
        return;

    match_assert(THIS_FILE, __LINE__Var + 9, -0x7FFFFFFF <= nLower && nLower <= 0x7FFFFFFF);
    match_assert(THIS_FILE, __LINE__Var + 10, -0x7FFFFFFF <= nUpper && nUpper <= 0x7FFFFFFF);

    // To take advantage of the Extended Range Values we use the PBM_SETRANGE32
    // message intead of calling CProgressCtrl::SetRange directly.
    m_wndProgress.SendMessage(PBM_SETRANGE32, (WPARAM) nLower, (LPARAM) nUpper);

    m_nMaxValue = nUpper;
    m_nMinValue = nLower;
    m_nStep     = nStep;

    m_wndProgress.SetStep(nStep);
}

int CProgressWindow::OffsetPos(int nPos)
{
    if (!::IsWindow(m_hWnd)) 
        return m_nPrevPos;

    Show();

    return SetPos(m_nPrevPos + nPos);
}

int CProgressWindow::StepIt()
{
    if (!::IsWindow(m_hWnd)) 
        return m_nPrevPos;

    Show();

    return SetPos(m_nPrevPos + m_nStep);
}

int CProgressWindow::SetStep(int nStep)
{
    int nOldStep = m_nStep;

    m_nStep = nStep;

    if (!::IsWindow(m_hWnd)) 
        return nOldStep;

    return m_wndProgress.SetStep(nStep);
}

int CProgressWindow::SetPos(int nPos)                    
{
    match_line_base(329);

    match_assert(THIS_FILE, __LINE__Var + 2, -0x7FFFFFFF <= nPos && nPos <= 0x7FFFFFFF);

    if (!::IsWindow(m_hWnd)) 
        return m_nPrevPos;

    Show();

    CString strTitle;
    int nPercentage;
    
    m_nPrevPos = nPos;

    if (m_nMaxValue > m_nMinValue)
        nPercentage = (int)(((double)(nPos - m_nMinValue)*100.0)/(double)(m_nMaxValue - m_nMinValue) + 0.5);
    else
        nPercentage = 0;

    if (nPercentage != m_nPrevPercent) 
    {
        m_nPrevPercent = nPercentage;
        strTitle.Format(_T("%s [%d%%]"),m_strTitle,nPercentage);
        SetWindowText(strTitle);
    }
    return m_wndProgress.SetPos(nPos);        
}

void __cdecl CProgressWindow::SetText(LPCTSTR fmt, ...)
{
    if (!::IsWindow(m_hWnd)) 
        return;

    va_list args;
    TCHAR buffer[512] = _T("");

    va_start(args, fmt);
    vswprintf_s(buffer, sizeof(buffer) / sizeof(buffer[0]), c_string_converter(fmt).get_wide(), args);
    va_end(args);

    m_Text.SetWindowText(buffer);
}

/////////////////////////////////////////////////////////////////////////////
// CProgressWindow message handlers

BOOL CProgressWindow::ProcessWindowMessage(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, LRESULT& lResult, DWORD dwMsgMapID)
{
    match_line_base(376);
    BOOL bHandled = TRUE;

    switch (dwMsgMapID)
    {
    case 0:
        MESSAGE_HANDLER(WM_ERASEBKGND, OnEraseBkgnd)
        COMMAND_ID_HANDLER(IDCANCEL, OnCancel)
    match_end_msg_map(THIS_FILE, __LINE__Var + 5)

LRESULT CProgressWindow::OnEraseBkgnd(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled) 
{
    // Fill background with Catchment background colour
    CDCHandle dc((HDC)wParam);
    CBrush backBrush;
    backBrush.CreateSolidBrush(GetSysColor(COLOR_BTNFACE));
    CBrushHandle oldBrush = dc.SelectBrush(backBrush);
    CRect rect;
    dc.GetClipBox(&rect);     // Erase the area needed
    dc.PatBlt(rect.left, rect.top, rect.Width(), rect.Height(), PATCOPY);
    dc.SelectBrush(oldBrush);

    return 0;
}
