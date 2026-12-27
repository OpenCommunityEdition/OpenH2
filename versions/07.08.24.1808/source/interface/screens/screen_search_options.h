#ifndef __SCREEN_SEARCH_OPTIONS_H__
#define __SCREEN_SEARCH_OPTIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "saved_games/player_profile.h"

/* ---------- constants */

enum
{
	k_number_of_search_options_list_items = 1
};

/* ---------- classes */

/* The screen shows the options of the last search; its only item starts the search. */
class c_search_options_list : public c_list_widget
{
public:
	c_search_options_list(short controller_mask);
	virtual ~c_search_options_list();
	virtual bool handle_event(s_event_record *event);

	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return NUMBEROF(m_list_items);
	}

	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);

	void item_selected(s_event_record *const &event, long const &datum_index);
	long get_focused_item_value();

	s_player_profile *get_profile()
	{
		return m_profile;
	}

private:
	c_list_item_widget m_list_items[k_number_of_search_options_list_items];
	c_slot2<c_search_options_list, s_event_record *, long> m_item_selected_slot;
	s_player_profile *m_profile;
};

class c_screen_search_options : public c_screen_widget
{
public:
	c_screen_search_options(e_user_interface_channel channel, e_window_index window_index, short controller_mask);
	virtual void update();
	virtual bool handle_event(s_event_record *event);
	virtual void initialize(c_screen_widget_setup_parameters *parameters);
	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *);

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters);

private:
	void update_options();

	c_search_options_list m_list;
};

#endif // __SCREEN_SEARCH_OPTIONS_H__
