#ifndef __SCREEN_MULTIPLAYER_PREGAME_LOBBY_H__
#define __SCREEN_MULTIPLAYER_PREGAME_LOBBY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "networking/network_game_manager.h"

/* ---------- classes */

class c_network_player_list_item : public c_list_item_widget
{
public:
	c_network_player_list_item()
	{
	}

	virtual bool contains_valid_data();
};

class c_network_player_list : public c_list_widget
{
public:
	c_network_player_list(short controller_mask);
	virtual void initialize();
	virtual void dispose();
	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);

	void player_selected(s_event_record *const &event, long const &datum_index);

protected:
	c_network_player_list_item *m_list_items[NETWORK_GAME_MAXIMUM_PLAYER_COUNT];
	c_slot2<c_network_player_list, s_event_record *, long> m_player_selected_slot;
};

class c_screen_multiplayer_pregame_lobby : public c_screen_widget
{
public:
	c_screen_multiplayer_pregame_lobby(e_user_interface_channel channel, e_window_index window_index);
	virtual void update();
	virtual bool handle_event(s_event_record *event);
	virtual void allocate_interactive_child_widget_objects();
	virtual void initialize(s_screen_widget_setup_parameters *parameters);

	virtual c_screen_widget *(*get_load_function())(s_screen_widget_setup_parameters *)
	{
		return load;
	}

	static c_screen_widget *load(s_screen_widget_setup_parameters *parameters);

protected:
	network_game_data m_game;
	c_network_player_list *m_player_list;
};

#endif // __SCREEN_MULTIPLAYER_PREGAME_LOBBY_H__
