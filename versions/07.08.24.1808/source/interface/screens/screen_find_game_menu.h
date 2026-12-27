#ifndef __SCREEN_FIND_GAME_MENU_H__
#define __SCREEN_FIND_GAME_MENU_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"

/* ---------- constants */

#define SCREEN_FIND_GAME_MENU_H "e:\\h2v\\main\\source\\interface\\screens\\screen_find_game_menu.h"

enum
{
	_find_game_menu_quickmatch = 0,
	_find_game_menu_optimatch,
	_find_game_menu_find_games,
	k_number_of_find_game_menu_items
};

/* ---------- classes */

class c_find_game_menu_list : public c_list_widget
{
public:
	c_find_game_menu_list(short controller_mask);
	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return k_number_of_find_game_menu_items;
	}

	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);

	void item_selected(s_event_record * const &event, long const &data_index);

protected:
	c_list_item_widget m_list_items[k_number_of_find_game_menu_items];
	c_slot2<c_find_game_menu_list, s_event_record *, long> m_item_selected_slot;
};


class c_screen_find_game_menu : public c_screen_with_menu
{
public:
	c_screen_find_game_menu(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
		c_screen_with_menu(_screen_find_game_menu, channel, window_index, controller_mask, &m_list),
		m_list(controller_mask)
	{
	}

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_find_game_menu *screen = UI_NEW(SCREEN_FIND_GAME_MENU_H, 54) c_screen_find_game_menu(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
		match_assert(SCREEN_FIND_GAME_MENU_H, 55, screen != NULL);

		screen->set_allocated(true);
		user_interface_advance_to_screen(screen, parameters);

		return screen;
	}

protected:
	c_find_game_menu_list m_list;
};

#endif // __SCREEN_FIND_GAME_MENU_H__
