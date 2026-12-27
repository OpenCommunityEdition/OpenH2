/* ---------- headers */

#include "cseries/cseries.h"
#include "input/input_abstraction.h"
#include "input/input_xbox.h"
#include "interface/screens/screen_advanced_keyboard_settings.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_dialog_callbacks.h"
#include "interface/user_interface_utilities.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "saved_games/player_profile.h"
#include "tag_files/string_ids.h"

#include <windows.h>

/* ---------- constants */

#define THIS_FILE "..\\interface\\screens\\screen_advanced_keyboard_settings.cpp"

enum
{
	/* a button that is held longer than this while it is bound counts only when it is held */
	k_new_button_hold_milliseconds = 233,

	k_column_change_milliseconds = 120,
	k_no_new_device = 3,
	k_maximum_found_controls = 10,
	k_maximum_conflicting_controls = 8,

	/* the event value of the movement of the mouse; the buttons come before it */
	k_first_mouse_movement = 8,

	k_keyboard_preset_custom = 4,

	k_control_group_exclusive = 1,
	k_control_group_on_foot,
	k_control_group_other
};

/* ---------- prototypes */

/* These are in screen_keyboard_settings.cpp; the names are ours. */
long keyboard_settings_find_button(long column, char control, gamepad_input_preferences const *preferences, bool unknown);
void keyboard_settings_find_controls(long button, long device, gamepad_input_preferences const *preferences, long *controls, long maximum_control_count);
void keyboard_settings_get_button_string(char control, c_static_wchar_string<512> *string, wchar_t const *hold_format, char button_index, gamepad_input_preferences const *preferences);

/* ---------- globals */

bool g_waiting_for_key_to_bind;
gamepad_input_preferences *g_keyboard_settings_preferences;
e_window_index g_keyboard_settings_window_index;
e_user_interface_channel g_keyboard_settings_channel;

/* ---------- public code */

c_advanced_keyboard_settings_edit_list::c_advanced_keyboard_settings_edit_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_in_game(false),
	m_item_selected_slot(this, &c_advanced_keyboard_settings_edit_list::setting_selected),
	m_column(0),
	m_displayed_column(0),
	m_binding_state(_keyboard_binding_state_none),
	m_text_widget(controller_mask),
	m_modified(false),
	m_new_button_start_time(0)
{
	m_list_data = user_interface_data_new_tracked(
		"advanced keyboard settings edit list",
		k_number_of_advanced_keyboard_settings,
		sizeof(s_list_item_datum),
		THIS_FILE,
		50);
	match_assert(THIS_FILE, 52, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long index = 0; index < m_list_data->maximum_count; index++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);

	g_keyboard_settings_channel = _user_interface_channel_gameshell_background;
	g_keyboard_settings_window_index = _window0;
	g_keyboard_settings_preferences = &m_preferences;
	stop_binding();
}

c_advanced_keyboard_settings_edit_list::~c_advanced_keyboard_settings_edit_list()
{
	g_keyboard_settings_preferences = NULL;
}

