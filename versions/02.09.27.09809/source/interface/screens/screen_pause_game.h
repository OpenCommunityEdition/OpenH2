#ifndef __SCREEN_PAUSE_GAME_H__
#define __SCREEN_PAUSE_GAME_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "memory/static_arrays.h"

/* ---------- constants */

enum e_pause_game_list_item
{
	_pause_game_list_item_continue = 0,
	_pause_game_list_item_revert_to_last_save,
	_pause_game_list_item_restart_level,
	_pause_game_list_item_controller_settings,
	_pause_game_list_item_save_and_quit,
	k_number_of_pause_game_list_items
};

/* ---------- classes */

class c_pause_game_list_item : public c_list_item_widget
{
public:
	c_pause_game_list_item();

	virtual bool handle_event(s_event_record *event);
};

class c_pause_game_list : public c_list_widget
{
public:
	c_pause_game_list(short controller_mask);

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
	c_pause_game_list_item m_list_items[k_number_of_pause_game_list_items];
	c_slot2<c_pause_game_list, s_event_record *, long> m_item_selected_slot;
};

class c_screen_pause_game : public c_screen_with_menu
{
public:
	c_screen_pause_game(e_user_interface_channel channel, e_window_index window_index, short controller_mask);
	virtual void update();
	virtual bool handle_event(s_event_record *event);
	virtual void initialize(c_screen_widget_setup_parameters *parameters);

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return &c_screen_pause_game::load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters);

	void continue_game();
	void revert_to_last_save();
	void restart_level(s_event_record *const &event);
	void controller_settings(s_event_record *const &event);
	void save_and_quit(s_event_record *const &event);
	void set_objectives();

private:
	c_pause_game_list m_list;
	c_static_wchar_string<256> m_objectives_string;
};

#endif // __SCREEN_PAUSE_GAME_H__
