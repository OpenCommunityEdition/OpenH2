#ifndef __PROPERTY_FRAME_H__
#define __PROPERTY_FRAME_H__
#pragma once

/* ---------- headers */

#include "architect/h2alang/h2alang.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/ide_window_config.h"
#include "sapien/property_view.h"

/* ---------- constants */

#define PROPERTY_FRAME_H "e:\\h2v\\main\\source\\h2sapien\\property_frame.h"

/* ---------- types */

/* The window with the fields of what is selected. */
class CPropertyMainFrame : public CMDIChildWindowImpl<CPropertyMainFrame>, public CUpdateUI<CPropertyMainFrame>, public CIDEWindowConfig
{
public:
	DECLARE_FRAME_WND_CLASS(NULL, 0)

	CPropertyMainFrame() :
		CIDEWindowConfig(L"property_window_rect")
	{
	}

	~CPropertyMainFrame()
	{
		if (m_hWnd)
		{
			DestroyWindow();
		}
		m_hWnd = NULL;
	}

	virtual BOOL PreTranslateMessage(MSG *pMsg)
	{
		if (CMDIChildWindowImpl<CPropertyMainFrame>::PreTranslateMessage(pMsg))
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

	BEGIN_UPDATE_UI_MAP(CPropertyMainFrame)
		UPDATE_ELEMENT(ATL_IDW_TOOLBAR, UPDUI_MENUPOPUP)
		UPDATE_ELEMENT(ATL_IDW_STATUS_BAR, UPDUI_MENUPOPUP)
	END_UPDATE_UI_MAP()

	BEGIN_MSG_MAP(CPropertyMainFrame)
		if (uMsg == WM_MOUSEACTIVATE)
		{
			SetFocus();
			lResult = MA_NOACTIVATE;
			return FALSE;
		}
		MESSAGE_HANDLER(WM_CREATE, OnCreate)
		MESSAGE_HANDLER(WM_CLOSE, OnClose)
		MESSAGE_HANDLER(WM_DESTROY, OnDestroy)
		MESSAGE_HANDLER(WM_FORWARDMSG, OnForwardMsg)
		CHAIN_MSG_MAP(CUpdateUI<CPropertyMainFrame>)
		CHAIN_MSG_MAP(CMDIChildWindowImpl<CPropertyMainFrame>)
	match_end_msg_map(PROPERTY_FRAME_H, 69)

	LRESULT OnForwardMsg(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		MSG *pMsg = (MSG *)lParam;

		if (CMDIChildWindowImpl<CPropertyMainFrame>::PreTranslateMessage(pMsg))
		{
			return TRUE;
		}

		return m_view.PreTranslateMessage(pMsg);
	}

	LRESULT OnCreate(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		load_window_pref(*this);
		SetMenu(NULL);
		CreateSimpleStatusBar();
		SetWindowText(c_string_resource(2107).c_str());
		m_hWndClient = m_view.Create(m_hWnd, rcDefault, NULL, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN, WS_EX_CLIENTEDGE);
		UISetCheck(ATL_IDW_STATUS_BAR, TRUE);
		global_editor_facade->add_view(&m_view);
		m_view.m_status_bar.Attach(m_hWndStatusBar);

		return 0;
	}

	LRESULT OnClose(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		ShowWindow(SW_HIDE);

		return 0;
	}

	LRESULT OnDestroy(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		bHandled = FALSE;
		global_editor_facade->remove_view(&m_view);
		save_window_pref(*this);

		return 0;
	}

	CDialogScrollView m_view;
	CCommandBarCtrl m_command_bar;
};

#endif // __PROPERTY_FRAME_H__
