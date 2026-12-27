#ifndef __SCREEN_MAIN_MENU_H__
#define __SCREEN_MAIN_MENU_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "networking/session/network_session_virtual_couch.h"

/* ---------- constants */

enum e_main_menu_item
{
	_main_menu_item_campaign = 0,
	_main_menu_item_xbox_live,
	_main_menu_item_system_link,
	_main_menu_item_settings,
	_main_menu_item_guide,
	_main_menu_item_quit,
	k_number_of_main_menu_items
};

/* ---------- classes */

class c_main_menu_list : public c_list_widget
{
public:
	c_main_menu_list(short controller_mask);
	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return k_number_of_main_menu_items;
	}

	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);

	void item_selected(s_event_record * const &event, long const &datum_index);
	void campaign(s_event_record * const &event);
	void xbox_live(s_event_record * const &event);
	void system_link(s_event_record * const &event);
	void settings(s_event_record * const &event);
	void quit(s_event_record * const &event);

	bool item_needs_license(long item)
	{
		return item == _main_menu_item_system_link || item == _main_menu_item_xbox_live;
	}

	bool item_is_enabled(long item);

private:
	c_list_item_widget m_list_items[k_number_of_main_menu_items];
	c_slot2<c_main_menu_list, s_event_record *, long> m_item_selected_slot;
};

class c_screen_main_menu : public c_screen_with_menu
{
public:
	c_screen_main_menu(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
		c_screen_with_menu(_screen_main_menu, channel, window_index, controller_mask, &m_main_menu_list),
		m_main_menu_list(controller_mask)
	{
	}

	virtual void update();
	virtual bool handle_event(s_event_record *event);
	virtual void post_initialize();
	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters);

	bool handle_automation_event(s_event_record *event);

private:
	c_main_menu_list m_main_menu_list;
};

/* ---------- prototypes */

bool main_menu_automatic_button_press_enabled(bool const *new_value);

/* ---------- globals */

/* the next update of the main menu says that the demonstration is over; the name is ours */
extern bool g_main_menu_show_demo_over_message;

/* a game that the user is to join once signed in; the names are ours */
extern bool g_main_menu_join_pending;
extern bool g_main_menu_join_via_invite;
extern s_xsession_info g_main_menu_join_session_info;
extern e_controller_index g_main_menu_join_controller_index;

/* ---------- inline code */

inline void main_menu_show_demo_over_message(void)
{
	g_main_menu_show_demo_over_message = true;
}

inline void main_menu_set_pending_join(bool pending, s_xsession_info const *session_info, e_controller_index controller_index, bool joining_via_invite)
{
	g_main_menu_join_pending = pending;
	g_main_menu_join_session_info = *session_info;
	g_main_menu_join_controller_index = controller_index;
	g_main_menu_join_via_invite = joining_via_invite;
}

#endif // __SCREEN_MAIN_MENU_H__
