#ifndef __OPTIONS_FRAME_H__
#define __OPTIONS_FRAME_H__
#pragma once

/* ---------- headers */

#include "architect/h2alang/h2alang.h"
#include "sapien/ide_window_config.h"
#include "sapien/options_view.h"

/* ---------- constants */

#define OPTIONS_FRAME_H "e:\\h2v\\main\\source\\h2sapien\\options_frame.h"

/* ---------- types */

/* The window with the options of the active tool. */
class COptionsMainFrame : public CMDIChildWindowImpl<COptionsMainFrame>, public CUpdateUI<COptionsMainFrame>, public CIDEWindowConfig
{
public:
	DECLARE_FRAME_WND_CLASS(NULL, 0)

	COptionsMainFrame() :
		CIDEWindowConfig(L"options_window_rect")
	{
	}

	~COptionsMainFrame()
	{
		if (m_hWnd)
		{
			DestroyWindow();
		}
		m_hWnd = NULL;
	}

	virtual BOOL PreTranslateMessage(MSG *pMsg)
	{
		if (CMDIChildWindowImpl<COptionsMainFrame>::PreTranslateMessage(pMsg))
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

	BEGIN_UPDATE_UI_MAP(COptionsMainFrame)
	END_UPDATE_UI_MAP()

	BEGIN_MSG_MAP(COptionsMainFrame)
		MESSAGE_HANDLER(WM_CREATE, OnCreate)
		MESSAGE_HANDLER(WM_CLOSE, OnClose)
		MESSAGE_HANDLER(WM_DESTROY, OnDestroy)
		MESSAGE_HANDLER(WM_FORWARDMSG, OnForwardMsg)
		CHAIN_MSG_MAP(CUpdateUI<COptionsMainFrame>)
		CHAIN_MSG_MAP(CMDIChildWindowImpl<COptionsMainFrame>)
	match_end_msg_map(OPTIONS_FRAME_H, 55)

	LRESULT OnForwardMsg(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		MSG *pMsg = (MSG *)lParam;

		if (CMDIChildWindowImpl<COptionsMainFrame>::PreTranslateMessage(pMsg))
		{
			return TRUE;
		}

		return m_view.PreTranslateMessage(pMsg);
	}

	LRESULT OnCreate(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		load_window_pref(*this);
		SetMenu(NULL);
		SetWindowText(c_string_resource(2108).c_str());
		m_hWndClient = m_view.Create(m_hWnd, rcDefault, NULL, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN, WS_EX_CLIENTEDGE);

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
		save_window_pref(*this);

		return 0;
	}

	COptionsView m_view;
};

#endif // __OPTIONS_FRAME_H__
