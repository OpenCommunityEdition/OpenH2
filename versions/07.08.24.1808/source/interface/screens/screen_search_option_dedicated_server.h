#ifndef __SCREEN_SEARCH_OPTION_DEDICATED_SERVER_H__
#define __SCREEN_SEARCH_OPTION_DEDICATED_SERVER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "saved_games/player_profile.h"

/* ---------- constants */

enum e_search_option_dedicated_server
{
	_dedicated_server_search_setting_on = 0,
	_dedicated_server_search_setting_off,
	_dedicated_server_search_setting_only,
	k_dedicated_server_search_setting_count
};

/* ---------- classes */

class c_search_option_dedicated_server_edit_list : public c_list_widget
{
public:
	c_search_option_dedicated_server_edit_list(short controller_mask);

	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return NUMBEROF(m_list_items);
	}

	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);

	void setting_selected(s_event_record *const &event, long const &datum_index);

private:
	c_list_item_widget m_list_items[k_dedicated_server_search_setting_count];
	bool m_in_game;
	c_slot2<c_search_option_dedicated_server_edit_list, s_event_record *, long> m_item_selected_slot;
};

class c_screen_search_option_dedicated_server_menu : public c_screen_with_menu
{
public:
	c_screen_search_option_dedicated_server_menu(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
		c_screen_with_menu(_screen_search_option_dedicated_server_menu, channel, window_index, controller_mask, &m_edit_list),
		m_edit_list(controller_mask)
	{
	}

	virtual void post_initialize()
	{
		s_player_profile *profile = user_interface_get_edit_player_profile();
		if (profile != NULL)
		{
			m_edit_list.restore_focused_list_item_by_absolute_index(profile->search.dedicated_server);
		}

		c_screen_widget::post_initialize();
	}

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return c_screen_search_option_dedicated_server_menu::load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_search_option_dedicated_server_menu *screen = UI_NEW("e:\\h2v\\main\\source\\interface\\screens\\screen_search_option_dedicated_server.h", 58)
			c_screen_search_option_dedicated_server_menu(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
		match_assert("e:\\h2v\\main\\source\\interface\\screens\\screen_search_option_dedicated_server.h", 59, screen != NULL);
		screen->set_allocated(true);
		user_interface_advance_to_screen(screen, parameters);
		return screen;
	}

private:
	c_search_option_dedicated_server_edit_list m_edit_list;
};

#endif // __SCREEN_SEARCH_OPTION_DEDICATED_SERVER_H__
