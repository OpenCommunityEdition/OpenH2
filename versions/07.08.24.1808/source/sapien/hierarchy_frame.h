#ifndef __HIERARCHY_FRAME_H__
#define __HIERARCHY_FRAME_H__
#pragma once

/* ---------- headers */

#include "architect/h2alang/h2alang.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/hierarchy_view.h"
#include "sapien/ide_window_config.h"
#include "sapien/resource.h"

/* ---------- constants */

#define HIERARCHY_FRAME_H "e:\\h2v\\main\\source\\h2sapien\\hierarchy_frame.h"

/* ---------- types */

/* The buttons above the hierarchy. Each sends the frame the command of a menu item. */
class CHierarchyDialogBar : public CDialogImpl<CHierarchyDialogBar>
{
public:
	enum { IDD = IDD_HIERARCHY_DIALOG_BAR };

	BEGIN_MSG_MAP(CHierarchyDialogBar)
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
		COMMAND_HANDLER(IDC_HIERARCHY_ADD, BN_CLICKED, OnButtonClick)
		COMMAND_HANDLER(IDC_HIERARCHY_DELETE, BN_CLICKED, OnButtonClick)
		COMMAND_HANDLER(IDC_HIERARCHY_GO_TO_SELECTION, BN_CLICKED, OnButtonClick)
		COMMAND_HANDLER(IDC_HIERARCHY_EDIT_TYPES, BN_CLICKED, OnButtonClick)
	match_end_msg_map(HIERARCHY_FRAME_H, 29)

	LRESULT OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		GetDlgItem(IDC_HIERARCHY_EDIT_TYPES).SetWindowText(c_string_resource(4701).c_str());
		GetDlgItem(IDC_HIERARCHY_ADD).SetWindowText(c_string_resource(4702).c_str());
		GetDlgItem(IDC_HIERARCHY_DELETE).SetWindowText(c_string_resource(34).c_str());
		GetDlgItem(IDC_HIERARCHY_GO_TO_SELECTION).SetWindowText(c_string_resource(4703).c_str());

		return TRUE;
	}

	LRESULT OnButtonClick(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		WORD notify_code = 0;

		switch (wID)
		{
		case IDC_HIERARCHY_ADD:
			notify_code = ID_HIERARCHY_ADD;
			break;
		case IDC_HIERARCHY_DELETE:
			notify_code = ID_HIERARCHY_DELETE;
			break;
		case IDC_HIERARCHY_GO_TO_SELECTION:
			notify_code = ID_HIERARCHY_GO_TO_SELECTION;
			break;
		case IDC_HIERARCHY_EDIT_TYPES:
			notify_code = ID_HIERARCHY_EDIT_TYPES;
			break;
		}
		match_assert(HIERARCHY_FRAME_H, 60, notify_code);
		::PostMessage(::GetParent(GetParent()), WM_COMMAND, notify_code | (IDD << 16), (LPARAM)(HWND)*this);

		return 0;
	}
};

/* The window with the tree and the lists of everything in the scenario. */
class CHierarchyMainFrame : public CMDIChildWindowImpl<CHierarchyMainFrame>, public CUpdateUI<CHierarchyMainFrame>, public CIDEWindowConfig, public CMessageFilter
{
public:
	DECLARE_FRAME_WND_CLASS(L"halo_ide_hierarchy_frame", IDR_HIERARCHYFRAME)

	CHierarchyMainFrame() :
		CIDEWindowConfig(L"hierarchy_window_rect")
	{
	}

	virtual BOOL PreTranslateMessage(MSG *pMsg)
	{
		if (CMDIChildWindowImpl<CHierarchyMainFrame>::PreTranslateMessage(pMsg))
		{
			return TRUE;
		}

		return m_view.PreTranslateMessage(pMsg);
	}

	virtual BOOL OnIdle()
	{
		UIUpdateToolBar();

		return FALSE;
	}

	~CHierarchyMainFrame()
	{
		if (m_hWnd)
		{
			DestroyWindow();
		}
		m_hWnd = NULL;
	}

	BEGIN_UPDATE_UI_MAP(CHierarchyMainFrame)
		UPDATE_ELEMENT(ATL_IDW_TOOLBAR, UPDUI_MENUPOPUP)
		UPDATE_ELEMENT(ATL_IDW_STATUS_BAR, UPDUI_MENUPOPUP)
	END_UPDATE_UI_MAP()

