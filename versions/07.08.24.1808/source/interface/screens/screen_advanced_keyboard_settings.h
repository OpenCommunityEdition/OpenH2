#ifndef __SCREEN_ADVANCED_KEYBOARD_SETTINGS_H__
#define __SCREEN_ADVANCED_KEYBOARD_SETTINGS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/input_abstraction.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"

/* ---------- constants */

/* The names are those of the strings. */
enum e_advanced_keyboard_setting
{
	_advanced_keyboard_setting_movement_header = 0,
	_advanced_keyboard_setting_move_forward,
	_advanced_keyboard_setting_move_back,
	_advanced_keyboard_setting_strafe_left,
	_advanced_keyboard_setting_strafe_right,
	_advanced_keyboard_setting_jump,
	_advanced_keyboard_setting_crouch,
	_advanced_keyboard_setting_look_up,
	_advanced_keyboard_setting_look_down,
	_advanced_keyboard_setting_look_left,
	_advanced_keyboard_setting_look_right,
	_advanced_keyboard_setting_combat_header,
	_advanced_keyboard_setting_fire,
	_advanced_keyboard_setting_dual_left_weapon,
	_advanced_keyboard_setting_throw_grenade,
	_advanced_keyboard_setting_switch_grenade,
	_advanced_keyboard_setting_dual_pickup,
	_advanced_keyboard_setting_pickup_weapon,
	_advanced_keyboard_setting_exchange_weapon,
	_advanced_keyboard_setting_switch_weapon,
	_advanced_keyboard_setting_melee_attack,
	_advanced_keyboard_setting_drop_weapon,
	_advanced_keyboard_setting_reload,
	_advanced_keyboard_setting_vehicle_header,
	_advanced_keyboard_setting_enter_vehicle,
	_advanced_keyboard_setting_exit_vehicle,
	_advanced_keyboard_setting_brake,
	_advanced_keyboard_setting_emergency_brake,
	_advanced_keyboard_setting_banshee_roll,
	_advanced_keyboard_setting_vehicle_primary,
	_advanced_keyboard_setting_vehicle_secondary,
	_advanced_keyboard_setting_flip_vehicle,
	_advanced_keyboard_setting_ghost_boost,
	_advanced_keyboard_setting_actions_header,
	_advanced_keyboard_setting_using_device,
	_advanced_keyboard_setting_flashlight,
	_advanced_keyboard_setting_zoom,
	_advanced_keyboard_setting_zoom_in,
	_advanced_keyboard_setting_zoom_out,
	_advanced_keyboard_setting_global_chat,
	_advanced_keyboard_setting_team_chat,
	_advanced_keyboard_setting_multiplayer_scoreboard,
	_advanced_keyboard_setting_push_to_talk,
	k_number_of_advanced_keyboard_settings
};

enum
{
	k_number_of_advanced_keyboard_settings_list_items = 15,

	/* the last of the two keys or mouse buttons that the screen shows for each control */
	k_last_visible_button_of_control = 1,

	/* some settings stand for two controls at once */
	k_maximum_controls_per_setting = 3
};

enum e_keyboard_binding_state
{
	_keyboard_binding_state_none = 0,
	_keyboard_binding_state_waiting
};

/* ---------- globals */

/* what the dialogs behind this screen need; the names are ours */
extern bool g_waiting_for_key_to_bind;
extern gamepad_input_preferences *g_keyboard_settings_preferences;
extern e_window_index g_keyboard_settings_window_index;
extern e_user_interface_channel g_keyboard_settings_channel;

inline e_user_interface_channel keyboard_settings_get_channel(void)
{
	return g_keyboard_settings_channel;
}

inline e_window_index keyboard_settings_get_window_index(void)
{
	return g_keyboard_settings_window_index;
}

inline gamepad_input_preferences *keyboard_settings_get_preferences(void)
{
	return g_keyboard_settings_preferences;
}

/* ---------- classes */

/* The names of the classes come from the RTTI, most of those of the members are ours. */
class c_advanced_keyboard_settings_edit_list_item : public c_list_item_widget
{
public:
	c_advanced_keyboard_settings_edit_list_item() :
		c_list_item_widget(),
		m_clicked(false)
	{
	}

	virtual bool handle_event(s_event_record *event);
	virtual void received_focus(e_user_interface_focus focus);
	virtual void set_focus(bool focused);

	virtual e_widget_type get_type()
	{
		return m_type;
	}

	bool is_header();

	bool get_clicked()
	{
		return m_clicked;
	}

	bool get_shows_header()
	{
		return m_shows_header;
	}

	void set_shows_header(bool shows_header)
	{
		m_shows_header = shows_header;
	}

	bool m_clicked;
	bool m_shows_header;
};

