#ifndef __SCREEN_THUMBSTICK_SETTINGS_H__
#define __SCREEN_THUMBSTICK_SETTINGS_H__
#pragma once

/* ---------- headers */

#include "input/input_abstraction.h"
#include "input/input_xbox.h"
#include "interface/signal_slot.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "saved_games/player_profile.h"

/* ---------- classes */

class c_thumbstick_settings_edit_list : public c_list_widget
{
public:
	c_thumbstick_settings_edit_list(short controller_mask);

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

protected:
	c_list_item_widget m_list_items[k_number_of_joystick_presets];
	bool m_immediate_save;
	c_slot2<c_thumbstick_settings_edit_list, s_event_record *, long> m_item_selected_slot;
};

class c_screen_thumbstick_settings_menu : public c_screen_with_menu
{
public:
	c_screen_thumbstick_settings_menu(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
		c_screen_with_menu(_screen_thumbstick_settings_menu, channel, window_index, controller_mask, &m_list),
		m_list(controller_mask),
		m_last_gamepad_type((e_gamepad_type)NONE)
	{
		if (window_index != _console_window)
		{
			set_id(_screen_thumbstick_settings_menu_in_game);
		}
	}

	virtual void update();

	virtual void post_initialize()
	{
		s_player_profile *profile = user_interface_get_edit_player_profile();
		switch (profile->controller_settings.joystick_preset)
		{
		case _joystick_preset_standard:
			m_list.restore_focused_list_item_by_absolute_index(_joystick_preset_standard);
			break;
		case _joystick_preset_south_paw:
			m_list.restore_focused_list_item_by_absolute_index(_joystick_preset_south_paw);
			break;
		case _joystick_preset_legacy:
			m_list.restore_focused_list_item_by_absolute_index(_joystick_preset_legacy);
			break;
		case _joystick_preset_legacy_south_paw:
			m_list.restore_focused_list_item_by_absolute_index(_joystick_preset_legacy_south_paw);
			break;
		default:
			m_list.restore_focused_list_item_by_absolute_index(_joystick_preset_standard);
			break;
		}

		c_screen_widget::post_initialize();
	}

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return c_screen_thumbstick_settings_menu::load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_thumbstick_settings_menu *screen = UI_NEW("..\\..\\source\\interface\\screens\\screen_thumbstick_settings.h", 67)
			c_screen_thumbstick_settings_menu(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
		match_assert("..\\..\\source\\interface\\screens\\screen_thumbstick_settings.h", 68, screen != NULL);
		screen->set_allocated(true);
		user_interface_advance_to_screen(screen, parameters);
		return screen;
	}

	static c_screen_widget *load_for_in_game(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_thumbstick_settings_menu *screen = UI_NEW("..\\..\\source\\interface\\screens\\screen_thumbstick_settings.h", 77)
			c_screen_thumbstick_settings_menu(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
		match_assert("..\\..\\source\\interface\\screens\\screen_thumbstick_settings.h", 78, screen != NULL);
		screen->set_allocated(true);
		screen->set_immediate_save(true);
		user_interface_advance_to_screen(screen, parameters);
		return screen;
	}

protected:
	void set_immediate_save(bool immediate_save)
	{
		m_list.set_immediate_save(immediate_save);
	}

	c_thumbstick_settings_edit_list m_list;
	e_gamepad_type m_last_gamepad_type;
};

#endif // __SCREEN_THUMBSTICK_SETTINGS_H__
