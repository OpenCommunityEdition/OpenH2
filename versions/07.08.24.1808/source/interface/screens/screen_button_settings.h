#ifndef __SCREEN_BUTTON_SETTINGS_H__
#define __SCREEN_BUTTON_SETTINGS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/input.h"
#include "input/input_abstraction.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "saved_games/player_profile.h"

/* ---------- constants */

enum e_button_setting
{
	_button_setting_default = 0,
	_button_setting_south_paw,
	_button_setting_boxer,
	_button_setting_green_thumb,
	k_number_of_button_settings
};

/* ---------- classes */

class c_button_settings_edit_list : public c_list_widget
{
public:
	c_button_settings_edit_list(short controller_mask);

	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return NUMBEROF(m_list_items);
	}

	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);

	void setting_selected(s_event_record *const &event, long const &datum_index);

	void set_immediate_save(bool immediate_save)
	{
		m_immediate_save = immediate_save;
	}

private:
	c_list_item_widget m_list_items[k_number_of_button_settings];
	bool m_immediate_save;
	c_slot2<c_button_settings_edit_list, s_event_record *, long> m_item_selected_slot;
};

class c_screen_button_settings_menu : public c_screen_with_menu
{
public:
	c_screen_button_settings_menu(e_user_interface_channel channel, e_window_index window_index, short controller_mask, e_screen_id screen_id) :
		c_screen_with_menu(screen_id, channel, window_index, controller_mask, &m_edit_list),
		m_edit_list(controller_mask),
		m_last_gamepad_type((e_gamepad_type)NONE)
	{
	}

	virtual void update();
	virtual bool handle_event(s_event_record *event);
	virtual void post_initialize();

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return c_screen_button_settings_menu::load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_button_settings_menu *screen = UI_NEW("e:\\h2v\\main\\source\\interface\\screens\\screen_button_settings.h", 76)
			c_screen_button_settings_menu(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask, _screen_button_settings_menu);
		match_assert("e:\\h2v\\main\\source\\interface\\screens\\screen_button_settings.h", 77, screen != NULL);
		screen->set_allocated(true);
		screen->set_in_game(false);
		user_interface_advance_to_screen(screen, parameters);
		return screen;
	}

	static c_screen_widget *load_for_in_game(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_button_settings_menu *screen = UI_NEW("e:\\h2v\\main\\source\\interface\\screens\\screen_button_settings.h", 87)
			c_screen_button_settings_menu(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask, _screen_button_settings_menu_in_game);
		match_assert("e:\\h2v\\main\\source\\interface\\screens\\screen_button_settings.h", 88, screen != NULL);
		screen->set_allocated(true);
		screen->set_immediate_save(true);
		screen->set_in_game(true);
		user_interface_advance_to_screen(screen, parameters);
		return screen;
	}

	void set_in_game(bool in_game)
	{
		m_in_game = in_game;
	}

protected:
	void set_immediate_save(bool immediate_save)
	{
		m_edit_list.set_immediate_save(immediate_save);
	}

private:
	c_button_settings_edit_list m_edit_list;
	e_gamepad_type m_last_gamepad_type;
	bool m_in_game;
};

#endif // __SCREEN_BUTTON_SETTINGS_H__
