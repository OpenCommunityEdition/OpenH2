#ifndef __DEBUG_MENU_SCROLL_H__
#define __DEBUG_MENU_SCROLL_H__
#pragma once

/* ---------- headers */

#include "debug/menu/debug_menu.h"

/* ---------- classes */

class c_debug_menu_scroll :
	public c_debug_menu
{
public:
	c_debug_menu_scroll(c_debug_menu *parent, short num_visible, char const *name);

	virtual void update();
	virtual void render(point2d const &position);
	virtual void open();

	short get_num_visible();
	short get_first();

protected:
	virtual short get_num_items_to_render() { return _tmpl_MIN(get_num_items(), get_num_visible()); }

private:
	void set_num_visible(short num_visible);
	void set_first(short first);

	short m_num_visible;
	short m_first;
};

#endif // __DEBUG_MENU_SCROLL_H__
