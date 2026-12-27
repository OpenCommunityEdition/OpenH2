#ifndef __SCREEN_MULTIPLAYER_START_MENU_H__
#define __SCREEN_MULTIPLAYER_START_MENU_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"

/* ---------- constants */

enum
{
	k_multiplayer_pause_game_list_item_count = 5
};

/* ---------- classes */

class c_multiplayer_pause_game_list_item : public c_list_item_widget
{
public:
	c_multiplayer_pause_game_list_item();
	virtual bool handle_event(s_event_record *event);
};

class c_multiplayer_pause_game_list : public c_list_widget
{
public:
	c_multiplayer_pause_game_list(short controller_mask);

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

private:
	c_multiplayer_pause_game_list_item m_list_items[k_multiplayer_pause_game_list_item_count];
	c_slot2<c_multiplayer_pause_game_list, s_event_record *, long> m_item_selected_slot;
};

class c_screen_multiplayer_pause_game : public c_screen_with_menu
{
public:
	c_screen_multiplayer_pause_game(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
		c_screen_with_menu(_screen_multiplayer_start_menu, channel, window_index, controller_mask, &m_list),
		m_list(controller_mask)
	{
	}

	virtual void initialize(c_screen_widget_setup_parameters *parameters);
	virtual void post_initialize();
	virtual void update();
	virtual bool handle_event(s_event_record *event);

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return load;
	}

	void continue_game();
	void rebuild_button_keys();
	void leave_game(s_event_record *const &event);
	void settings(s_event_record *const &event);
	void handicap_settings(s_event_record *const &event);
	void change_teams(s_event_record *const &event);
	void squad_leader_administration(s_event_record *const &event);
	void end_game(s_event_record *const &event);
	void party_management(s_event_record *const &event);

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_multiplayer_pause_game *screen = UI_NEW("e:\\h2v\\main\\source\\interface\\screens\\screen_multiplayer_start_menu.h", 81)
			c_screen_multiplayer_pause_game(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
		match_assert("e:\\h2v\\main\\source\\interface\\screens\\screen_multiplayer_start_menu.h", 82, screen != NULL);
		screen->set_allocated(true);
		user_interface_advance_to_screen(screen, parameters);
		return screen;
	}

private:
	c_multiplayer_pause_game_list m_list;
};

/* ---------- globals */

extern bool g_multiplayer_pause_game_left_system_link_game;

#endif // __SCREEN_MULTIPLAYER_START_MENU_H__
