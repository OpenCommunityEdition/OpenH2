#ifndef __CHILD_FRAME_H__
#define __CHILD_FRAME_H__
#pragma once

/* ---------- headers */

#include "sapien/blam_cpp_to_c_thunks.h"
#include "sapien/d3dview.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/editor_windows.h"
#include "sapien/ide_window_config.h"

/* ---------- types */

/* The window with the view of the game. */
class CChildFrame : public CMDIChildWindowImpl<CChildFrame>, public CIDEWindowConfig
{
public:
	DECLARE_FRAME_WND_CLASS(NULL, 0)

	CChildFrame() :
		CIDEWindowConfig("main_window_rect")
	{
	}

	BEGIN_MSG_MAP(CChildFrame)
		MESSAGE_HANDLER(WM_CREATE, OnCreate)
		MESSAGE_HANDLER(WM_CLOSE, OnClose)
		MESSAGE_HANDLER(WM_DESTROY, OnDestroy)
		MESSAGE_HANDLER(WM_MDIRESTORE, OnMDIRestore)
		MESSAGE_HANDLER(WM_FORWARDMSG, OnForwardMsg)
		CHAIN_MSG_MAP(CMDIChildWindowImpl<CChildFrame>)
		CHAIN_MSG_MAP_MEMBER(m_view)
	END_MSG_MAP()

	LRESULT OnCreate(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		m_hWndClient = m_view.Create(m_hWnd, rcDefault, NULL, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN, WS_EX_CLIENTEDGE);
		SetWindowText("Game window");
		CreateSimpleStatusBar();
		m_status_bar = m_hWndStatusBar;
		load_window_pref(m_hWnd);

		{
			CRect client_rect;

			GetClientRect(&client_rect);
			if (client_rect.Width() <= 0 || client_rect.Height() <= 0)
			{
				CRect window_rect;
				CSize render_size = get_render_screen_dimensions();

				GetWindowRect(&window_rect);
				UpdateBarsPosition(client_rect);
				window_rect.right += render_size.cx - client_rect.right;
				window_rect.bottom += render_size.cy - client_rect.bottom;
				window_rect.right -= window_rect.left;
				window_rect.bottom -= window_rect.top;
				window_rect.left = 0;
				window_rect.top = 0;
				MoveWindow(&window_rect);
				UpdateLayout();
			}
		}
		{
			CRect client_rect;
			int parts[3];

			m_status_bar.SetSimple(FALSE);
			m_status_bar.GetClientRect(&client_rect);
			parts[0] = client_rect.Width() / 3u;
			parts[1] = 2 * client_rect.Width() / 3u;
			parts[2] = -1;
			m_status_bar.SetParts(3, parts);
			m_status_bar.SetText(0, "Boogasdga");
			m_status_bar.SetText(1, "Hello");
			m_status_bar.SetText(2, "Blah");
		}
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

	LRESULT OnMDIRestore(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		ShowWindow(SW_RESTORE);

		return 0;
	}

	LRESULT OnForwardMsg(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		return CMDIChildWindowImpl<CChildFrame>::PreTranslateMessage((MSG *)lParam);
	}

	CMdid3dView m_view;

private:
	CStatusBarCtrl m_status_bar;
};

#endif // __CHILD_FRAME_H__
