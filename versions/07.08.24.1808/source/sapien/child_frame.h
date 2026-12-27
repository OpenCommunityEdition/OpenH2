#ifndef __CHILD_FRAME_H__
#define __CHILD_FRAME_H__
#pragma once

/* ---------- headers */

#include "architect/h2alang/h2alang.h"
#include "rasterizer/rasterizer_settings.h"
#include "sapien/blam_cpp_to_c_thunks.h"
#include "sapien/d3dview.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/editor_windows.h"
#include "sapien/ide_window_config.h"

/* ---------- constants */

#define CHILD_FRAME_H "e:\\h2v\\main\\source\\h2sapien\\childfrm.h"

/* ---------- types */

/* The window with the view of the game. */
class CChildFrame : public CMDIChildWindowImpl<CChildFrame>, public CIDEWindowConfig
{
public:
	DECLARE_FRAME_WND_CLASS(NULL, 0)

	CChildFrame() :
		CIDEWindowConfig(L"main_window_rect")
	{
	}

	BEGIN_MSG_MAP(CChildFrame)
		MESSAGE_HANDLER(WM_CREATE, OnCreate)
		MESSAGE_HANDLER(WM_CLOSE, OnClose)
		MESSAGE_HANDLER(WM_DESTROY, OnDestroy)
		MESSAGE_HANDLER(WM_MDIRESTORE, OnMDIRestore)
		MESSAGE_HANDLER(WM_FORWARDMSG, OnForwardMsg)
		MESSAGE_HANDLER(WM_SIZE, OnSize)
		CHAIN_MSG_MAP(CMDIChildWindowImpl<CChildFrame>)
		CHAIN_MSG_MAP_MEMBER(m_view)
	match_end_msg_map(CHILD_FRAME_H, 44)

	LRESULT OnCreate(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		m_hWndClient = m_view.Create(m_hWnd, rcDefault, NULL, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN, WS_EX_CLIENTEDGE);
		SetWindowText(c_string_resource(2105).c_str());
		CreateSimpleStatusBar();
		m_status_bar = m_hWndStatusBar;
		load_window_pref(*this);

		CRect client;

		GetClientRect(&client);
		if (client.Width() <= 0 || client.Height() <= 0)
		{
			CRect rect;
			SIZE screen = get_render_screen_dimensions();

			GetWindowRect(&rect);
			UpdateBarsPosition(client);
			rect.right -= client.right - screen.cx;
			rect.bottom -= client.bottom - screen.cy;
			rect.right = rect.Width();
			rect.bottom = rect.Height();
			rect.top = rect.left = 0;
			MoveWindow(&rect);
			UpdateLayout();
		}
		GetClientRect(&client);
		rasterizer_settings_set_editor_screen_size(client.right - client.left, client.bottom - client.top);
		rasterizer_settings_apply(false, false);

		CRect rect;
		int widths[3];

		m_status_bar.SetSimple(FALSE);
		m_status_bar.GetClientRect(&rect);
		for (int index = 0; index < NUMBEROF(widths) - 1; index++)
		{
			widths[index] = rect.Width() * (index + 1) / NUMBEROF(widths);
		}
		widths[NUMBEROF(widths) - 1] = -1;
		m_status_bar.SetParts(NUMBEROF(widths), widths);
		m_status_bar.SetText(0, c_string_resource(5191).c_str());
		m_status_bar.SetText(1, c_string_resource(5192).c_str());
		m_status_bar.SetText(2, c_string_resource(5193).c_str());
		editor_set_main_status_bar(m_status_bar);
		global_editor_facade->add_view(&m_view);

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
		editor_set_main_status_bar(NULL);
		global_editor_facade->remove_view(&m_view);
		save_window_pref(*this);

		return 0;
	}

	LRESULT OnForwardMsg(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		MSG *pMsg = (MSG *)lParam;

		if (CMDIChildWindowImpl<CChildFrame>::PreTranslateMessage(pMsg))
		{
			return TRUE;
		}

		return m_view.PreTranslateMessage(pMsg);
	}

	LRESULT OnMDIRestore(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		ShowWindow(SW_RESTORE);

		return 0;
	}

	LRESULT OnSize(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		long width = LOWORD(lParam);
		long height = HIWORD(lParam);

		rasterizer_settings_set_editor_screen_size(width, height);
		rasterizer_settings_apply(false, false);

		return CMDIChildWindowImpl<CChildFrame>::OnSize(uMsg, wParam, lParam, bHandled);
	}

	CMdid3dView m_view;

private:
	CStatusBarCtrl m_status_bar;
};

#endif // __CHILD_FRAME_H__
