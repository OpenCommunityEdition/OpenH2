#ifndef __SAPIEN_LOADING_WINDOW_H__
#define __SAPIEN_LOADING_WINDOW_H__
#pragma once

/* ---------- headers */

#include "architect/h2alang/h2alang.h"
#include "sapien/ide_window_config.h"

/* ---------- constants */

#define SAPIEN_LOADING_WINDOW_H "e:\\h2v\\main\\source\\architect\\sapien\\sapien_loading_window.h"

#define IDD_LOADING_WINDOW 291
#define IDC_LOADING_WINDOW_PROGRESS 1142
#define IDC_LOADING_WINDOW_MESSAGE 1143

enum
{
	k_loading_window_timer_id = 1,
	k_loading_window_timer_milliseconds = 100,

	/* so many tags fill the bar */
	k_loading_window_maximum_tag_count = 5360
};

/* ---------- globals */

/* How many tags were loaded (main/loading.cpp; the name is made up), and true while main/main.cpp changes the map. */
extern long main_loaded_tag_count;
extern bool main_map_load_thread_is_running;

/* ---------- types */

/* The small window with a bar, for as long as a scenario is loaded or saved. The program names only the class. */
class c_sapien_loading_window : public CDialogImpl<c_sapien_loading_window>, public CIDEWindowConfig
{
public:
	enum { IDD = IDD_LOADING_WINDOW };

	c_sapien_loading_window() :
		CIDEWindowConfig(L"sapien_loading_window_rect"),
		m_shows_loaded_tags(true)
	{
	}

	BEGIN_MSG_MAP(c_sapien_loading_window)
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
		MESSAGE_HANDLER(WM_DESTROY, OnDestroy)
		MESSAGE_HANDLER(WM_TIMER, OnTimer)
		COMMAND_ID_HANDLER(IDOK, OnCloseCommand)
		COMMAND_ID_HANDLER(IDCANCEL, OnCloseCommand)
	match_end_msg_map(SAPIEN_LOADING_WINDOW_H, 28)

	/* true: the bar follows the number of loaded tags; false: whoever opened the window moves it */
	void set_shows_loaded_tags(bool shows_loaded_tags)
	{
		m_shows_loaded_tags = shows_loaded_tags;
	}

	LRESULT OnTimer(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		if (wParam != k_loading_window_timer_id)
		{
			return NONE;
		}

		if (m_shows_loaded_tags)
		{
			if (main_loaded_tag_count <= k_loading_window_maximum_tag_count)
			{
				m_progress_bar.SetPos(main_loaded_tag_count);
			}
			else
			{
				m_progress_bar.SetPos(k_loading_window_maximum_tag_count);
			}
		}

		if (!main_map_load_thread_is_running)
		{
			DestroyWindow();
		}

		return 0;
	}

	LRESULT OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		m_progress_bar.Attach(GetDlgItem(IDC_LOADING_WINDOW_PROGRESS));
		m_message.Attach(GetDlgItem(IDC_LOADING_WINDOW_MESSAGE));
		load_window_pref(*this);
		ShowWindow(SW_HIDE);
		m_message.SetWindowText(c_string_resource(5196).c_str());
		SetTimer(k_loading_window_timer_id, k_loading_window_timer_milliseconds);
		m_progress_bar.SetRange32(0, k_loading_window_maximum_tag_count);
		m_progress_bar.SetStep(1);
		unknown34 = 1;
		unknown30 = false;

		return TRUE;
	}

	LRESULT OnCloseCommand(WORD wNotifyCode, WORD wID, HWND hWndCtl, BOOL &bHandled)
	{
		save_window_pref(*this);
		ShowWindow(SW_HIDE);

		return 0;
	}

	/* unlike the one of CIDEWindowConfig, in coordinates of the screen */
	void save_window_pref(HWND window)
	{
		CRect rect;

		::GetWindowRect(window, &rect);
		editor_set_registry_data(m_registry_name, rect);
	}

	LRESULT OnDestroy(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
	{
		KillTimer(k_loading_window_timer_id);
		save_window_pref(*this);
		m_progress_bar.Detach();
		m_message.Detach();

		return 0;
	}

	CProgressBarCtrl m_progress_bar;
	CStatic m_message;

private:
	/* set once, never read */
	bool unknown30;
	long unknown34;

	bool m_shows_loaded_tags;
};

#endif // __SAPIEN_LOADING_WINDOW_H__
