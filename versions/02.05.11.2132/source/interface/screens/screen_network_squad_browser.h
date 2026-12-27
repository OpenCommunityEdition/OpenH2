#ifndef __SCREEN_NETWORK_SQUAD_BROWSER_H__
#define __SCREEN_NETWORK_SQUAD_BROWSER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "memory/data.h"
#include "networking/network_client_manager.h"

/* ---------- constants */

enum
{
	k_network_squad_list_item_count = 5
};

enum e_network_squad_join_state
{
	_network_squad_join_state_none = 0,
	_network_squad_join_state_searching,
	_network_squad_join_state_joining,
	_network_squad_join_state_joined
};

/* ---------- forward declarations */

class c_text_widget;

/* ---------- classes */

struct s_network_squad_list_item : s_datum_header
{
	advertised_game_data game;
};

class c_network_squad_list_item : public c_list_item_widget
{
public:
	c_network_squad_list_item()
	{
	}

	virtual bool contains_valid_data();
};

class c_network_squad_list : public c_list_widget
{
public:
	c_network_squad_list(short controller_mask);
	virtual void initialize();
	virtual void dispose();
	virtual void update();
	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);

	void try_to_join_network_squad(s_event_record *const &event, long const &datum_index);

	bool server_list_is_not_empty()
	{
		return m_list_data != NULL && data_next_index(m_list_data, NONE) != NONE;
	}

protected:
	c_network_squad_list_item *m_list_items[k_network_squad_list_item_count];
	c_slot2<c_network_squad_list, s_event_record *, long> m_item_selected_slot;
};

class c_screen_network_squad_browser : public c_screen_widget
{
public:
	c_screen_network_squad_browser(e_user_interface_channel channel, e_window_index window_index);
	virtual void dispose();
	virtual void update();
	virtual bool handle_event(s_event_record *event);
	virtual void allocate_interactive_child_widget_objects();
	virtual void pre_initialize();
	virtual void initialize(s_screen_widget_setup_parameters *parameters);

	virtual c_screen_widget *(*get_load_function())(s_screen_widget_setup_parameters *)
	{
		return load;
	}

	static c_screen_widget *load(s_screen_widget_setup_parameters *parameters);

	void advance_to_custom_game_profile_select_screen();
	void advance_to_pregame_lobby_screen();
	void change_join_state(e_network_squad_join_state join_state);
	bool create_new_squad_session(bool single_box);
	bool initiate_join(s_network_squad_list_item *item);

	e_network_squad_join_state get_join_state()
	{
		return m_join_state;
	}

protected:
	c_network_squad_list *m_network_squad_list;
	c_text_widget *m_status_text;
	e_network_squad_join_state m_join_state;
};

#endif // __SCREEN_NETWORK_SQUAD_BROWSER_H__
