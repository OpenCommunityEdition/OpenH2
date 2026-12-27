#ifndef __SCREEN_SEARCH_OPTION_GOLD_ONLY_H__
#define __SCREEN_SEARCH_OPTION_GOLD_ONLY_H__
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

enum e_search_option_gold_only
{
	_search_option_gold_only_enabled = 0,
	_search_option_gold_only_disabled,
	_search_option_gold_only_only,
	k_number_of_search_option_gold_only_list_items
};

/* ---------- classes */

class c_search_option_gold_only_edit_list : public c_list_widget
{
public:
	c_search_option_gold_only_edit_list(short controller_mask);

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
	c_list_item_widget m_list_items[k_number_of_search_option_gold_only_list_items];
	bool m_in_game;
	c_slot2<c_search_option_gold_only_edit_list, s_event_record *, long> m_item_selected_slot;
};

class c_screen_search_option_gold_only_menu : public c_screen_with_menu
{
public:
	c_screen_search_option_gold_only_menu(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
		c_screen_with_menu(_screen_search_option_gold_only_menu, channel, window_index, controller_mask, &m_edit_list),
		m_edit_list(controller_mask)
	{
	}

	virtual void post_initialize()
	{
		s_player_profile *profile = user_interface_get_edit_player_profile();
		if (profile != NULL)
		{
			switch (profile->search.gold_only)
			{
			case _player_profile_search_setting_on:
				m_edit_list.restore_focused_list_item_by_absolute_index(_search_option_gold_only_enabled);
				break;
			case _player_profile_search_setting_only:
				m_edit_list.restore_focused_list_item_by_absolute_index(_search_option_gold_only_only);
				break;
			case _player_profile_search_setting_off:
				m_edit_list.restore_focused_list_item_by_absolute_index(_search_option_gold_only_disabled);
				break;
			}
		}

		c_screen_widget::post_initialize();
	}

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return c_screen_search_option_gold_only_menu::load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_search_option_gold_only_menu *screen = UI_NEW("e:\\h2v\\main\\source\\interface\\screens\\screen_search_option_gold_only.h", 59)
			c_screen_search_option_gold_only_menu(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
		match_assert("e:\\h2v\\main\\source\\interface\\screens\\screen_search_option_gold_only.h", 60, screen != NULL);
		screen->set_allocated(true);
		user_interface_advance_to_screen(screen, parameters);
		return screen;
	}

private:
	c_search_option_gold_only_edit_list m_edit_list;
};

#endif // __SCREEN_SEARCH_OPTION_GOLD_ONLY_H__
