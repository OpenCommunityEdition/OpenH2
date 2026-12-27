#ifndef __SCREEN_SETTINGS_H__
#define __SCREEN_SETTINGS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "networking/panorama/panorama_presence.h"

/* ---------- constants */

enum e_settings_list_item
{
	_settings_list_item_player_profiles = 0,
	_settings_list_item_game_types,
	_settings_list_item_video,
	_settings_list_item_audio,
	_settings_list_item_network_adapter,
	_settings_list_item_about,
	_settings_list_item_last,                     /* what it stood for is not known: it has no text and does nothing */
	k_settings_list_item_count
};

/* ---------- classes */

class c_settings_list : public c_list_widget
{
public:
	c_settings_list(short controller_mask);

	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count();

	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);

	void setting_selected(s_event_record *const &event, long const &datum_index);

	/* nobody calls it: the about dialog took its place; the name is ours */
	void display_about_dialog();

private:
	c_list_item_widget m_list_items[k_settings_list_item_count];
	c_slot2<c_settings_list, s_event_record *, long> m_item_selected_slot;
	bool m_has_last_item;
};

class c_screen_settings : public c_screen_with_menu
{
public:
	c_screen_settings(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
		c_screen_with_menu(_screen_settings, channel, window_index, controller_mask, &m_list),
		m_list(controller_mask)
	{
		user_interface_end_variant_editing();
		user_interface_clear_playlist();
	}

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return &c_screen_settings::load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_widget *screen = UI_NEW("e:\\h2v\\main\\source\\interface\\screens\\screen_settings.h", 69)
			c_screen_settings(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
		match_assert("e:\\h2v\\main\\source\\interface\\screens\\screen_settings.h", 70, screen != NULL);
		screen->set_allocated(true);
		panorama_presence_set(1); /* campaign is 3; which text 1 stands for the program does not show */
		user_interface_advance_to_screen(screen, parameters);
		return screen;
	}

private:
	c_settings_list m_list;
};

#endif // __SCREEN_SETTINGS_H__