	BEGIN_MSG_MAP(CHierarchyMainFrame)
		MESSAGE_HANDLER(WM_CREATE, OnCreate)
		MESSAGE_HANDLER(WM_DESTROY, OnDestroy)
		MESSAGE_HANDLER(WM_CLOSE, OnClose)
		MESSAGE_HANDLER(WM_FORWARDMSG, OnForwardMsg)
		COMMAND_ID_HANDLER(ID_HIERARCHY_ADD, m_view.OnAddItem)
		COMMAND_ID_HANDLER(ID_HIERARCHY_DELETE, m_view.OnDelete)
		COMMAND_ID_HANDLER(ID_HIERARCHY_EDIT_TYPES, m_view.OnEditTypes)
		CHAIN_MSG_MAP(CUpdateUI<CHierarchyMainFrame>)
		CHAIN_MSG_MAP(CMDIChildWindowImpl<CHierarchyMainFrame>)
	match_end_msg_map(HIERARCHY_FRAME_H, 116)

	LRESULT OnForwardMsg(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		MSG *pMsg = (MSG *)lParam;

		if (CMDIChildWindowImpl<CHierarchyMainFrame>::PreTranslateMessage(pMsg))
		{
			return TRUE;
		}

		return m_view.PreTranslateMessage(pMsg);
	}

	LRESULT OnCreate(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		load_window_pref(*this);
		m_dialog_bar.Create(*this);
		SetWindowText(c_string_resource(2106).c_str());
		::EnableWindow(m_dialog_bar.GetDlgItem(IDC_HIERARCHY_ADD), FALSE);
		::EnableWindow(m_dialog_bar.GetDlgItem(IDC_HIERARCHY_DELETE), FALSE);
		CreateSimpleReBar(ATL_SIMPLE_REBAR_NOBORDER_STYLE);
		AddSimpleReBarBand(m_dialog_bar);
		CreateSimpleStatusBar();
		m_hWndClient = m_view.Create(m_hWnd, rcDefault, NULL, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN);
		m_view.m_dialog_bar = m_dialog_bar;
		UpdateLayout();
		UIAddToolBar(m_toolbar);
		UISetCheck(ATL_IDW_TOOLBAR, TRUE);
		UISetCheck(ATL_IDW_STATUS_BAR, TRUE);

		CMessageLoop *message_loop = _Module.GetMessageLoop();

		message_loop->AddMessageFilter(this);
		global_editor_facade->add_view(&m_view);

		return 0;
	}

	/* The same as in CFrameWindowImplBase. */
	void UpdateLayout(BOOL bResizeBars = TRUE)
	{
		RECT rect;

		GetClientRect(&rect);
		UpdateBarsPosition(rect, bResizeBars);
		if (m_hWndClient)
		{
			::SetWindowPos(m_hWndClient, NULL, rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top, SWP_NOZORDER | SWP_NOACTIVATE);
		}
	}

	void UpdateBarsPosition(RECT &rect, BOOL bResizeBars = TRUE)
	{
		if (m_hWndToolBar && ((DWORD)::GetWindowLong(m_hWndToolBar, GWL_STYLE) & WS_VISIBLE))
		{
			RECT rectTB;

			if (bResizeBars)
			{
				::SendMessage(m_hWndToolBar, WM_SIZE, 0, 0);
			}
			::GetWindowRect(m_hWndToolBar, &rectTB);
			rect.top += rectTB.bottom - rectTB.top;
		}
		if (m_hWndStatusBar && ((DWORD)::GetWindowLong(m_hWndStatusBar, GWL_STYLE) & WS_VISIBLE))
		{
			RECT rectSB;

			if (bResizeBars)
			{
				::SendMessage(m_hWndStatusBar, WM_SIZE, 0, 0);
			}
			::GetWindowRect(m_hWndStatusBar, &rectSB);
			rect.bottom -= rectSB.bottom - rectSB.top;
		}
	}

	LRESULT OnDestroy(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		CMessageLoop *message_loop = _Module.GetMessageLoop();

		if (message_loop)
		{
			message_loop->RemoveMessageFilter(this);
		}
		bHandled = FALSE;
		global_editor_facade->remove_view(&m_view);
		save_window_pref(*this);

		return 0;
	}

	LRESULT OnClose(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		ShowWindow(SW_HIDE);

		return 0;
	}

	CTreelistviewView m_view;
	CHierarchyDialogBar m_dialog_bar;
	CMDICommandBarCtrl m_command_bar;
	CToolBarCtrl m_toolbar;
};

#endif // __HIERARCHY_FRAME_H__
