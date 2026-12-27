#ifndef __SCREEN_KEYBOARD_SETTINGS_MENU_H__
#define __SCREEN_KEYBOARD_SETTINGS_MENU_H__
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

enum e_keyboard_settings_menu_item
{
	_keyboard_settings_menu_item_keyboard = 0,
	_keyboard_settings_menu_item_look_sensitivity,
	_keyboard_settings_menu_item_invert_look,
	_keyboard_settings_menu_item_invert_dual_wield,
	_keyboard_settings_menu_item_auto_level,
	_keyboard_settings_menu_item_restore_defaults,
	k_number_of_keyboard_settings_menu_items
};

/* ---------- classes */

class c_keyboard_settings_menu_edit_list : public c_list_widget
{
public:
	c_keyboard_settings_menu_edit_list(short controller_mask);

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

private:
	c_list_item_widget m_list_items[k_number_of_keyboard_settings_menu_items];
	c_slot2<c_keyboard_settings_menu_edit_list, s_event_record *, long> m_item_selected_slot;
};

class c_screen_main_keyboard_settings_menu : public c_screen_with_menu
{
public:
	c_screen_main_keyboard_settings_menu(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
		c_screen_with_menu(_screen_main_keyboard_settings_menu, channel, window_index, controller_mask, &m_list),
		m_list(controller_mask)
	{
	}

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return &c_screen_main_keyboard_settings_menu::load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_main_keyboard_settings_menu *screen = UI_NEW("e:\\h2v\\main\\source\\interface\\screens\\screen_keyboard_settings_menu.h", 54)
			c_screen_main_keyboard_settings_menu(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
		match_assert("e:\\h2v\\main\\source\\interface\\screens\\screen_keyboard_settings_menu.h", 55, screen != NULL);
		screen->set_allocated(true);
		user_interface_advance_to_screen(screen, parameters);
		return screen;
	}

private:
	c_keyboard_settings_menu_edit_list m_list;
};

#endif // __SCREEN_KEYBOARD_SETTINGS_MENU_H__
