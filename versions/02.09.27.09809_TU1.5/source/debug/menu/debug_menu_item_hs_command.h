#ifndef __DEBUG_MENU_ITEM_HS_COMMAND_H__
#define __DEBUG_MENU_ITEM_HS_COMMAND_H__
#pragma once

/* ---------- headers */

#include "debug/menu/debug_menu_item.h"

/* ---------- classes */

class c_debug_menu_item_hs_command :
	public c_debug_menu_item_numbered
{
public:
	c_debug_menu_item_hs_command(c_debug_menu *menu, char const *name, char const *command);
	virtual ~c_debug_menu_item_hs_command();

	virtual void notify_selected();
	virtual real_argb_color const *get_enabled_color();

private:
	char *m_command;
};

#endif // __DEBUG_MENU_ITEM_HS_COMMAND_H__
