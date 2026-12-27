/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/dynamic_context_menu.h"

/* ---------- message map */

BEGIN_MESSAGE_MAP(c_dynamic_context_menu, CWnd)
	ON_WM_INITMENUPOPUP()
END_MESSAGE_MAP()

/* ---------- code */

c_dynamic_context_menu::c_dynamic_context_menu(CWnd* parent, CPoint position)
{
	CString wnd_class_name(AfxRegisterWndClass(0));

	CRect empty_rect(position, position);

	Create(wnd_class_name, "", WS_CHILD, empty_rect, parent, 0);
	m_menu.CreatePopupMenu();
	m_item_data.Add(NONE);
}

c_dynamic_context_menu::~c_dynamic_context_menu()
{
	int submenu_count = m_submenus.GetSize();

	for (int index = 0; index < submenu_count; index++)
	{
		delete m_submenus[index];
		m_submenus[index] = NULL;
	}

	m_submenus.RemoveAll();
	DestroyWindow();
}

CMenu* c_dynamic_context_menu::get_menu()
{
	return &m_menu;
}

bool c_dynamic_context_menu::add_separator(CMenu* menu)
{
	menu->AppendMenu(MF_SEPARATOR);

	return true;
}

void c_dynamic_context_menu::track()
{
	CPoint point(0, 0);

	ClientToScreen(&point);
	ShowWindow(SW_SHOW);

	int item = m_menu.TrackPopupMenu(TPM_RETURNCMD | TPM_RIGHTBUTTON, point.x, point.y, this);

	ShowWindow(SW_HIDE);

	if (item)
	{
		on_select(m_item_data[item]);
	}
}

void c_dynamic_context_menu::OnInitMenuPopup(CMenu* menu, UINT index, BOOL system_menu)
{
	MENUINFO mi;

	mi.cbSize = sizeof(mi);
	mi.fMask = MIM_MENUDATA;
	GetMenuInfo(menu->m_hMenu, &mi);
	on_open_submenu(menu, mi.dwMenuData, index);
}

bool c_dynamic_context_menu::add_item(CMenu* menu, long data, const char* text)
{
	menu->AppendMenu(MF_STRING, m_item_data.GetSize(), text);
	m_item_data.Add(data);

	return true;
}

CMenu* c_dynamic_context_menu::add_submenu(CMenu* menu, long data, const char* text)
{
	CMenu* submenu = new CMenu;
	MENUINFO mi;
	MENUITEMINFO mii;

	submenu->CreatePopupMenu();
	mi.cbSize = sizeof(mi);
	mi.fMask = MIM_MENUDATA;
	mi.dwMenuData = data;
	SetMenuInfo(submenu->m_hMenu, &mi);
	m_submenus.Add(submenu);

	UINT item = m_item_data.GetSize();

	menu->AppendMenu(MF_STRING, item, text);
	m_item_data.Add(data);
	mii.cbSize = sizeof(mii);
	mii.fMask = MIIM_SUBMENU;
	mii.hSubMenu = submenu->m_hMenu;
	SetMenuItemInfo(menu->m_hMenu, item, FALSE, &mii);

	return submenu;
}
