#ifndef __DYNAMIC_CONTEXT_MENU_H__
#define __DYNAMIC_CONTEXT_MENU_H__
#pragma once

/* ---------- headers */

#include <afxtempl.h>

/* ---------- types */

/* A context menu whose submenus are filled when they are opened. */
class c_dynamic_context_menu : public CWnd
{
public:
	c_dynamic_context_menu(CWnd* parent, CPoint position);
	virtual ~c_dynamic_context_menu();

	void track();

protected:
	CMenu* get_menu();

	bool add_separator(CMenu* menu);
	bool add_item(CMenu* menu, long data, const wchar_t* text);
	CMenu* add_submenu(CMenu* menu, long data, const wchar_t* text);

	virtual void on_open_submenu(CMenu* menu, long data, UINT index) = 0;
	virtual void on_select(long data) = 0;

	afx_msg void OnInitMenuPopup(CMenu* menu, UINT index, BOOL system_menu);

	DECLARE_MESSAGE_MAP()

private:
	CMenu m_menu;
	CArray<long> m_item_data;
	CArray<CMenu*, CMenu* const&> m_submenus;
};

#endif // __DYNAMIC_CONTEXT_MENU_H__