bool c_advanced_keyboard_settings_edit_list::handle_event(s_event_record *event)
{
	bool handled = false;
	bool select_item = false;

	if (handle_delete_event(event))
	{
		handled = true;
		m_modified = true;
	}
	else if (m_binding_state == _keyboard_binding_state_waiting)
	{
		long setting = get_focused_item_index();

		if (setting == NONE)
		{
			return false;
		}

		long control = get_control_for_setting(DATUM_INDEX_TO_ABSOLUTE_INDEX(setting));

		if (event_cancels_binding(event))
		{
			stop_binding();
			goto binding_handled;
		}
		else if (event->type == _event_type_key_captured &&
			key_can_be_bound(event->component) &&
			button_can_be_bound(event->component, control, _input_device_keyboard) &&
			m_new_button_start_time == 0)
		{
			m_new_button = input_abstraction_get_localized_key(event->component);
			m_new_device = _input_device_keyboard;
			m_new_button_msec_held = 0;
			m_new_button_controls[0] = control;
			add_linked_controls();
			m_new_button_start_time = user_interface_milliseconds();
		binding_handled:
			handled = true;
		}
		else if (event->type == _event_type_mouse_captured &&
			button_can_be_bound(event->event_value, control, _input_device_mouse) &&
			m_new_button_start_time == 0)
		{
			if (event->event_value < k_first_mouse_movement)
			{
				m_new_button = event->event_value;
				m_new_button = input_abstraction_get_localized_key(event->event_value);
				m_new_button_msec_held = 0;
				m_new_device = _input_device_mouse;
				m_new_button_controls[0] = control;
				add_linked_controls();
				m_new_button_start_time = user_interface_milliseconds();
				remove_new_mouse_button_from_hidden_buttons();
				handled = true;
			}
			else
			{
				m_new_button = event->event_value;
				m_new_button = input_abstraction_get_localized_key(event->event_value);
				m_new_button_msec_held = 0;
				m_new_device = _input_device_mouse;
				m_new_button_controls[0] = control;
				add_linked_controls();
				bind_new_button();
				stop_binding();
				m_modified = true;

				s_player_profile *profile = user_interface_get_edit_player_profile();
				match_assert(THIS_FILE, 170, profile);
				profile->controller_settings.keyboard_preset = k_keyboard_preset_custom;
				input_abstraction_preferences_to_controller_settings(&m_preferences, &profile->controller_settings);
				return true;
			}
		}
	}

	if (m_binding_state == _keyboard_binding_state_waiting)
	{
		return true;
	}

	if (!handled)
	{
		switch (event->type)
		{
		case _event_type_tab_right:
			m_column = m_column != k_last_visible_button_of_control ? m_column + 1 : k_last_visible_button_of_control;
			m_displayed_column = m_column;
			goto navigation_handled;
		case _event_type_tab_left:
			{
				long new_column = m_column;
				if (new_column != 0)
				{
					new_column = m_column - 1;
				}
				m_column = new_column;
				m_displayed_column = new_column;
				goto navigation_handled;
			}
		case _event_type_button_press:
			switch (event->component)
			{
			case _controller_component_button_a:
			case _controller_component_button_start:
				{
					m_binding_state = _keyboard_binding_state_waiting;
					long setting = get_focused_item_index();

					if (setting != NONE)
					{
						c_user_interface_widget *item = get_list_item_widget_from_item_data_index(setting);

						if (!setting_is_header(setting))
						{
							m_binding_state = _keyboard_binding_state_waiting;
							show_indicators(item, m_column);
						}
						else
						{
							select_item = true;
						}
					}
					else
					{
						select_item = true;
					}
				}
				break;
			case _controller_component_button_b:
				if (required_controls_have_buttons())
				{
					g_keyboard_settings_window_index = get_render_window();
					g_keyboard_settings_channel = get_channel();

					if (!m_modified)
					{
						user_interface_go_back_multiple(get_channel(), get_render_window(), 2);
					}
					else
					{
						display_error_dialog_ok_cancel(
							_user_interface_channel_game_error,
							_ui_error_overwrite_custom_keyboard_mappings,
							_console_window,
							0xFF,
							confirmed_overwrite_custom_keyboard_mappings,
							declined_overwrite_custom_keyboard_mappings,
							NULL,
							backed_out_of_overwrite_custom_keyboard_mappings);
					}
				}
				else
				{
					display_error_dialog_ok(_user_interface_channel_game_error, _ui_error_keyboard_mapping, _console_window, FLAG(event->controller), NULL, NULL);
				}
				handled = true;
				break;
			}
			break;
		case _event_type_tab_up:
		case _event_type_scroll_up:
			advance_list(-1);
			m_displayed_column = 1;
			skip_headers(get_focused_setting(), -1);
			m_column_change_time = user_interface_milliseconds();
			handled = true;
			break;
		case _event_type_tab_down:
		case _event_type_scroll_down:
			advance_list(1);
			m_displayed_column = 1;
			skip_headers(get_focused_setting(), 1);
			m_column_change_time = user_interface_milliseconds();
		navigation_handled:
			handled = true;
			break;
		case _event_type_mouse_click:
			select_item = true;
			break;
		}
	}

	m_displayed_column = m_column;

	if (select_item && !widget_has_other_interface_overlayed())
	{
		c_user_interface_widget *item = get_focused_child();

		if (item != NULL)
		{
			m_item_selected_signal.send(event, get_list_item_data_index(item));
		}
		else
		{
			for (long i = 0; i < k_number_of_advanced_keyboard_settings_list_items; i++)
			{
				c_advanced_keyboard_settings_edit_list_item *list_item = &m_list_items[i];

				if (list_item->get_clicked())
				{
					select_column_at_cursor(list_item, false);
					break;
				}
			}
		}

		handled = true;
	}

	if (!handled)
	{
		handled = c_list_widget::handle_event(event);

		if (!handled)
		{
			handled = c_user_interface_widget::handle_event(event);
		}
	}

	return handled;
}

void c_advanced_keyboard_settings_edit_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 346, item!=NULL);

	c_advanced_keyboard_settings_edit_list_item *settings_item = (c_advanced_keyboard_settings_edit_list_item *)item;
	long datum_index = item->get_data_index();
	short setting = (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	c_text_widget *text = (c_text_widget *)item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false);
	string_id string = get_setting_string_id(setting);

	set_text_widgets_visible(item, false, 0);

	if (text != NULL)
	{
		text->set_visible(true);
		text->set_string_from_string_id(string);
	}

	if (setting_is_header(setting))
	{
		set_bitmap_widgets_visible(item, false, 0);
		match_assert(THIS_FILE, 372, text);
		text->set_visible(false);
		text = item->try_and_get_nth_text_widget(3);
		match_assert(THIS_FILE, 377, text);
		text->set_string_from_string_id(string);
		text->set_visible(true);
		item->lost_focus(_user_interface_focus_controller);
		settings_item->set_shows_header(true);
	}
	else
	{
		if (settings_item->get_shows_header())
		{
			settings_item->set_shows_header(false);
		}

		for (long column = 0; column <= k_last_visible_button_of_control; column++)
		{
			update_button_text(item, setting, column);
		}

		c_bitmap_widget *bitmap = item->try_and_get_nth_bitmap_widget(1);

		if (item->has_focus(_user_interface_focus_controller))
		{
			if (bitmap != NULL)
			{
				set_bitmap_widgets_visible(item, false, 0);
				bitmap->set_visible(true);
				bitmap->set_current_sprite_frame(1);
			}

			show_indicators(item, m_displayed_column);
		}
		else
		{
			if (bitmap != NULL)
			{
				bitmap->set_current_sprite_frame(0);
			}

			set_bitmap_widgets_visible(item, true, 0);
			set_bitmap_widgets_visible(item, false, 2);
		}
	}
}

