#ifndef __SCREEN_XBOX_LIVE_MAIN_MENU_H__
#define __SCREEN_XBOX_LIVE_MAIN_MENU_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "memory/static_arrays.h"

/* ---------- constants */

enum e_xbox_live_main_menu_item
{
	_xbox_live_main_menu_item_quickmatch = 0,
	_xbox_live_main_menu_item_optimatch,
	_xbox_live_main_menu_item_arrange_game,
	_xbox_live_main_menu_item_download_content,
	k_number_of_xbox_live_main_menu_items
};

/* ---------- classes */

class c_xbox_live_main_menu_list : public c_list_widget
{
public:
	c_xbox_live_main_menu_list(short controller_mask);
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

	bool handle_automation_event(s_event_record *event);
	bool handle_automation_mode_xbox_live_auto(s_event_record *event);
	bool handle_automation_mode_xbox_live_auto_host(s_event_record *event);
	bool handle_automation_mode_xbox_live_auto_join(s_event_record *event);
	bool handle_automation_mode_xbox_live_manual(s_event_record *event);
	bool handle_automation_mode_matchmaking(s_event_record *event);
	void item_selected(s_event_record *const &event, long const &datum_index);

private:
	c_list_item_widget m_list_items[k_number_of_xbox_live_main_menu_items];
	c_slot2<c_xbox_live_main_menu_list, s_event_record *, long> m_item_selected_slot;
};

class c_screen_xbox_live_main_menu : public c_screen_with_menu
{
public:
	c_screen_xbox_live_main_menu(e_user_interface_channel channel, e_window_index window_index, short controller_mask);
	virtual void update();
	virtual bool handle_event(s_event_record *event);
	virtual void post_initialize();

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return &c_screen_xbox_live_main_menu::load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters);

private:
	bool m_message_of_the_day_loaded;
	c_static_wchar_string<256> m_message_of_the_day;
	c_xbox_live_main_menu_list m_list;
};

#endif // __SCREEN_XBOX_LIVE_MAIN_MENU_H__
