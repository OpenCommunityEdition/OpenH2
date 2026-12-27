/* ---------- headers */

#include "stdafx.h"
#include "sapien/dynamic_context_menu.h"

/* ---------- code */

c_dynamic_context_menu::c_dynamic_context_menu(HWND parent, CPoint point)
{
	CRect empty_rect(point, point);

	Create(parent, empty_rect);
	m_menu.CreatePopupMenu();
	m_item_values.Add(NONE);
}

c_dynamic_context_menu::~c_dynamic_context_menu()
{
	for (long i = 0, count = m_submenus.GetSize(); i < count; i++)
	{
		delete m_submenus[i];
		m_submenus[i] = NULL;
	}

	m_submenus.RemoveAll();
	DestroyWindow();
}

CMenuHandle c_dynamic_context_menu::get_menu() const
{
	return CMenuHandle(m_menu);
}

bool c_dynamic_context_menu::add_item(CMenuHandle menu, long value, wchar_t const *text)
{
	menu.AppendMenu(MF_STRING, m_item_values.GetSize(), text);
	m_item_values.Add(value);

	return true;
}

bool c_dynamic_context_menu::add_separator(CMenuHandle menu)
{
	menu.AppendMenu(MF_SEPARATOR, 0U, (LPCTSTR)NULL);

	return true;
}

CMenuHandle c_dynamic_context_menu::add_submenu(CMenuHandle menu, long value, wchar_t const *text)
{
	CMenu submenu;
	MENUINFO mi;

	submenu.CreatePopupMenu();
	mi.cbSize = sizeof(mi);
	mi.fMask = MIM_MENUDATA;
	mi.dwMenuData = value;
	submenu.SetMenuInfo(&mi);
	m_submenus.Add(submenu);

	long item_index = m_item_values.GetSize();
	MENUITEMINFO mii;

	menu.AppendMenu(MF_STRING, m_item_values.GetSize(), text);
	m_item_values.Add(value);
	mii.cbSize = sizeof(mii);
	mii.fMask = MIIM_SUBMENU;
	mii.hSubMenu = submenu;
	menu.SetMenuItemInfo(item_index, FALSE, &mii);

	return submenu.Detach();
}

void c_dynamic_context_menu::run()
{
	CPoint point(0, 0);

	ClientToScreen(&point);
	ShowWindow(SW_SHOW);

	long item_index = m_menu.TrackPopupMenu(TPM_RETURNCMD | TPM_RIGHTBUTTON, point.x, point.y, *this);

	ShowWindow(SW_HIDE);

	if (item_index)
	{
		on_select_item(m_item_values[item_index]);
	}
}

LRESULT c_dynamic_context_menu::OnInitMenuPopup(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled)
{
	MENUINFO mi;

	mi.cbSize = sizeof(mi);
	mi.fMask = MIM_MENUDATA;

	CMenuHandle menu = (HMENU)wParam;

	menu.GetMenuInfo(&mi);
	on_open_submenu(menu, mi.dwMenuData, lParam);

	return 0;
}