void c_advanced_keyboard_settings_edit_list::setting_selected(s_event_record *const &event, long const &datum_index)
{
	short index = (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	c_user_interface_widget *item = get_list_item_widget_from_item_data_index(datum_index);

	if (m_binding_state != _keyboard_binding_state_waiting)
	{
		if (setting_is_header(index))
		{
			long new_setting = index;

			if (event->type == _event_type_tab_up)
			{
				new_setting--;
			}
			else if (event->type == _event_type_tab_down)
			{
				new_setting++;
			}

			if (new_setting != index && VALID_INDEX(new_setting, k_number_of_advanced_keyboard_settings))
			{
				restore_focused_list_item_by_absolute_index((short)new_setting);
			}
		}
		else
		{
			match_assert(THIS_FILE, 463, item);

			if (event->type == _event_type_mouse_click && item->has_focus(_user_interface_focus_controller))
			{
				select_column_at_cursor(item, true);
			}

			if (event->type == _event_type_button_press && event->component == _controller_component_button_back)
			{
				m_binding_state = _keyboard_binding_state_waiting;
			}

			if (m_binding_state == _keyboard_binding_state_waiting)
			{
				show_indicators(item, m_column);
			}
		}
	}
}

void c_advanced_keyboard_settings_edit_list::show_indicators(c_user_interface_widget *item, long column)
{
	long first_indicator = m_binding_state == _keyboard_binding_state_waiting ? 2 : 0;

	for (long i = 0; i < 2; i++)
	{
		c_bitmap_widget *indicator = get_indicator(item, first_indicator + i, column);
		match_assert(THIS_FILE, 498, indicator);
		indicator->set_visible(true);
	}
}

bool c_advanced_keyboard_settings_edit_list::setting_is_header(long setting)
{
	return setting == _advanced_keyboard_setting_movement_header ||
		setting == _advanced_keyboard_setting_combat_header ||
		setting == _advanced_keyboard_setting_actions_header ||
		setting == _advanced_keyboard_setting_vehicle_header;
}

c_text_widget *c_advanced_keyboard_settings_edit_list::get_button_text_widget(c_user_interface_widget *item, long column)
{
	match_assert(THIS_FILE, 513, item);
	return item->try_and_get_nth_text_widget(column + 1);
}

void c_advanced_keyboard_settings_edit_list::update_from_profile(long unused)
{
	s_player_profile *profile = user_interface_get_edit_player_profile();
	match_assert(THIS_FILE, 586, profile);

	if (profile->controller_settings.keyboard_preset != k_keyboard_preset_custom)
	{
		input_abstraction_get_default_preferences(
			&m_preferences,
			profile->controller_settings.joystick_preset,
			profile->controller_settings.button_preset,
			profile->controller_settings.keyboard_preset,
			false);
	}
	else
	{
		input_abstraction_controller_settings_to_preferences(&m_preferences, &profile->controller_settings);
	}

	for (long i = 0; i < k_number_of_advanced_keyboard_settings_list_items; i++)
	{
		for (long column = 0; column <= k_last_visible_button_of_control; column++)
		{
			update_button_text(&m_list_items[i], i, column);
		}
	}
}

void c_advanced_keyboard_settings_edit_list::update_button_text(c_user_interface_widget *item, long setting, long column)
{
	c_static_wchar_string<512> string;
	c_text_widget *text_widget = get_button_text_widget(item, column);
	match_assert(THIS_FILE, 672, text_widget && "Not enough items for the number of actions listed");

	char button = (char)get_control_for_setting(setting);
	match_assert(THIS_FILE, 675, button == NONE || (button >= 0 && button < _countof(m_preferences.game_controls_to_hardware)));

	long button_index = keyboard_settings_find_button(column, button, &m_preferences, false);

	if (button != NONE && m_preferences.game_controls_to_hardware[button].button_count > column && button_index != NONE)
	{
		text_widget->set_string_from_string_id(_string_id_keyboard_settings_hold_button);
		keyboard_settings_get_button_string(button, &string, text_widget->get_text()->get_string(), (char)button_index, &m_preferences);
	}
	else
	{
		string.set(L"");
	}

	if (column == m_column && item->has_focus(_user_interface_focus_controller) && m_binding_state == _keyboard_binding_state_waiting)
	{
		string.append(L" - > ");
	}

	text_widget->get_text()->set_string(string.get_string());
	text_widget->set_visible(true);
}

string_id c_advanced_keyboard_settings_edit_list::get_setting_string_id(long setting)
{
	string_id string;

	switch (setting)
	{
	case _advanced_keyboard_setting_movement_header:
		string = _string_id_keyboard_settings_movement_header;
		break;
	case _advanced_keyboard_setting_combat_header:
		string = _string_id_keyboard_settings_combat_header;
		break;
	case _advanced_keyboard_setting_vehicle_header:
		string = _string_id_keyboard_settings_vehicle_header;
		break;
	case _advanced_keyboard_setting_actions_header:
		string = _string_id_keyboard_settings_actions_header;
		break;
	case _advanced_keyboard_setting_strafe_left:
		string = _string_id_keyboard_settings_strafe_left;
		break;
	case _advanced_keyboard_setting_strafe_right:
		string = _string_id_keyboard_settings_strafe_right;
		break;
	case _advanced_keyboard_setting_move_forward:
		string = _string_id_keyboard_settings_move_forward;
		break;
	case _advanced_keyboard_setting_move_back:
		string = _string_id_keyboard_settings_move_back;
		break;
	case _advanced_keyboard_setting_jump:
		string = _string_id_keyboard_settings_jump;
		break;
	case _advanced_keyboard_setting_crouch:
		string = _string_id_keyboard_settings_crouch;
		break;
	case _advanced_keyboard_setting_look_up:
		string = _string_id_keyboard_settings_look_up;
		break;
	case _advanced_keyboard_setting_look_down:
		string = _string_id_keyboard_settings_look_down;
		break;
	case _advanced_keyboard_setting_look_left:
		string = _string_id_keyboard_settings_look_left;
		break;
	case _advanced_keyboard_setting_look_right:
		string = _string_id_keyboard_settings_look_right;
		break;
	case _advanced_keyboard_setting_fire:
		string = _string_id_keyboard_settings_fire;
		break;
	case _advanced_keyboard_setting_throw_grenade:
		string = _string_id_keyboard_settings_throw_grenade;
		break;
	case _advanced_keyboard_setting_switch_grenade:
		string = _string_id_keyboard_settings_switch_grenade;
		break;
	case _advanced_keyboard_setting_switch_weapon:
		string = _string_id_keyboard_settings_switch_weapon;
		break;
	case _advanced_keyboard_setting_melee_attack:
		string = _string_id_keyboard_settings_melee_attack;
		break;
	case _advanced_keyboard_setting_pickup_weapon:
		string = _string_id_keyboard_settings_pickup_weapon;
		break;
	case _advanced_keyboard_setting_dual_left_weapon:
		string = _string_id_keyboard_settings_dual_left_weapon;
		break;
	case _advanced_keyboard_setting_dual_pickup:
		string = _string_id_keyboard_settings_dual_pickup;
		break;
	case _advanced_keyboard_setting_exchange_weapon:
		string = _string_id_keyboard_settings_exchange_weapon;
		break;
	case _advanced_keyboard_setting_drop_weapon:
		string = _string_id_keyboard_settings_drop_weapon;
		break;
	case _advanced_keyboard_setting_reload:
		string = _string_id_keyboard_settings_reload;
		break;
	case _advanced_keyboard_setting_enter_vehicle:
		string = _string_id_keyboard_settings_enter_vehicle;
		break;
	case _advanced_keyboard_setting_exit_vehicle:
		string = _string_id_keyboard_settings_exit_vehicle;
		break;
	case _advanced_keyboard_setting_brake:
		string = _string_id_keyboard_settings_brake;
		break;
	case _advanced_keyboard_setting_emergency_brake:
		string = _string_id_keyboard_settings_emergency_brake;
		break;
	case _advanced_keyboard_setting_banshee_roll:
		string = _string_id_keyboard_settings_banshee_roll;
		break;
	case _advanced_keyboard_setting_vehicle_primary:
		string = _string_id_keyboard_settings_vehicle_primary;
		break;
	case _advanced_keyboard_setting_vehicle_secondary:
		string = _string_id_keyboard_settings_vehicle_secondary;
		break;
	case _advanced_keyboard_setting_flip_vehicle:
		string = _string_id_keyboard_settings_flip_vehicle;
		break;
	case _advanced_keyboard_setting_ghost_boost:
		string = _string_id_keyboard_settings_ghost_boost;
		break;
	case _advanced_keyboard_setting_using_device:
		string = _string_id_keyboard_settings_using_device;
		break;
	case _advanced_keyboard_setting_flashlight:
		string = _string_id_keyboard_settings_flashlight;
		break;
	case _advanced_keyboard_setting_zoom:
		string = _string_id_keyboard_settings_zoom;
		break;
	case _advanced_keyboard_setting_zoom_in:
		string = _string_id_keyboard_settings_zoom_in;
		break;
	case _advanced_keyboard_setting_zoom_out:
		string = _string_id_keyboard_settings_zoom_out;
		break;
	case _advanced_keyboard_setting_global_chat:
		string = _string_id_keyboard_settings_global_chat;
		break;
	case _advanced_keyboard_setting_team_chat:
		string = _string_id_keyboard_settings_team_chat;
		break;
	case _advanced_keyboard_setting_multiplayer_scoreboard:
		string = _string_id_keyboard_settings_multiplayer_scoreboard;
		break;
	case _advanced_keyboard_setting_push_to_talk:
		string = _string_id_keyboard_settings_push_to_talk;
		break;
	default:
		string = _string_id_invalid;
		break;
	}

	return string;
}

long c_advanced_keyboard_settings_edit_list::get_control_for_setting(long setting)
{
	if (setting_is_header(setting))
	{
		return NONE;
	}

	char control;

	switch (setting)
	{
	case _advanced_keyboard_setting_strafe_left:
		control = _extended_button_strafe_left;
		break;
	case _advanced_keyboard_setting_strafe_right:
		control = _extended_button_strafe_right;
		break;
	case _advanced_keyboard_setting_move_forward:
		control = _extended_button_move_forward;
		break;
	case _advanced_keyboard_setting_move_back:
		control = _extended_button_move_backward;
		break;
	case _advanced_keyboard_setting_jump:
		control = _button_jump;
		break;
	case _advanced_keyboard_setting_crouch:
		control = _button_crouch;
		break;
	case _advanced_keyboard_setting_look_up:
		control = _extended_button_mouse_pitch_forward;
		break;
	case _advanced_keyboard_setting_look_down:
		control = _extended_button_mouse_pitch_backward;
		break;
	case _advanced_keyboard_setting_look_left:
		control = _extended_button_mouse_yaw_left;
		break;
	case _advanced_keyboard_setting_look_right:
		control = _extended_button_mouse_yaw_right;
		break;
	case _advanced_keyboard_setting_fire:
		control = _button_fire;
		break;
	case _advanced_keyboard_setting_throw_grenade:
		control = _button_throw_grenade;
		break;
	case _advanced_keyboard_setting_switch_grenade:
		control = _button_switch_grenade;
		break;
	case _advanced_keyboard_setting_switch_weapon:
		control = _button_switch_weapon;
		break;
	case _advanced_keyboard_setting_melee_attack:
		control = _button_melee_attack;
		break;
	case _advanced_keyboard_setting_pickup_weapon:
		control = _button_pick_up_primary_weapon;
		break;
	case _advanced_keyboard_setting_reload:
		control = _button_reload;
		break;
	case _advanced_keyboard_setting_dual_left_weapon:
		control = _button_dual_wield_secondary_fire;
		break;
	case _advanced_keyboard_setting_dual_pickup:
		control = _button_pick_up_secondary_weapon;
		break;
	case _advanced_keyboard_setting_exchange_weapon:
		control = _button_trade_weapon;
		break;
	case _advanced_keyboard_setting_drop_weapon:
		control = _button_put_away_or_drop_secondary_weapon;
		break;
	case _advanced_keyboard_setting_enter_vehicle:
		control = _button_enter_vehicle;
		break;
	case _advanced_keyboard_setting_exit_vehicle:
		control = _button_exit_vehicle;
		break;
	case _advanced_keyboard_setting_brake:
		control = _button_brake;
		break;
	case _advanced_keyboard_setting_emergency_brake:
		control = _button_e_brake;
		break;
	case _advanced_keyboard_setting_banshee_roll:
		control = _button_trick;
		break;
	case _advanced_keyboard_setting_vehicle_primary:
		control = _button_vehicle_primary_fire;
		break;
	case _advanced_keyboard_setting_vehicle_secondary:
		control = _button_vehicle_secondary_fire;
		break;
	case _advanced_keyboard_setting_flip_vehicle:
		control = _button_flip_vehicle;
		break;
	case _advanced_keyboard_setting_ghost_boost:
		control = _button_speed_boost;
		break;
	case _advanced_keyboard_setting_using_device:
		control = _button_touch_device;
		break;
	case _advanced_keyboard_setting_flashlight:
		control = _button_flashlight;
		break;
	case _advanced_keyboard_setting_zoom:
		control = _button_scope_zoom;
		break;
	case _advanced_keyboard_setting_zoom_in:
		control = _button_scope_zoom_in;
		break;
	case _advanced_keyboard_setting_zoom_out:
		control = _button_scope_zoom_out;
		break;
	case _advanced_keyboard_setting_global_chat:
		control = _button_text_chat_toggle;
		break;
	case _advanced_keyboard_setting_team_chat:
		control = _button_text_chat_team;
		break;
	case _advanced_keyboard_setting_multiplayer_scoreboard:
		control = _button_back;
		break;
	case _advanced_keyboard_setting_push_to_talk:
		control = _button_team_voice;
		break;
	default:
		control = NUMBER_OF_EXTENDED_CONTROL_BUTTONS;
		break;
	}

	return control;
}

void c_advanced_keyboard_settings_edit_list::add_linked_controls()
{
	long count = 1;

	switch (m_new_button_controls[0])
	{
	case _button_pick_up_secondary_weapon:
		m_new_button_controls[1] = _button_pick_up_secondary_multiplayer_weapon;
		count = 2;
		break;
	case _button_pick_up_primary_weapon:
		m_new_button_controls[1] = _button_pick_up_primary_multiplayer_weapon;
		count = 2;
		break;
	case _button_enter_vehicle:
		m_new_button_controls[1] = _button_board_vehicle;
		count = 2;
		break;
	case _button_vehicle_secondary_fire:
		m_new_button_controls[1] = _button_banshee_bomb;
		count = 2;
		break;
	case _button_fire:
		m_new_button_controls[1] = _button_dual_wield_primary_fire;
		count = 2;
		break;
	}

	for (long i = count; i < k_maximum_controls_per_setting; i++)
	{
		m_new_button_controls[i] = NONE;
	}
}

void c_advanced_keyboard_settings_edit_list::bind_new_button()
{
	long i = 0;
	long msec_held = m_new_button_msec_held > k_new_button_hold_milliseconds ? k_new_button_hold_milliseconds : 0;

	for (; i < k_maximum_controls_per_setting && m_new_button_controls[i] != NONE; i++)
	{
		long button_index = keyboard_settings_find_button(m_column, (char)m_new_button_controls[i], &m_preferences, false);

		if (button_index > m_preferences.game_controls_to_hardware[m_new_button_controls[i]].button_count - 1)
		{
			while (button_index > m_preferences.game_controls_to_hardware[m_new_button_controls[i]].button_count - 1)
			{
				m_preferences.game_controls_to_hardware[m_new_button_controls[i]].add_button(m_new_device, m_new_button, msec_held, false);
			}
		}
		else if (button_index == NONE)
		{
			m_preferences.game_controls_to_hardware[m_new_button_controls[i]].add_button(m_new_device, m_new_button, msec_held, false);
		}
		else
		{
			m_preferences.game_controls_to_hardware[m_new_button_controls[i]].buttons[button_index].device = m_new_device;
			m_preferences.game_controls_to_hardware[m_new_button_controls[i]].buttons[button_index].button = m_new_button;
			m_preferences.game_controls_to_hardware[m_new_button_controls[i]].buttons[button_index].msec_held = msec_held;
		}
	}
}

void c_advanced_keyboard_settings_edit_list::set_bitmap_widgets_visible(c_user_interface_widget *item, bool visible, long first_index)
{
	c_bitmap_widget *widget;

	for (long i = first_index; (widget = item->try_and_get_nth_bitmap_widget(i)) != NULL; i++)
	{
		widget->set_visible(visible);
	}
}

void c_advanced_keyboard_settings_edit_list::set_text_widgets_visible(c_user_interface_widget *item, bool visible, long first_index)
{
	c_text_widget *widget;

	for (long i = first_index; (widget = item->try_and_get_nth_text_widget(i)) != NULL; i++)
	{
		widget->set_visible(visible);
	}
}

long c_advanced_keyboard_settings_edit_list::get_focused_setting()
{
	long setting = get_focused_item_index();

	if (setting != NONE)
	{
		setting = DATUM_INDEX_TO_ABSOLUTE_INDEX(setting);
	}

	return setting;
}

void c_advanced_keyboard_settings_edit_list::skip_headers(long setting, long direction)
{
	if (setting == NONE)
	{
		skip_headers(0, 1);
	}

	while (setting_is_header(setting) && setting != NONE)
	{
		advance_list((char)direction);
		long previous_setting = setting;
		setting = get_focused_setting();

		if (previous_setting == setting)
		{
			direction = -direction;
			advance_list((char)direction);
			setting = get_focused_setting();
		}
	}
}

bool c_advanced_keyboard_settings_edit_list::required_controls_have_buttons()
{
	bool result = false;

	if (m_preferences.game_controls_to_hardware[_button_trick].button_count > 0 &&
		m_preferences.game_controls_to_hardware[_button_brake].button_count > 0 &&
		m_preferences.game_controls_to_hardware[_button_switch_grenade].button_count > 0 &&
		m_preferences.game_controls_to_hardware[_button_switch_weapon].button_count > 0 &&
		m_preferences.game_controls_to_hardware[_button_melee_attack].button_count > 0 &&
		m_preferences.game_controls_to_hardware[_button_throw_grenade].button_count > 0 &&
		m_preferences.game_controls_to_hardware[_button_speed_boost].button_count > 0 &&
		m_preferences.game_controls_to_hardware[_button_e_brake].button_count > 0 &&
		m_preferences.game_controls_to_hardware[_button_fire].button_count > 0 &&
		m_preferences.game_controls_to_hardware[_button_back].button_count > 0 &&
		m_preferences.game_controls_to_hardware[_button_scope_zoom].button_count > 0 &&
		m_preferences.game_controls_to_hardware[_button_cancel].button_count > 0 &&
		m_preferences.game_controls_to_hardware[_button_vehicle_primary_fire].button_count > 0 &&
		m_preferences.game_controls_to_hardware[_button_vehicle_secondary_fire].button_count > 0)
	{
		result = true;
	}

	return result;
}

bool c_advanced_keyboard_settings_edit_list::select_column_at_cursor(c_user_interface_widget *item, bool start_binding)
{
	point2d cursor;
	user_interface_get_cursor_position(&cursor);
	bool selected = false;

	for (long column = 0; column <= k_last_visible_button_of_control; column++)
	{
		c_text_widget *text_widget = get_button_text_widget(item, column);

		if (text_widget != NULL && text_widget->point_in_mouse_region(&cursor))
		{
			if (start_binding && column == m_column)
			{
				m_binding_state = _keyboard_binding_state_waiting;
			}

			m_column = column;
			m_displayed_column = column;
			selected = true;
			break;
		}
	}

	return selected;
}

void c_advanced_keyboard_settings_edit_list::pre_initialize()
{
	/* c_list_widget::pre_initialize would step through the items with the size of their base class */
	long list_item_count = get_list_item_array_count();
	short controller_mask = get_controller_mask();

	for (long i = 0; i < list_item_count; i++)
	{
		m_list_items[i].set_driving_controllers_recursive(controller_mask);
		insert_item(&m_list_items[i]);
	}
}

void c_advanced_keyboard_settings_edit_list::update()
{
	if (m_binding_state == _keyboard_binding_state_none && m_displayed_column > m_column)
	{
		unsigned long current_time = user_interface_milliseconds();

		if (current_time - m_column_change_time > k_column_change_milliseconds)
		{
			m_displayed_column--;
			m_column_change_time = current_time;
		}
	}

	m_new_button_msec_held = user_interface_milliseconds() - m_new_button_start_time;

	if (m_binding_state == _keyboard_binding_state_waiting)
	{
		bool released = false;

		if (m_new_device == _input_device_keyboard)
		{
			released = input_key_frames_down((short)m_new_button) <= 0;
		}

		if (m_new_device == _input_device_mouse)
		{
			released = input_mouse_button_ticks_down((short)m_new_button) <= 0;
		}

		if (released)
		{
			bind_new_button();

			if (input_key_frames_down((short)m_new_button) <= 0)
			{
				m_modified = true;
				stop_binding();
			}
		}
	}

	c_list_widget::update();
}

bool c_advanced_keyboard_settings_edit_list::key_can_be_bound(long key_code)
{
	bool result = true;

	switch (key_code)
	{
	case VK_CLEAR:
	case VK_PAUSE:
	case VK_CAPITAL:
	case VK_KANA:
	case VK_KANJI:
	case VK_ESCAPE:
	case VK_CONVERT:
	case VK_NONCONVERT:
	case VK_END:
	case VK_HOME:
	case VK_LWIN:
	case VK_RWIN:
	case VK_NUMLOCK:
	case VK_PROCESSKEY:
	case VK_OEM_ATTN:
	case VK_OEM_FINISH:
	case VK_OEM_COPY:
	case VK_OEM_AUTO:
	case VK_OEM_ENLW:
	case VK_OEM_BACKTAB:
	case VK_ATTN:
	case VK_CRSEL:
	case VK_EXSEL:
	case VK_EREOF:
	case VK_PLAY:
	case VK_ZOOM:
	case VK_NONAME:
	case VK_PA1:
		result = false;
		break;
	}

	return result;
}

long c_advanced_keyboard_settings_edit_list::get_control_group(long control)
{
	long group = k_control_group_other;
	struct
	{
		long control;
		byte group;
	} const control_groups[] =
	{
		{ _button_fire, 1 },
		{ _extended_button_mouse_pitch_backward, 1 },
		{ _extended_button_mouse_pitch_forward, 1 },
		{ _extended_button_mouse_yaw_right, 1 },
		{ _extended_button_mouse_yaw_left, 1 },
		{ _extended_button_move_forward, 1 },
		{ _extended_button_move_backward, 1 },
		{ _extended_button_strafe_left, 1 },
		{ _extended_button_strafe_right, 1 },
		{ _button_jump, 1 },
		{ _button_crouch, 1 },
		{ _button_dual_wield_secondary_fire, 2 },
		{ _button_throw_grenade, 2 },
		{ _button_pick_up_primary_weapon, 2 },
		{ _button_switch_weapon, 2 },
		{ _button_touch_device, 2 },
		{ _button_flashlight, 2 }
	};

	for (long i = 0; i < NUMBEROF(control_groups); i++)
	{
		if (control_groups[i].control == control)
		{
			group = control_groups[i].group;
			break;
		}
	}

	return group;
}

bool c_advanced_keyboard_settings_edit_list::controls_can_share_button(long control, long other_control)
{
	bool result = false;

	switch (control)
	{
	case _button_jump:
		result = other_control == _button_trick;

		if (!result)
		{
			result = other_control == _button_brake;
		}
		break;
	case _button_trick:
	case _button_brake:
		result = other_control == _button_jump;
		break;
	case _button_fire:
		result = other_control == _button_vehicle_primary_fire;
		break;
	case _button_vehicle_primary_fire:
		result = other_control == _button_fire;
		break;
	}

	if (!result)
	{
		result = other_control == _button_accept;
	}

	if (!result)
	{
		result = other_control == control;
	}

	return result;
}

bool c_advanced_keyboard_settings_edit_list::event_cancels_binding(s_event_record *event)
{
	bool result = false;

	if (event->type == _event_type_character)
	{
		result = event->component == VK_ESCAPE;
	}

	if (event->type == _event_type_button_press)
	{
		result |= (event->component == _controller_component_button_back) | (event->component == _controller_component_button_b);
	}

	return result;
}

bool c_advanced_keyboard_settings_edit_list::remove_new_mouse_button_from_hidden_buttons()
{
	bool removed = false;
	long controls[k_maximum_found_controls] = {0};
	long mouse_control_count;

	keyboard_settings_find_controls(m_new_button, _input_device_mouse, &m_preferences, controls, k_maximum_found_controls);

	for (mouse_control_count = 0; controls[mouse_control_count] != NONE && mouse_control_count < k_maximum_found_controls; mouse_control_count++)
	{
	}

	keyboard_settings_find_controls(m_new_button, _input_device_keyboard, &m_preferences, &controls[mouse_control_count], k_maximum_found_controls - mouse_control_count);

	for (long i = 0; controls[i] != NONE && i < k_maximum_found_controls; i++)
	{
		for (long column = k_last_visible_button_of_control + 1; column < MAX_BUTTONS_PER_CONTROL; column++)
		{
			long button_index = keyboard_settings_find_button(column, (char)controls[i], &m_preferences, false);

			if (button_index != NONE)
			{
				m_preferences.game_controls_to_hardware[controls[i]].remove_button(button_index);
				removed = true;
			}
		}
	}

	return removed;
}

bool c_advanced_keyboard_settings_edit_list::handle_delete_event(s_event_record *event)
{
	bool can_delete = (m_binding_state == _keyboard_binding_state_none) & (m_column == k_last_visible_button_of_control);
	can_delete &= event->type == _event_type_character && event->component == VK_DELETE ||
		event->type == _event_type_button_press && event->component == _controller_component_button_x;

	if (!can_delete)
	{
		return false;
	}

	char control = (char)get_control_for_setting(DATUM_INDEX_TO_ABSOLUTE_INDEX(get_focused_item_index()));
	long button_index = keyboard_settings_find_button(k_last_visible_button_of_control, control, &m_preferences, false);

	if (button_index == NONE)
	{
		return false;
	}

	return m_preferences.game_controls_to_hardware[control].remove_button(button_index);
}

bool c_advanced_keyboard_settings_edit_list::button_can_be_bound(long button, long control, long device)
{
	bool result = true;
	long group = get_control_group(control);
	long controls[k_maximum_conflicting_controls];

	keyboard_settings_find_controls(button, device, &m_preferences, controls, k_maximum_conflicting_controls);

	for (long i = 0; i < k_maximum_conflicting_controls; i++)
	{
		long other_control = controls[i];
		long other_group = get_control_group(other_control);

		if ((other_group <= k_control_group_exclusive || group <= k_control_group_exclusive) && other_control != NONE)
		{
			bool can_share = controls_can_share_button(control, other_control);

			/* the second half can never be true; its mask only keeps the test that the game has */
			if (!can_share || (other_group == k_control_group_exclusive && !((long)can_share & 0xFFFF)))
			{
				result = false;
			}
		}
	}

	if (!result)
	{
		/* a button that the screen does not show may be bound again */
		for (long column = k_last_visible_button_of_control + 1; column < MAX_BUTTONS_PER_CONTROL; column++)
		{
			long button_index = keyboard_settings_find_button(column, (char)controls[0], &m_preferences, false);

			if (button_index != NONE && m_preferences.game_controls_to_hardware[controls[0]].buttons[button_index].button == button)
			{
				result = true;
				break;
			}
		}

		if (!result)
		{
			stop_binding();
			display_error_dialog_ok(_user_interface_channel_game_error, _ui_error_double_mapping_actions, _console_window, NONE, NULL, NULL);
		}
	}

	return result;
}

void c_advanced_keyboard_settings_edit_list::stop_binding()
{
	m_binding_state = _keyboard_binding_state_none;
	m_new_button_start_time = 0;
	m_new_device = k_no_new_device;

	for (long i = 0; i < k_maximum_controls_per_setting; i++)
	{
		m_new_button_controls[i] = NONE;
	}
}

bool c_advanced_keyboard_settings_edit_list_item::is_header()
{
	return ((c_advanced_keyboard_settings_edit_list *)get_parent())->setting_is_header(DATUM_INDEX_TO_ABSOLUTE_INDEX(get_data_index()));
}

void c_advanced_keyboard_settings_edit_list_item::set_focus(bool focused)
{
	c_list_item_widget::set_focus(_user_interface_focus_controller, focused);
}

void c_advanced_keyboard_settings_edit_list_item::received_focus(e_user_interface_focus focus)
{
	c_list_item_widget::received_focus(focus);
}

bool c_advanced_keyboard_settings_edit_list_item::handle_event(s_event_record *event)
{
	if (is_header())
	{
		return true;
	}

	if (get_parent()->get_type() == _widget_type_list)
	{
		bool selected = event->type == _event_type_button_press &&
			(event->component == _controller_component_button_a || event->component == _controller_component_button_start);
		bool clicked = event->type == _event_type_mouse_click;

		if (selected || clicked && has_focus(_user_interface_focus_controller))
		{
			m_selected_signal.send(event);
			user_interface_play_sound(_user_interface_sound_effect_selection);
			get_parent()->handle_event(event);
			return true;
		}
		else if (clicked && !has_focus(_user_interface_focus_controller))
		{
			match_assert(THIS_FILE, 1259, get_parent_screen());

			if (get_parent_screen()->get_focused_child() != NULL)
			{
				c_user_interface_widget *focused_child = get_parent_screen()->get_focused_child();
				focused_child->set_focus(_user_interface_focus_controller, false);
			}

			m_clicked = true;
			get_parent()->handle_event(event);
			m_clicked = false;
			set_focus(true);
			return true;
		}
	}

	return c_user_interface_widget::handle_event(event);
}

void c_screen_advanced_keyboard_settings_menu::update()
{
	g_waiting_for_key_to_bind = m_list.get_binding_state() == _keyboard_binding_state_waiting;
	c_screen_with_menu::update();
}
