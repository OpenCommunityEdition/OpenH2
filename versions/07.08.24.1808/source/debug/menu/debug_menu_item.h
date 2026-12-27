#ifndef __DEBUG_MENU_ITEM_H__
#define __DEBUG_MENU_ITEM_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

class c_debug_menu;
union point2d;
union real_argb_color;

/* ---------- classes */

class c_debug_menu_item
{
public:
	c_debug_menu_item(c_debug_menu *menu, char const *name, c_debug_menu *child, bool active);
	virtual ~c_debug_menu_item();

	virtual void update();
	virtual void render(point2d const &position);
	virtual void notify_selected();
	virtual void open();
	virtual void notify_left() {}
	virtual void notify_right() {}
	virtual real_argb_color const *get_enabled_color();
	virtual real_argb_color const *get_background_color();

	void set_name(char const *name);
	char const *get_name();
	bool get_active() { return m_active; }
	void set_active(bool active) { m_active = active; }
	c_debug_menu *get_menu() { return m_menu; }
	c_debug_menu *get_child() { return m_child; }
	void set_data(long data) { m_data = data; }

protected:
	bool get_is_selection();
	short get_index();

private:
	enum
	{
		k_max_name_length = 64
	};

	char m_name[k_max_name_length];
	c_debug_menu *m_menu;
	c_debug_menu *m_child;
	bool m_active;
	long m_data;
};

class c_debug_menu_item_numbered :
	public c_debug_menu_item
{
public:
	c_debug_menu_item_numbered(c_debug_menu *menu, char const *name, c_debug_menu *child);

	virtual void render(point2d const &position);

protected:
	void render_number(point2d const &position);
	short get_indent();
};

#endif // __DEBUG_MENU_ITEM_H__
