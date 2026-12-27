#ifndef __SCREEN_CUSTOM_GAME_MAP_SELECT_H__
#define __SCREEN_CUSTOM_GAME_MAP_SELECT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/screens/screen_custom_game_custom_map_select.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_text_block.h"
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

	void set_for_player_search(bool for_player_search)
	{
		m_for_player_search = for_player_search;
	}

private:
	c_list_item_widget m_list_items[k_custom_game_map_list_item_count];
	bool m_editing_playlist;
	c_slot2<c_custom_game_map_list, s_event_record *, long> m_item_selected_slot;
	bool m_for_player_search; /* the map goes into the search of the player profile */
};

/* Two lists of maps with a tab for each. The names of the members are ours. */
class c_screen_custom_game_map_select : public c_screen_with_menu
{
public:
	c_screen_custom_game_map_select(
		e_user_interface_channel channel,
		e_window_index window_index,
		short controller_mask,
		e_screen_id screen_id,
		bool editing_playlist,
		bool for_player_search) :
		c_screen_with_menu(screen_id, channel, window_index, controller_mask, &m_list),
		m_custom_map_list(controller_mask),
		m_list(controller_mask),
		m_editing_playlist(editing_playlist),
		m_active_list(_map_list_default),
		m_active_list_changed(false),
		m_respect_rights_text(controller_mask),
		m_unknown1F40(0)
	{
		set_for_player_search(for_player_search);
	}

	virtual void initialize(c_screen_widget_setup_parameters *parameters);
	virtual void dispose();
	virtual void update();
	virtual bool handle_event(s_event_record *event);
	virtual bool handle_mouse_event_for_tabs(s_event_record *event);

	virtual void post_initialize()
	{
		set_tab_widgets(try_and_get_nth_bitmap_widget(2), try_and_get_nth_bitmap_widget(3));
		m_list.try_setting_list_to_last_used_profile();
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
		c_screen_custom_game_map_select *screen = UI_NEW("e:\\h2v\\main\\source\\interface\\screens\\screen_custom_game_map_select.h", 137)
			c_screen_custom_game_map_select(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask, _screen_custom_game_map_select, false, false);
		match_assert("e:\\h2v\\main\\source\\interface\\screens\\screen_custom_game_map_select.h", 143, screen != NULL);
		screen->set_allocated(true);
		if (parameters->m_unknownC != 0)
		{
			screen->set_for_player_search(true);
		}
		user_interface_advance_to_screen(screen, parameters);
		return screen;
	}

	static c_screen_widget *load_for_editing_playlist(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_custom_game_map_select *screen = UI_NEW("e:\\h2v\\main\\source\\interface\\screens\\screen_custom_game_map_select.h", 159)
			c_screen_custom_game_map_select(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask, _screen_playlist_map_select, true, false);
		match_assert("e:\\h2v\\main\\source\\interface\\screens\\screen_custom_game_map_select.h", 165, screen != NULL);
		screen->set_allocated(true);
		user_interface_advance_to_screen(screen, parameters);
		return screen;
	}

	void set_for_player_search(bool for_player_search)
	{
		m_list.set_for_player_search(for_player_search);
		m_custom_map_list.set_for_player_search(for_player_search);
	}

private:
	enum
	{
		_map_list_default = 0,
		_map_list_custom,
		k_number_of_map_lists
	};

	c_custom_game_custom_map_list m_custom_map_list;
	c_custom_game_map_list m_list;
	bool m_editing_playlist;
	long m_active_list;
	bool m_active_list_changed;
	string_id m_header_strings[k_number_of_map_lists];
	c_normal_text_widget m_respect_rights_text;
	long m_unknown1F40;
};

/* ---------- globals */

extern bool g_force_multiplayer_maps_unlocked;

#endif // __SCREEN_CUSTOM_GAME_MAP_SELECT_H__
