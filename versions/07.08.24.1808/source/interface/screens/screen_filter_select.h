#ifndef __SCREEN_FILTER_SELECT_H__
#define __SCREEN_FILTER_SELECT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"

/* ---------- constants */

/* The names are those of the strings. */
enum
{
	_filter_select_item_map = 0,
	_filter_select_item_gametype,
	_filter_select_item_variant,
	_filter_select_item_gold_only,
	_filter_select_item_dedicated_server,
	_filter_select_item_max_players,
	_filter_select_item_favorites,
	_filter_select_item_description,
	_filter_select_item_show_full_games,
	_filter_select_item_restore_search_options,
	k_number_of_filter_select_items
};

/* ---------- forward declarations */

struct s_player_profile;

/* ---------- classes */

/* What the squad browser looks for: the search of the player's profile, which is edited while the list exists. */
class c_filter_select_list : public c_list_widget
{
public:
	c_filter_select_list(short controller_mask);
	virtual ~c_filter_select_list();
	virtual bool handle_event(s_event_record *event);

	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return k_number_of_filter_select_items;
	}

	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);

	void item_selected(s_event_record * const &event, long const &data_index);

#ifndef TAG_BUILD
	long get_focused_item_value();
#endif

private:
	c_list_item_widget m_list_items[k_number_of_filter_select_items];
	c_slot2<c_filter_select_list, s_event_record *, long> m_item_selected_slot;
	s_player_profile *m_search_profile;
};

class c_screen_filter_select : public c_screen_widget
{
public:
	c_screen_filter_select(e_user_interface_channel channel, e_window_index window_index, short controller_mask);
	virtual void update();
	virtual bool handle_event(s_event_record *event);
	virtual void initialize(c_screen_widget_setup_parameters *parameters);

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters);

private:
	c_filter_select_list m_list;
};

#endif // __SCREEN_FILTER_SELECT_H__
