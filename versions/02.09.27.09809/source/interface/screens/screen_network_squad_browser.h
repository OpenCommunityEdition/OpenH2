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
	k_network_squad_list_item_count = 5
};

/* ---------- forward declarations */

struct s_network_squad_status_data;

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
		return k_network_squad_list_item_count;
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
	void update_list_contents();
	s_network_squad_status_data const *get_target_network_game();
	void try_to_join_network_squad(s_event_record * const &event_record, long const &datum_index);
	void set_active(bool active);

	bool server_list_empty()
	{
		return m_list_data == NULL || m_list_data->actual_count == 0;
	}

private:
	c_list_item_widget m_list_items[k_network_squad_list_item_count];
	dword m_automation_search_start_time;
	c_slot2<c_network_squad_list, s_event_record *, long> m_item_selected_slot;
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
	virtual void post_initialize();
	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *);

	static c_screen_widget *load_for_system_link(c_screen_widget_setup_parameters *parameters);
	static c_screen_widget *load_for_xbox_live(c_screen_widget_setup_parameters *parameters);

private:
	c_network_squad_list m_list;
	bool m_xbox_live;
	bool m_available_squads_initialized;
	bool m_unknown93E;
};

#endif // __SCREEN_NETWORK_SQUAD_BROWSER_H__
