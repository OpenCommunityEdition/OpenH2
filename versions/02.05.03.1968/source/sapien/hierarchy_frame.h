#ifndef __HIERARCHY_FRAME_H__
#define __HIERARCHY_FRAME_H__
#pragma once

/* ---------- headers */

#include "sapien/editor_facade_interface.h"
#include "sapien/hierarchy_view.h"
#include "sapien/ide_window_config.h"
#include "sapien/resource.h"

/* ---------- types */

/* The buttons above the hierarchy. Each sends the frame the command of a menu item. */
class CHierarchyDialogBar : public CDialogImpl<CHierarchyDialogBar>
{
public:
	enum { IDD = IDD_HIERARCHY_DIALOG_BAR };

	BEGIN_MSG_MAP(CHierarchyDialogBar)
		COMMAND_HANDLER(IDC_HIERARCHY_ADD, BN_CLICKED, OnButtonClick)
		COMMAND_HANDLER(IDC_HIERARCHY_DELETE, BN_CLICKED, OnButtonClick)
		COMMAND_HANDLER(IDC_HIERARCHY_GO_TO_SELECTION, BN_CLICKED, OnButtonClick)
		COMMAND_HANDLER(IDC_HIERARCHY_EDIT_TYPES, BN_CLICKED, OnButtonClick)
	END_MSG_MAP()

	LRESULT OnButtonClick(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		WORD command_id = 0;

		switch (wID)
		{
		case IDC_HIERARCHY_ADD:
			command_id = ID_HIERARCHY_ADD;
			break;
		case IDC_HIERARCHY_DELETE:
			command_id = ID_HIERARCHY_DELETE;
			break;
		case IDC_HIERARCHY_GO_TO_SELECTION:
			command_id = ID_HIERARCHY_GO_TO_SELECTION;
			break;
		case IDC_HIERARCHY_EDIT_TYPES:
			command_id = ID_HIERARCHY_EDIT_TYPES;
			break;
		}
		match_assert("..\\..\\source\\sapien\\hierarchy_frame.h", 46, command_id);

		::PostMessage(::GetParent(GetParent()), WM_COMMAND, MAKEWPARAM(command_id, IDD), (LPARAM)(HWND)*this);

		return 0;
	}
};

/* The window with the tree and the lists of everything in the scenario. */
class CHierarchyMainFrame : public CMDIChildWindowImpl<CHierarchyMainFrame>, public CUpdateUI<CHierarchyMainFrame>, public CIDEWindowConfig, public CMessageFilter
{
public:
	DECLARE_FRAME_WND_CLASS("halo_ide_hierarchy_frame", IDR_HIERARCHYFRAME)

	CHierarchyMainFrame() :
		CIDEWindowConfig("hierarchy_window_rect")
	{
	}

	virtual BOOL PreTranslateMessage(MSG *pMsg)
	{
		return CMDIChildWindowImpl<CHierarchyMainFrame>::PreTranslateMessage(pMsg);
	}

	virtual BOOL OnIdle()
	{
		UIUpdateToolBar();

		return FALSE;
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
		COMMAND_ID_HANDLER(ID_EDIT_COPY, m_view.OnEditCommand)
		COMMAND_ID_HANDLER(ID_EDIT_CUT, m_view.OnEditCommand)
		COMMAND_ID_HANDLER(ID_EDIT_PASTE, m_view.OnEditCommand)
		CHAIN_MSG_MAP(CUpdateUI<CHierarchyMainFrame>)
		CHAIN_MSG_MAP(CMDIChildWindowImpl<CHierarchyMainFrame>)
	END_MSG_MAP()

	LRESULT OnCreate(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		load_window_pref(*this);
		m_dialog_bar.Create(m_hWnd);
		SetWindowText("Hierarchy view");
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
		m_hAccel = LoadAccelerators(_Module.GetResourceInstance(), MAKEINTRESOURCE(IDR_HIERARCHYFRAME));
		global_editor_facade->add_view(&m_view);

		return 0;
	}

	LRESULT OnDestroy(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		CMessageLoop *message_loop = _Module.GetMessageLoop();

		message_loop->RemoveMessageFilter(this);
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

	LRESULT OnForwardMsg(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		return CMDIChildWindowImpl<CHierarchyMainFrame>::PreTranslateMessage((MSG *)lParam);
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
			RECT toolbar_rect;

			if (bResizeBars)
			{
				::SendMessage(m_hWndToolBar, WM_SIZE, 0, 0);
			}
			::GetWindowRect(m_hWndToolBar, &toolbar_rect);
			rect.top += toolbar_rect.bottom - toolbar_rect.top;
		}
		if (m_hWndStatusBar && ((DWORD)::GetWindowLong(m_hWndStatusBar, GWL_STYLE) & WS_VISIBLE))
		{
			RECT status_bar_rect;

			if (bResizeBars)
			{
				::SendMessage(m_hWndStatusBar, WM_SIZE, 0, 0);
			}
			::GetWindowRect(m_hWndStatusBar, &status_bar_rect);
			rect.bottom -= status_bar_rect.bottom - status_bar_rect.top;
		}
	}

	CTreelistviewView m_view;
	CHierarchyDialogBar m_dialog_bar;
	CMDICommandBarCtrl m_command_bar;
	CToolBarCtrl m_toolbar;
};

#endif // __HIERARCHY_FRAME_H__
