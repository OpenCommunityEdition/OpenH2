#ifndef __SCREEN_ONLINE_Y_MENU_H__
#define __SCREEN_ONLINE_Y_MENU_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "interface/screens/screen_online_y_menu_clanmates_list.h"
#include "interface/screens/screen_online_y_menu_friends_list.h"
#include "interface/screens/screen_online_y_menu_recent_players_list.h"
#include "interface/user_interface_widget_tab_view.h"
#include "interface/user_interface_widget_window.h"
#include "memory/static_arrays.h"
#include "networking/online/online_messaging_xbox.h"

/* ---------- constants */

/* The frames of the icons next to a player in the lists. */
enum e_online_menu_icon
{
	_online_menu_icon_online = 0,
	_online_menu_icon_request_received,
	_online_menu_icon_request_sent,
	_online_menu_icon_muted,
	_online_menu_icon_voice,
	_online_menu_icon_no_headset,
	_online_menu_icon_message,
	_online_menu_icon_game_invite_sent,

	/* one frame for every number up to nine */
	_online_menu_icon_two_messages = 9,
	_online_menu_icon_many_messages = 17,
	_online_menu_icon_game_invite,
	_online_menu_icon_in_party,
	_online_menu_icon_two_game_invites,
	_online_menu_icon_many_game_invites = 28,
	_online_menu_icon_party_leader,
	_online_menu_icon_talking
};

/* ---------- classes */

/* One tab of the menu; it shows the player who opened it above the list. */
class c_screen_online_menu_pane : public c_screen_widget
{
public:
	c_screen_online_menu_pane(e_user_interface_channel channel, e_window_index window_index, short controller_mask);
	virtual void update();

protected:
	bool m_is_clanmates_pane;
	c_static_wchar_string<512> m_display_name;
};

class c_screen_online_menu_friends_list_pane : public c_screen_online_menu_pane
{
public:
	c_screen_online_menu_friends_list_pane(e_user_interface_channel channel, e_window_index window_index, short controller_mask);
	virtual bool handle_event(s_event_record *event);

	virtual void initialize(c_screen_widget_setup_parameters *parameters)
	{
		c_user_interface_widget::initialize();
	}

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return &c_screen_online_menu_friends_list_pane::load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters)
	{
		return NULL;
	}

	s_message_summary const *get_message_summaries(long *count);

	c_friends_list *get_friends_list()
	{
		return &m_friends_list;
	}

	void set_controller_index(e_controller_index controller_index)
	{
		m_controller_index = controller_index;
		m_friends_list.set_controller_index(controller_index);
	}

private:
	e_controller_index m_controller_index;
	c_friends_list m_friends_list;
};

class c_screen_online_menu_recent_players_list_pane : public c_screen_online_menu_pane
{
public:
	c_screen_online_menu_recent_players_list_pane(e_user_interface_channel channel, e_window_index window_index, short controller_mask);
	virtual bool handle_event(s_event_record *event);

	virtual void initialize(c_screen_widget_setup_parameters *parameters)
	{
		c_user_interface_widget::initialize();
	}

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return &c_screen_online_menu_recent_players_list_pane::load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters)
	{
		return NULL;
	}

	s_message_summary const *get_message_summaries(long *count);

	c_recent_players_list *get_recent_players_list()
	{
		return &m_recent_players_list;
	}

	void set_controller_index(e_controller_index controller_index)
	{
		m_controller_index = controller_index;
		m_recent_players_list.set_controller_index(controller_index);
	}

private:
	e_controller_index m_controller_index;
	c_recent_players_list m_recent_players_list;
};

class c_screen_online_menu_clanmates_list_pane : public c_screen_online_menu_pane
{
public:
	c_screen_online_menu_clanmates_list_pane(e_user_interface_channel channel, e_window_index window_index, short controller_mask);
	virtual bool handle_event(s_event_record *event);

	virtual void initialize(c_screen_widget_setup_parameters *parameters)
	{
		c_user_interface_widget::initialize();
	}

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return &c_screen_online_menu_clanmates_list_pane::load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters)
	{
		return NULL;
	}

	s_message_summary const *get_message_summaries(long *count);

	c_clanmates_list *get_clanmates_list()
	{
		return &m_clanmates_list;
	}

	void set_controller_index(e_controller_index controller_index)
	{
		m_controller_index = controller_index;
		m_clanmates_list.set_controller_index(controller_index);
	}

private:
	e_controller_index m_controller_index;
	c_clanmates_list m_clanmates_list;
};

class c_screen_online_menu_expanded : public c_screen_widget
{
public:
	c_screen_online_menu_expanded(e_user_interface_channel channel, e_window_index window_index, short controller_mask);
	virtual ~c_screen_online_menu_expanded();
	virtual void dispose();
	virtual void update();
	virtual void pre_initialize();
	virtual void initialize(c_screen_widget_setup_parameters *parameters);

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return &c_screen_online_menu_expanded::load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters);
	void delete_messages_from_non_friends(s_message_summary *messages, long count);
	s_message_summary const *get_message_summaries(long *count);

	bool friends_list_pane_is_active()
	{
		return m_tab_view.screen_is_active_tab(&m_friends_list_pane);
	}

	bool clanmates_list_pane_is_active()
	{
		return m_tab_view.screen_is_active_tab(&m_clanmates_list_pane);
	}

	bool recent_players_list_pane_is_active()
	{
		return m_tab_view.screen_is_active_tab(&m_recent_players_list_pane);
	}

private:
	e_controller_index m_controller_index;
	c_tab_view_widget m_tab_view;
	c_screen_online_menu_friends_list_pane m_friends_list_pane;
	c_screen_online_menu_clanmates_list_pane m_clanmates_list_pane;
	c_screen_online_menu_recent_players_list_pane m_recent_players_list_pane;
	s_message_summary m_messages[k_maximum_number_of_messages];
	long m_message_count;
	bool m_deleted_non_friend_messages;
};

#endif // __SCREEN_ONLINE_Y_MENU_H__
