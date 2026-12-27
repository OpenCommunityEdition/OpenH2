#ifndef __OUTPUT_FRAME_H__
#define __OUTPUT_FRAME_H__
#pragma once

/* ---------- headers */

#include "architect/h2alang/h2alang.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/editor_update.h"
#include "sapien/ide_window_config.h"
#include "sapien/output_view.h"

/* ---------- constants */

#define OUTPUT_FRAME_H "e:\\h2v\\main\\source\\h2sapien\\output_frame.h"

/* ---------- types */

/* The window with the text that the editor writes. */
class COutputMainFrame : public CMDIChildWindowImpl<COutputMainFrame>, public CUpdateUI<COutputMainFrame>, public CIDEWindowConfig
{
public:
	DECLARE_FRAME_WND_CLASS(NULL, 0)

	COutputMainFrame() :
		CIDEWindowConfig(L"output_window_rect")
	{
	}

	~COutputMainFrame()
	{
		if (m_hWnd)
		{
			DestroyWindow();
		}
		m_hWnd = NULL;
	}

	virtual BOOL PreTranslateMessage(MSG *pMsg)
	{
		if (CMDIChildWindowImpl<COutputMainFrame>::PreTranslateMessage(pMsg))
		{
			return TRUE;
		}

		return FALSE;
	}

	virtual BOOL OnIdle()
	{
		UIUpdateToolBar();

		return FALSE;
	}

	BEGIN_UPDATE_UI_MAP(COutputMainFrame)
	END_UPDATE_UI_MAP()

	BEGIN_MSG_MAP(COutputMainFrame)
		MESSAGE_HANDLER(WM_CREATE, OnCreate)
		MESSAGE_HANDLER(WM_CLOSE, OnClose)
		MESSAGE_HANDLER(WM_DESTROY, OnDestroy)
		MESSAGE_HANDLER(WM_FORWARDMSG, OnForwardMsg)
		CHAIN_MSG_MAP(CUpdateUI<COutputMainFrame>)
		CHAIN_MSG_MAP(CMDIChildWindowImpl<COutputMainFrame>)
	match_end_msg_map(OUTPUT_FRAME_H, 55)

	LRESULT OnForwardMsg(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		MSG *pMsg = (MSG *)lParam;

		if (CMDIChildWindowImpl<COutputMainFrame>::PreTranslateMessage(pMsg))
		{
			return TRUE;
		}

		return FALSE;
	}

	LRESULT OnCreate(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		load_window_pref(*this);
		SetMenu(NULL);
		SetWindowText(c_string_resource(2109).c_str());
		m_hWndClient = m_view.Create(m_hWnd, rcDefault, NULL,
			WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN | WS_VSCROLL | WS_HSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY | ES_WANTRETURN, WS_EX_CLIENTEDGE);
		global_editor_facade->add_view(&m_view);
		output_window = m_view;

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

	COutputView m_view;
};

#endif // __OUTPUT_FRAME_H__
