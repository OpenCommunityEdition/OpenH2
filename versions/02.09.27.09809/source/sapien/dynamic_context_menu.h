#ifndef __DYNAMIC_CONTEXT_MENU_H__
#define __DYNAMIC_CONTEXT_MENU_H__
#pragma once

/* ---------- types */

/* A menu that is built when it is needed. Its window exists only to get the messages of the menu. */
class c_dynamic_context_menu : public CWindowImpl<c_dynamic_context_menu>
{
public:
	c_dynamic_context_menu(HWND parent, POINT point);
	~c_dynamic_context_menu();

	DECLARE_WND_CLASS("dynamic_context_menu_window")

	BEGIN_MSG_MAP(c_dynamic_context_menu)
		MESSAGE_HANDLER(WM_INITMENUPOPUP, OnInitMenuPopup)
	END_MSG_MAP()

	LRESULT OnInitMenuPopup(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled);

	/* Shows the menu and waits until something is selected. */
	void run();

	CMenuHandle get_menu() const;
	bool add_separator(HMENU menu);
	bool add_item(HMENU menu, long value, char const *text);

protected:
	/* `value` is that of the submenu. */
	virtual void on_open_submenu(HMENU menu, long value, long index) = 0;
	virtual void on_select_item(long value) = 0;

	CMenu m_menu;
	CSimpleArray<long> m_item_values;
	CSimpleArray<CMenu> m_submenus;
};

#endif // __DYNAMIC_CONTEXT_MENU_H__
