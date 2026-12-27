/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries.h"
#include "guerilla/tag_string_context_menu.h"
#include "tag_files/tag_string_editor.h"

/* ---------- constants */

#undef THIS_FILE
#define THIS_FILE ".\\tag_string_context_menu.cpp"

enum
{
	MAXIMUM_MENU_STRING_LENGTH = 256
};

/* ---------- code */

c_string_context_menu::c_string_context_menu(long tag_index, CWnd* parent, CPoint position, c_string_editor_definition* string_editor) :
	c_dynamic_context_menu(parent, position),
	m_string_editor(string_editor)
{
	m_string_editor->initialize(tag_index);
	add_items(NONE, get_menu());
}

c_string_context_menu::~c_string_context_menu()
{
	m_string_editor->dispose();
}

void c_string_context_menu::track()
{
	c_dynamic_context_menu::track();
}

const CString& c_string_context_menu::get_string()
{
	return m_string;
}

void c_string_context_menu::on_open_submenu(CMenu* menu, long data, UINT index)
{
	if (data != NONE && menu->GetMenuItemCount() == 0)
	{
		add_items(data, menu);
	}
}

void c_string_context_menu::on_select(long data)
{
	m_string_editor->get_string(data, m_string.GetBuffer(MAXIMUM_MENU_STRING_LENGTH), MAXIMUM_MENU_STRING_LENGTH);
	m_string.ReleaseBuffer();
}

void c_string_context_menu::add_items(long parent_item, CMenu* menu)
{
	long item_count = m_string_editor->get_child_count(parent_item);

	for (long index = 0; index < item_count; index++)
	{
		long item = m_string_editor->get_child(parent_item, index);
		long type = m_string_editor->get_item_type(item);

		switch (type)
		{
		case _tag_string_item_string:
		case _tag_string_item_group:
			{
				CString text;

				m_string_editor->get_string(item, text.GetBuffer(MAXIMUM_MENU_STRING_LENGTH), MAXIMUM_MENU_STRING_LENGTH);
				text.ReleaseBuffer();

				switch (type)
				{
				case _tag_string_item_string:
					add_item(menu, item, text);
					break;
				case _tag_string_item_group:
					add_submenu(menu, item, text);
					break;
				}
			}
			break;
		case _tag_string_item_separator:
			add_separator(menu);
			break;
		default:
			match_vwarn(THIS_FILE, 91, false, NULL);
			break;
		}
	}
}
