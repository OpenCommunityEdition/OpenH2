#ifndef __TAG_STRING_CONTEXT_MENU_H__
#define __TAG_STRING_CONTEXT_MENU_H__
#pragma once

/* ---------- headers */

#include "guerilla/dynamic_context_menu.h"

/* ---------- types */

class c_string_editor_definition;

/* The strings of a c_string_editor_definition as a menu. */
class c_string_context_menu : public c_dynamic_context_menu
{
public:
	c_string_context_menu(long tag_index, CWnd* parent, CPoint position, c_string_editor_definition* string_editor);
	virtual ~c_string_context_menu();

	void track();

	/* the string that was selected, or an empty one */
	const CString& get_string();

protected:
	virtual void on_open_submenu(CMenu* menu, long data, UINT index);
	virtual void on_select(long data);

private:
	void add_items(long parent_item, CMenu* menu);

	CString m_string;
	c_string_editor_definition* m_string_editor;
};

#endif // __TAG_STRING_CONTEXT_MENU_H__
