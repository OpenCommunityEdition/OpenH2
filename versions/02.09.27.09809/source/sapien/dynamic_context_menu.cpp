/* ---------- headers */

#include "stdafx.h"
#include "sapien/dynamic_context_menu.h"

/* ---------- code */

c_dynamic_context_menu::c_dynamic_context_menu(HWND parent, POINT point)
{
	CPoint position(point);
	CRect empty_rect(position, position);

	Create(parent, empty_rect);
	m_menu.CreatePopupMenu();
	m_item_values.Add(NONE);
}

c_dynamic_context_menu::~c_dynamic_context_menu()
{
	long count = m_submenus.GetSize();

	for (long i = 0; i < count; i++)
	{
		delete m_submenus[i];
		m_submenus[i] = NULL;
	}

	m_submenus.RemoveAll();
	::DestroyWindow(m_hWnd);
}

void c_dynamic_context_menu::run()
{
	POINT point = { 0, 0 };

	ClientToScreen(&point);
	ShowWindow(SW_SHOW);

	long item_index = m_menu.TrackPopupMenu(TPM_RETURNCMD | TPM_RIGHTBUTTON, point.x, point.y, m_hWnd);

	ShowWindow(SW_HIDE);

	if (item_index)
	{
		on_select_item(m_item_values[item_index]);
	}
}

CMenuHandle c_dynamic_context_menu::get_menu() const
{
	return m_menu.m_hMenu;
}

bool c_dynamic_context_menu::add_separator(HMENU menu)
{
	AppendMenu(menu, MF_SEPARATOR, 0, NULL);

	return true;
}

bool c_dynamic_context_menu::add_item(HMENU menu, long value, char const *text)
{
	AppendMenu(menu, MF_STRING, m_item_values.GetSize(), text);
	m_item_values.Add(value);

	return true;
}

LRESULT c_dynamic_context_menu::OnInitMenuPopup(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	MENUINFO menu_info;

	menu_info.cbSize = sizeof(menu_info);
	menu_info.fMask = MIM_MENUDATA;

	CMenuHandle menu = (HMENU)wParam;

	menu.GetMenuInfo(&menu_info);
	on_open_submenu(menu, menu_info.dwMenuData, lParam);

	return 0;
}
