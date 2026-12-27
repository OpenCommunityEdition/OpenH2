#ifndef __SCREEN_KEYBOARD_SETTINGS_H__
#define __SCREEN_KEYBOARD_SETTINGS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/input_abstraction.h"
#include "interface/user_interface.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"

/* ---------- constants */

#define SCREEN_KEYBOARD_SETTINGS_H "e:\\h2v\\main\\source\\interface\\screens\\screen_keyboard_settings.h"

enum
{
	_keyboard_settings_item_right_hold = 0,
	_keyboard_settings_item_right_split,
	_keyboard_settings_item_left_hold,
	_keyboard_settings_item_custom,
	k_number_of_keyboard_settings_items
};

enum
{
	k_number_of_keyboard_settings_rows = 16,
	k_number_of_keyboard_settings_mouse_rows = 4,
	k_custom_keyboard_preset = 4
};

/* ---------- prototypes */

/* The names of these and of the members below are ours. */

/* which button of the control is the nth one of keyboard or mouse: NONE if there are not so many; or the first one, when first_if_missing is set */
long keyboard_settings_find_button(long n, char control, gamepad_input_preferences const *preferences, bool first_if_missing);
void keyboard_settings_find_controls(long button, long device, gamepad_input_preferences const *preferences, long *controls, long maximum_control_count);
string_id keyboard_settings_get_control_string_id(long control);
void keyboard_settings_get_button_string(char control, c_static_wchar_string<512> *text, wchar_t const *hold_format, char button_index, gamepad_input_preferences const *preferences);

/* ---------- classes */

class c_keyboard_settings_edit_list : public c_list_widget
{
public:
	c_keyboard_settings_edit_list(short controller_mask);
	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return k_number_of_keyboard_settings_items;
	}

	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);

	void setting_selected(s_event_record * const &event, long const &data_index);

	void set_in_game(bool in_game)
	{
		m_in_game = in_game;
	}

	void set_lowercase(bool lowercase)
	{
		m_lowercase = lowercase;
	}

private:
	c_list_item_widget m_list_items[k_number_of_keyboard_settings_items];
	bool m_in_game;
	c_slot2<c_keyboard_settings_edit_list, s_event_record *, long> m_item_selected_slot;
	bool m_lowercase;
};

class c_screen_keyboard_settings_menu : public c_screen_with_menu
{
public:
	c_screen_keyboard_settings_menu(e_user_interface_channel channel, e_window_index window_index, short controller_mask, e_screen_id screen_id) :
		c_screen_with_menu(screen_id, channel, window_index, controller_mask, &m_edit_list),
		m_edit_list(controller_mask),
		m_displayed_item_index(NONE)
	{
		m_edit_list.set_lowercase(window_index == _console_window);
		m_in_game = false;
		m_advanced_window_index = window_index;
	}

	virtual void update();
	virtual bool handle_event(s_event_record *event);
	virtual void post_initialize();

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return m_id == _screen_keyboard_settings_menu_in_game ? load_for_in_game : load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_keyboard_settings_menu *screen = UI_NEW(SCREEN_KEYBOARD_SETTINGS_H, 137)
			c_screen_keyboard_settings_menu(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask, _screen_keyboard_settings_menu);
		match_assert(SCREEN_KEYBOARD_SETTINGS_H, 138, screen != NULL);

		screen->set_allocated(true);
		set_keyboard_preset(0);
		user_interface_advance_to_screen(screen, parameters);
		screen->m_in_game = false;

		return screen;
	}

	static c_screen_widget *load_for_in_game(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_keyboard_settings_menu *screen = UI_NEW(SCREEN_KEYBOARD_SETTINGS_H, 148)
			c_screen_keyboard_settings_menu(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask, _screen_keyboard_settings_menu_in_game);
		match_assert(SCREEN_KEYBOARD_SETTINGS_H, 149, screen != NULL);

		screen->set_allocated(true);
		screen->set_in_game(true);
		set_keyboard_preset(0);
		screen->m_in_game = true;
		user_interface_advance_to_screen(screen, parameters);

		return screen;
	}

	void set_in_game(bool in_game)
	{
		m_edit_list.set_in_game(in_game);
	}

	static long get_keyboard_preset()
	{
		return m_keyboard_preset;
	}

	static e_window_index get_advanced_window_index()
	{
		return m_advanced_window_index;
	}

	static void set_keyboard_preset(long keyboard_preset)
	{
		m_keyboard_preset = keyboard_preset;
	}

	static void set_previous_keyboard_preset(long keyboard_preset)
	{
		m_previous_keyboard_preset = keyboard_preset;
	}

private:
	long get_control_for_row(long row);
	c_text_widget *get_text_widget_for_row(long row);
	c_text_widget *get_text_widget_for_mouse_row(long row);
	long get_control_for_mouse_row(long row);

	/* what the advanced keyboard settings begin with */
	static long m_previous_keyboard_preset;
	static e_window_index m_advanced_window_index;
	static long m_keyboard_preset;

	c_keyboard_settings_edit_list m_edit_list;
	long m_displayed_item_index;
	bool m_in_game;
	gamepad_input_preferences m_preferences;
};

#endif // __SCREEN_KEYBOARD_SETTINGS_H__