class c_advanced_keyboard_settings_edit_list : public c_list_widget
{
public:
	c_advanced_keyboard_settings_edit_list(short controller_mask);
	virtual ~c_advanced_keyboard_settings_edit_list();
	virtual void update();
	virtual bool handle_event(s_event_record *event);
	virtual void pre_initialize();

	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return NUMBEROF(m_list_items);
	}

	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);
	virtual void setting_selected(s_event_record *const &event, long const &datum_index);

	c_bitmap_widget *get_indicator(c_user_interface_widget *item, long indicator_index, long column)
	{
		match_assert("e:\\h2v\\main\\source\\interface\\screens\\screen_advanced_keyboard_settings.h", 178, item);
		return item->try_and_get_nth_bitmap_widget(column * 4 + 2 + indicator_index);
	}

	e_keyboard_binding_state get_binding_state()
	{
		return m_binding_state;
	}

	void set_in_game(bool in_game)
	{
		m_in_game = in_game;
	}

	void show_indicators(c_user_interface_widget *item, long column);
	bool setting_is_header(long setting);
	c_text_widget *get_button_text_widget(c_user_interface_widget *item, long column);
	void update_from_profile(long unused);
	void update_button_text(c_user_interface_widget *item, long setting, long column);
	string_id get_setting_string_id(long setting);
	long get_control_for_setting(long setting);
	void add_linked_controls();
	void bind_new_button();
	void set_bitmap_widgets_visible(c_user_interface_widget *item, bool visible, long first_index);
	void set_text_widgets_visible(c_user_interface_widget *item, bool visible, long first_index);
	long get_focused_setting();
	void skip_headers(long setting, long direction);
	bool required_controls_have_buttons();
	bool select_column_at_cursor(c_user_interface_widget *item, bool start_binding);
	bool key_can_be_bound(long key_code);
	long get_control_group(long control);
	bool controls_can_share_button(long control, long other_control);
	bool event_cancels_binding(s_event_record *event);
	bool remove_new_mouse_button_from_hidden_buttons();
	bool handle_delete_event(s_event_record *event);
	bool button_can_be_bound(long button, long control, long device);
	void stop_binding();

private:
	c_advanced_keyboard_settings_edit_list_item m_list_items[k_number_of_advanced_keyboard_settings_list_items];
	bool m_in_game;
	c_slot2<c_advanced_keyboard_settings_edit_list, s_event_record *, long> m_item_selected_slot;
	long m_column;
	long m_displayed_column;
	e_keyboard_binding_state m_binding_state;
	byte unknown8D0[0x10]; /* 0x8D0 */
	c_normal_text_widget m_text_widget;
	gamepad_input_preferences m_preferences;
	bool m_modified;
	long m_new_device;
	long m_new_button;
	long m_new_button_msec_held;
	unsigned long m_new_button_start_time;
	long m_new_button_controls[k_maximum_controls_per_setting];
	unsigned long m_column_change_time;
};

class c_screen_advanced_keyboard_settings_menu : public c_screen_with_menu
{
public:
	c_screen_advanced_keyboard_settings_menu(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
		c_screen_with_menu(_screen_advanced_keyboard_settings_menu, channel, window_index, controller_mask, &m_list),
		m_list(controller_mask),
		m_unknown2EA0(NONE)
	{
		if (window_index != _console_window)
		{
			set_id(_screen_advanced_keyboard_settings_menu_in_game);
		}

		g_waiting_for_key_to_bind = false;
	}

	virtual void update();

	virtual void post_initialize()
	{
		m_list.restore_focused_list_item_by_absolute_index(_advanced_keyboard_setting_move_forward);
		c_screen_widget::post_initialize();
		m_list.update_from_profile(0);
	}

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_advanced_keyboard_settings_menu *screen = UI_NEW("e:\\h2v\\main\\source\\interface\\screens\\screen_advanced_keyboard_settings.h", 301)
			c_screen_advanced_keyboard_settings_menu(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
		match_assert("e:\\h2v\\main\\source\\interface\\screens\\screen_advanced_keyboard_settings.h", 302, screen != NULL);
		screen->set_allocated(true);
		user_interface_advance_to_screen(screen, parameters);
		return screen;
	}

	static c_screen_widget *load_for_in_game(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_advanced_keyboard_settings_menu *screen = UI_NEW("e:\\h2v\\main\\source\\interface\\screens\\screen_advanced_keyboard_settings.h", 311)
			c_screen_advanced_keyboard_settings_menu(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
		match_assert("e:\\h2v\\main\\source\\interface\\screens\\screen_advanced_keyboard_settings.h", 312, screen != NULL);
		screen->set_allocated(true);
		screen->set_in_game(true);
		user_interface_advance_to_screen(screen, parameters);
		return screen;
	}

	void set_in_game(bool in_game)
	{
		m_list.set_in_game(in_game);
	}

private:
	c_advanced_keyboard_settings_edit_list m_list;
	long m_unknown2EA0;
};

#endif // __SCREEN_ADVANCED_KEYBOARD_SETTINGS_H__
