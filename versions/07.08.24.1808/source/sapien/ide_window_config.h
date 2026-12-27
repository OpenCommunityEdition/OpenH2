#ifndef __IDE_WINDOW_CONFIG_H__
#define __IDE_WINDOW_CONFIG_H__
#pragma once

/* ---------- headers */

#include "sapien/editor.h"

/* ---------- types */

/* A base class of the frames: keeps the place of the window in the registry. */
class CIDEWindowConfig
{
public:
	CIDEWindowConfig(wchar_t const *registry_name) :
		m_registry_name(registry_name)
	{
	}

	bool load_window_pref(HWND window)
	{
		CRect rect;

		if (editor_get_registry_data(m_registry_name, &rect))
		{
			CWindow win(window);

			win.MoveWindow(&rect);

			return true;
		}

		return false;
	}

	void save_window_pref(HWND window)
	{
		CRect rect;
		HWND parent = GetParent(window);

		GetWindowRect(window, &rect);
		ScreenToClient(parent, (POINT *)&rect);
		ScreenToClient(parent, (POINT *)&rect + 1);
		editor_set_registry_data(m_registry_name, rect);
	}

protected:
	wchar_t const *m_registry_name;
};

#endif // __IDE_WINDOW_CONFIG_H__
