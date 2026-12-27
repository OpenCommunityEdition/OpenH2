/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/dynamic_context_menu.h"

/* DEBUG_NEW passes the variable THIS_FILE, the other checks the literal __FILE__ */
#undef THIS_FILE
static char THIS_FILE[] = ".\\dynamic_context_menu.cpp";

#define SOURCE_FILE ".\\dynamic_context_menu.cpp"

/* ---------- code */

c_dynamic_context_menu::c_dynamic_context_menu(CWnd* parent, CPoint position)
{
	CString wnd_class_name(AfxRegisterWndClass(0));

	CRect empty_rect(position, position);

	Create(wnd_class_name, _T(""), WS_CHILD, empty_rect, parent, 0);
	m_menu.CreatePopupMenu();
	m_item_data.Add(NONE);
}

BEGIN_MESSAGE_MAP(c_dynamic_context_menu, CWnd)
	ON_WM_INITMENUPOPUP()
END_MESSAGE_MAP()

c_dynamic_context_menu::~c_dynamic_context_menu()
{
	for (int index = 0, submenu_count = m_submenus.GetSize(); index < submenu_count; index++)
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

bool c_dynamic_context_menu::add_item(CMenu* menu, long data, const wchar_t* text)
{
	menu->AppendMenu(MF_STRING, m_item_data.GetSize(), text);
	m_item_data.Add(data);

	return true;
}

bool c_dynamic_context_menu::add_separator(CMenu* menu)
{
	menu->AppendMenu(MF_SEPARATOR);

	return true;
}

CMenu* c_dynamic_context_menu::add_submenu(CMenu* menu, long data, const wchar_t* text)
{
	CMenu* submenu = match_debug_new(71) CMenu;
	MENUINFO mi;

	submenu->CreatePopupMenu();
	mi.cbSize = sizeof(mi);
	mi.fMask = MIM_MENUDATA;
	mi.dwMenuData = data;
	submenu->SetMenuInfo(&mi);
	m_submenus.Add(submenu);

	UINT item = m_item_data.GetSize();

	menu->AppendMenu(MF_STRING, m_item_data.GetSize(), text);
	m_item_data.Add(data);

	MENUITEMINFO mii;

	mii.cbSize = sizeof(mii);
	mii.fMask = MIIM_SUBMENU;
	mii.hSubMenu = submenu->GetSafeHmenu();
	menu->SetMenuItemInfo(item, &mii);

	return submenu;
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
		on_select(m_item_data.GetAt(item));
	}
}

void c_dynamic_context_menu::OnInitMenuPopup(CMenu* menu, UINT index, BOOL system_menu)
{
	MENUINFO mi;

	mi.cbSize = sizeof(mi);
	mi.fMask = MIM_MENUDATA;
	menu->GetMenuInfo(&mi);
	on_open_submenu(menu, mi.dwMenuData, index);
}
