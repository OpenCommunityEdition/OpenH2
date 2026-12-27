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
	CIDEWindowConfig(char const *registry_name) :
		m_registry_name(registry_name)
	{
	}

	bool load_window_pref(HWND window)
	{
		CRect window_rect;

		if (editor_get_registry_data(m_registry_name, &window_rect))
		{
			CWindow(window).MoveWindow(&window_rect);

			return true;
		}

		return false;
	}

	void save_window_pref(HWND window)
	{
		CRect window_rect;
		HWND parent = GetParent(window);

		GetWindowRect(window, &window_rect);
		ScreenToClient(parent, (POINT *)&window_rect.left);
		ScreenToClient(parent, (POINT *)&window_rect.right);
		editor_set_registry_binary(m_registry_name, &window_rect, sizeof(window_rect));
	}

private:
	char const *m_registry_name;
};

#endif // __IDE_WINDOW_CONFIG_H__
