#ifndef __DYNAMIC_CONTEXT_MENU_H__
#define __DYNAMIC_CONTEXT_MENU_H__
#pragma once

/* ---------- types */

/* A menu that is built when it is needed. Its window exists only to get the messages of the menu. */
class c_dynamic_context_menu : public CWindowImpl<c_dynamic_context_menu>
{
public:
	c_dynamic_context_menu(HWND parent, CPoint point);
	~c_dynamic_context_menu();

	DECLARE_WND_CLASS(L"dynamic_context_menu_window")

	/* the message map lies in wtl_dynamic_context_menu.cpp */
	virtual BOOL ProcessWindowMessage(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, LRESULT &lResult, DWORD dwMsgMapID = 0);

	LRESULT OnInitMenuPopup(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL &bHandled);

	/* Shows the menu and waits until something is selected. */
	void run();

	CMenuHandle get_menu() const;
	bool add_item(CMenuHandle menu, long value, wchar_t const *text);
	bool add_separator(CMenuHandle menu);
	CMenuHandle add_submenu(CMenuHandle menu, long value, wchar_t const *text);

protected:
	/* `value` is that of the submenu. */
	virtual void on_open_submenu(CMenuHandle menu, long value, long index) = 0;
	virtual void on_select_item(long value) = 0;

	CMenu m_menu;
	CSimpleArray<long> m_item_values;
	CSimpleArray<CMenu> m_submenus;
};

#endif // __DYNAMIC_CONTEXT_MENU_H__
