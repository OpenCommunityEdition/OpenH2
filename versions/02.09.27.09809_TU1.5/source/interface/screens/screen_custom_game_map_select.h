#ifndef __SCREEN_CUSTOM_GAME_MAP_SELECT_H__
#define __SCREEN_CUSTOM_GAME_MAP_SELECT_H__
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
	k_custom_game_map_list_item_count = 14
};

/* ---------- classes */

class c_custom_game_map_list : public c_list_widget
{
public:
	c_custom_game_map_list(short controller_mask);
	virtual void initialize();

	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return NUMBEROF(m_list_items);
	}

	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);

	void try_setting_list_to_last_used_profile();
	void custom_game_map_selected(s_event_record *const &event, long const &datum_index);

	void set_editing_playlist(bool editing_playlist)
	{
		m_editing_playlist = editing_playlist;
	}

private:
	c_list_item_widget m_list_items[k_custom_game_map_list_item_count];
	bool m_editing_playlist;
	c_slot2<c_custom_game_map_list, s_event_record *, long> m_item_selected_slot;
};

class c_screen_custom_game_map_select : public c_screen_with_menu
{
public:
	c_screen_custom_game_map_select(e_user_interface_channel channel, e_window_index window_index, short controller_mask, e_screen_id screen_id, bool editing_playlist) :
		c_screen_with_menu(screen_id, channel, window_index, controller_mask, &m_list),
		m_list(controller_mask),
		m_editing_playlist(editing_playlist)
	{
	}

	virtual void update();

	virtual void post_initialize()
	{
		m_list.set_editing_playlist(m_editing_playlist);
		c_screen_widget::post_initialize();
	}

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return m_editing_playlist ?
			&c_screen_custom_game_map_select::load_for_editing_playlist :
			&c_screen_custom_game_map_select::load_for_play;
	}

	static c_screen_widget *load_for_play(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_custom_game_map_select *screen = UI_NEW("..\\..\\source\\interface\\screens\\screen_custom_game_map_select.h", 86)
			c_screen_custom_game_map_select(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask, _screen_custom_game_map_select, false);
		match_assert("..\\..\\source\\interface\\screens\\screen_custom_game_map_select.h", 92, screen != NULL);
		screen->set_allocated(true);
		user_interface_advance_to_screen(screen, parameters);
		return screen;
	}

	static c_screen_widget *load_for_editing_playlist(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_custom_game_map_select *screen = UI_NEW("..\\..\\source\\interface\\screens\\screen_custom_game_map_select.h", 101)
			c_screen_custom_game_map_select(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask, _screen_playlist_map_select, true);
		match_assert("..\\..\\source\\interface\\screens\\screen_custom_game_map_select.h", 107, screen != NULL);
		screen->set_allocated(true);
		user_interface_advance_to_screen(screen, parameters);
		return screen;
	}

private:
	c_custom_game_map_list m_list;
	bool m_editing_playlist;
};

/* ---------- globals */

extern bool g_force_multiplayer_maps_unlocked;

#endif // __SCREEN_CUSTOM_GAME_MAP_SELECT_H__
