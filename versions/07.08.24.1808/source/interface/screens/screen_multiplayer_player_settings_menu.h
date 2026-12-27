#ifndef __SCREEN_MULTIPLAYER_PLAYER_SETTINGS_MENU_H__
#define __SCREEN_MULTIPLAYER_PLAYER_SETTINGS_MENU_H__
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

enum e_multiplayer_player_setting
{
	_multiplayer_player_setting_controller_settings = 0,
	_multiplayer_player_setting_voice_through_tv,
	_multiplayer_player_setting_voice_mask,
	_multiplayer_player_setting_appear_offline,
	k_number_of_multiplayer_player_settings
};

/* ---------- classes */

class c_multiplayer_player_settings_list : public c_list_widget
{
public:
	c_multiplayer_player_settings_list(short controller_mask);

	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return NUMBEROF(m_list_items);
	}

	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);

	static bool is_controller_settings_the_only_list_item(e_controller_index controller_index);

	void item_selected(s_event_record *const &event, long const &datum_index);

private:
	c_list_item_widget m_list_items[k_number_of_multiplayer_player_settings];
	c_slot2<c_multiplayer_player_settings_list, s_event_record *, long> m_item_selected_slot;
};

class c_screen_multiplayer_player_settings : public c_screen_with_menu
{
public:
	c_screen_multiplayer_player_settings(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
		c_screen_with_menu(_screen_multiplayer_player_settings, channel, window_index, controller_mask, &m_list),
		m_list(controller_mask)
	{
	}

	virtual bool handle_event(s_event_record *event);

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_multiplayer_player_settings *screen = UI_NEW("e:\\h2v\\main\\source\\interface\\screens\\screen_multiplayer_player_settings_menu.h", 60)
			c_screen_multiplayer_player_settings(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
		match_assert("e:\\h2v\\main\\source\\interface\\screens\\screen_multiplayer_player_settings_menu.h", 61, screen != NULL);
		screen->set_allocated(true);
		user_interface_advance_to_screen(screen, parameters);
		return screen;
	}

private:
	c_multiplayer_player_settings_list m_list;
};

#endif // __SCREEN_MULTIPLAYER_PLAYER_SETTINGS_MENU_H__
