#ifndef __SCREEN_NETWORK_SQUAD_BROWSER_H__
#define __SCREEN_NETWORK_SQUAD_BROWSER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "interface/signal_slot.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "memory/data.h"

/* ---------- constants */

enum
{
	k_live_squad_list_item_count = 20,
	k_network_squad_list_item_count = 18
};

/* The names of the sort fields are ours; the header of the table has one for every column. */
enum e_squad_sort_field
{
	_squad_sort_field_none = 0,
	_squad_sort_field_session_name,
	_squad_sort_field_map_name,
	_squad_sort_field_game_type,
	_squad_sort_field_player_count,
	_squad_sort_field_status,
	_squad_sort_field_favorite,
	_squad_sort_field_dedicated_server,
	_squad_sort_field_custom_map,
	_squad_sort_field_friends,
	_squad_sort_field_unknown10,                  /* everything is equal */
	_squad_sort_field_variant_name,

	k_maximum_squad_sort_fields = 3
};

enum e_squad_sort_direction
{
	_squad_sort_direction_ascending = 0,
	_squad_sort_direction_descending,

	_squad_sort_direction_none = 3
};

/* ---------- forward declarations */

struct s_network_squad_status_data;

/* ---------- types */

struct s_squad_sort_field
{
	long field;
	long direction;
	bool active;
};

/* ---------- classes */

class c_network_squad_list : public c_list_widget
{
public:
	c_network_squad_list(short controller_mask, bool xbox_live);
	virtual void dispose();
	virtual void update();
	virtual bool handle_event(s_event_record *event);

	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return m_list_item_count;
	}

	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);

	bool handle_automation_event(s_event_record *event);
	bool handle_automation_mode_system_link_auto(s_event_record *event);
	bool handle_automation_mode_system_link_auto_host(s_event_record *event);
	bool handle_automation_mode_system_link_auto_join(s_event_record *event);
	bool handle_automation_mode_system_link_manual(s_event_record *event);
	bool handle_automation_mode_xbox_live_auto(s_event_record *event);
	bool handle_automation_mode_xbox_live_auto_host(s_event_record *event);
	bool handle_automation_mode_xbox_live_auto_join(s_event_record *event);
	bool handle_automation_mode_xbox_live_manual(s_event_record *event);
	bool handle_automation_mode_matchmaking(s_event_record *event);
	long automation_locate_advertised_squad_by_name(wchar_t const *name);
	void advance_page(char direction);
	void create_new_squad();
	void format_create_new_game(c_list_item_widget *item, bool is_create_new_game);
	void update_list_contents();
	s_network_squad_status_data const *get_target_network_game();
	void show_game_details(long advertised_squad_index, e_controller_index controller_index, bool unknown);
	void try_to_join_network_squad(s_event_record * const &event_record, long const &datum_index);
	void set_active(bool active);

	s_squad_sort_field get_sort_field(long field);
	s_squad_sort_field get_sort_field_by_priority(long priority);
	void set_primary_sort_field(s_squad_sort_field const *sort_field);
	void clear_sort_field(long priority);
	void sort_by_column(s_event_record *event, long column);

	long get_squad_count()
	{
		return m_list_data->actual_count;
	}

	bool server_list_empty()
	{
		return m_list_data == NULL || m_list_data->actual_count == 0;
	}

private:
	c_list_item_widget *m_list_items;
	long m_list_item_count;
	c_list_item_widget m_live_list_items[k_live_squad_list_item_count];
	c_list_item_widget m_network_list_items[k_network_squad_list_item_count];
	bool m_sorted;
	dword m_automation_search_start_time;
	c_slot2<c_network_squad_list, s_event_record *, long> m_item_selected_slot;
	s_squad_sort_field m_sort_fields[k_maximum_squad_sort_fields];

	/* the squad that keeps the focus, and its place on the screen, when the list is sorted */
	long m_squad_index_to_focus;
	long m_squad_position;
	bool m_active;
	bool m_xbox_live;
};

class c_screen_network_squad_browser : public c_screen_with_menu
{
public:
	c_screen_network_squad_browser(e_user_interface_channel channel, e_window_index window_index, short controller_mask, bool xbox_live);
	virtual void dispose();
	virtual void update();
	virtual bool handle_event(s_event_record *event);

	virtual bool handle_list_item_event(s_event_record *event)
	{
		return handle_event(event);
	}

	virtual void post_initialize();
	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *);

	static c_screen_widget *load_for_system_link(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_for_xbox_live(c_screen_widget_setup_parameters *parameters);

private:
	void start_search();
	long get_header_widget_index(long column);
	c_user_interface_widget *get_header_widget(long column);
	long get_column_of_header_widget(c_user_interface_widget const *widget);
	c_bitmap_widget *get_normal_column_bitmap(long column);
	c_bitmap_widget *get_hovered_column_bitmap(long column);
	c_bitmap_widget *get_sort_arrow_bitmap(long column);
	c_user_interface_widget *get_nth_child(long n);
	void update_selected_column();
	void update_hovered_column();
	void update_sort_arrows(long column);
	c_user_interface_widget *get_header_widget_at_cursor(bool select);
	long get_column_at_cursor(bool select);

	c_network_squad_list m_list;
	bool m_xbox_live;
	bool m_available_squads_initialized;
	bool m_unknown1F02;
	long m_selected_column;
	bool m_use_profile_search;                    /* the search that the profile of the player has */
};

#endif // __SCREEN_NETWORK_SQUAD_BROWSER_H__
