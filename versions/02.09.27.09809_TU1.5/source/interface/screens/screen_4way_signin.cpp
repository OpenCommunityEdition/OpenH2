/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "input/controllers.h"
#include "input/input.h"
#include "input/input_xbox.h"
#include "interface/screens/screen_4way_signin.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_network_squad_browser.h"
#include "interface/screens/screen_press_start_introduction.h"
#include "interface/screens/screen_xbox_live_main_menu.h"
#include "interface/user_interface.h"
#include "interface/user_interface_automation.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_controller_sign_in.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_model_block.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_online.h"
#include "interface/user_interface_player_widget.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_window.h"
#include "main/console.h"
#include "main/game_preferences.h"
#include "math/integer_math.h"
#include "networking/online/online_account_xbox.h"
#include "saved_games/player_profile.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\interface\\screens\\screen_4way_signin.cpp"

/* ---------- prototypes */

static bool decline_game_invite_callback(e_controller_index controller_index);

/* ---------- code */

c_screen_4way_signin *c_screen_4way_signin::allocate(c_screen_widget_setup_parameters *parameters)
{
	c_screen_4way_signin *screen = UI_NEW(THIS_FILE, 31)
		c_screen_4way_signin(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 32, screen != NULL);
	screen->set_allocated(true);
	return screen;
}

c_screen_widget *c_screen_4way_signin::load_for_splitscreen(c_screen_widget_setup_parameters *parameters)
{
	c_screen_4way_signin *screen = allocate(parameters);
	screen->set_multiplayer_mode(_multiplayer_mode_splitscreen);
	user_interface_advance_to_screen(screen, parameters);
	return screen;
}

c_screen_widget *c_screen_4way_signin::load_for_system_link(c_screen_widget_setup_parameters *parameters)
{
	c_screen_4way_signin *screen = allocate(parameters);
	screen->set_multiplayer_mode(_multiplayer_mode_system_link);
	user_interface_advance_to_screen(screen, parameters);
	return screen;
}

c_screen_widget *c_screen_4way_signin::load_for_xbox_live(c_screen_widget_setup_parameters *parameters)
{
	c_screen_4way_signin *screen = allocate(parameters);
	screen->set_multiplayer_mode(_multiplayer_mode_xbox_live);
	user_interface_advance_to_screen(screen, parameters);
	return screen;
}

c_screen_widget *c_screen_4way_signin::load_for_game_invite(c_screen_widget_setup_parameters *parameters)
{
	c_screen_4way_signin *screen = allocate(parameters);
	screen->set_multiplayer_mode(_multiplayer_mode_game_invite);
	user_interface_advance_to_screen(screen, parameters);
	return screen;
}

c_screen_widget *c_screen_4way_signin::load_for_coop(c_screen_widget_setup_parameters *parameters)
{
	c_screen_4way_signin *screen = allocate(parameters);
	screen->set_multiplayer_mode(_multiplayer_mode_coop);
	user_interface_advance_to_screen(screen, parameters);
	return screen;
}

c_screen_4way_signin::c_screen_4way_signin(
	e_user_interface_channel channel,
	e_window_index window_index,
	short controller_mask) :
	c_screen_widget(_screen_4way_signin, channel, window_index, controller_mask),
	m_multiplayer_mode(_multiplayer_mode_splitscreen)
{
}

void c_screen_4way_signin::initialize(c_screen_widget_setup_parameters *parameters)
{
	long tag_index = user_interface_locate_tag(m_id);
	s_screen_layout_map layout_map =
	{
		NULL,
		1,
		{
			{ 0, NULL, NULL, 0 }
		}
	};

	setup_from_tag(tag_index, &layout_map);
	c_user_interface_widget::initialize();
	user_interface_clear_playlist();
}

void c_screen_4way_signin::update()
{
	set_driving_controllers_recursive(NONE);

	c_player_widget_representation player_widgets[k_number_of_controllers];

	for (e_controller_index controller = user_interface_controller_get_next_controller(k_no_controller);
		controller != k_no_controller;
		controller = user_interface_controller_get_next_controller(controller))
	{
		bool attached = user_interface_controller_connected(controller);
		bool profile_valid = attached && user_interface_controller_is_player_profile_valid(controller);
		bool live_account_signed_in = profile_valid && user_interface_controller_xbox_live_account_signed_in(controller);
		s_player_appearance *player_appearance = NULL;

		if (profile_valid)
		{
			s_player_profile profile;
			long profile_index;

			user_interface_controller_get_player_profile(controller, &profile, &profile_index);
			player_appearance = &profile.appearance;
			player_widgets[controller].set_player_appearance(&profile.appearance);
			player_widgets[controller].set_player_name(profile.name);
		}

		short status_text_index;
		short signed_in_text_index;
		short press_a_index;
		short profile_name_index;
		short controller_signed_in_bitmap_index;
		short gamertag_index;
		short chief_index;
		short dervish_model_index;
		short live_index;
		short gamepad_type_bitmap_index;

		switch (controller)
		{
		case _controller0:
			signed_in_text_index = 2;
			status_text_index = 22;
			press_a_index = 3;
			profile_name_index = 10;
			live_index = 11;
			gamertag_index = 12;
			chief_index = 0;
			dervish_model_index = 4;
			controller_signed_in_bitmap_index = 3;
			gamepad_type_bitmap_index = 7;
			break;
		case _controller1:
			signed_in_text_index = 4;
			status_text_index = 23;
			press_a_index = 5;
			profile_name_index = 13;
			live_index = 14;
			gamertag_index = 15;
			chief_index = 1;
			dervish_model_index = 5;
			controller_signed_in_bitmap_index = 4;
			gamepad_type_bitmap_index = 8;
			break;
		case _controller2:
			signed_in_text_index = 6;
			status_text_index = 24;
			press_a_index = 7;
			profile_name_index = 16;
			live_index = 17;
			gamertag_index = 18;
			chief_index = 2;
			dervish_model_index = 6;
			controller_signed_in_bitmap_index = 5;
			gamepad_type_bitmap_index = 9;
			break;
		case _controller3:
			signed_in_text_index = 8;
			status_text_index = 25;
			press_a_index = 9;
			profile_name_index = 19;
			live_index = 20;
			gamertag_index = 21;
			chief_index = 3;
			dervish_model_index = 7;
			controller_signed_in_bitmap_index = 6;
			gamepad_type_bitmap_index = 10;
			break;
		default:
			match_unreachable(THIS_FILE, 222);
		}

		set_nth_widget_of_type_visible(_widget_type_text, signed_in_text_index, profile_valid);

		c_text_widget *label_widget = static_cast<c_text_widget *>(
			try_and_get_nth_widget_of_type(_widget_type_text, status_text_index, false));
		if (label_widget != NULL)
		{
			if (attached)
			{
				if (profile_valid)
				{
					label_widget->set_visible(false);
				}
				else
				{
					label_widget->set_visible(true);
					label_widget->set_string_from_string_id(_string_id_press_a_to_join);
				}
			}
			else
			{
				label_widget->set_visible(true);
				label_widget->set_string_from_string_id(_string_id_insert_controller);
			}
		}

		label_widget = static_cast<c_text_widget *>(
			try_and_get_nth_widget_of_type(_widget_type_text, press_a_index, false));
		if (label_widget != NULL)
		{
			if (profile_valid)
			{
				label_widget->set_visible(true);
				label_widget->set_string_from_string_id(_string_id_press_a_to_continue);
			}
			else
			{
				label_widget->set_visible(false);
			}
		}

		set_nth_widget_of_type_visible(_widget_type_text, profile_name_index, profile_valid);
		set_nth_widget_of_type_visible(_widget_type_text, live_index, live_account_signed_in);
		set_nth_widget_of_type_visible(_widget_type_text, gamertag_index, live_account_signed_in);

		if (c_model_widget *chief_model = static_cast<c_model_widget *>(
			try_and_get_nth_widget_of_type(_widget_type_model, chief_index, false)))
		{
			chief_model->set_appearance(player_appearance, _player_character_type_masterchief);
		}

		if (c_model_widget *dervish_model = static_cast<c_model_widget *>(
			try_and_get_nth_widget_of_type(_widget_type_model, dervish_model_index, false)))
		{
			dervish_model->set_appearance(player_appearance, _player_character_type_dervish);
		}

		c_bitmap_widget *controller_bitmap = static_cast<c_bitmap_widget *>(
			try_and_get_nth_widget_of_type(_widget_type_bitmap, controller_signed_in_bitmap_index, false));
		if (controller_bitmap != NULL)
		{
			controller_bitmap->set_visible(profile_valid);
		}

		controller_bitmap = static_cast<c_bitmap_widget *>(
			try_and_get_nth_widget_of_type(_widget_type_bitmap, gamepad_type_bitmap_index, false));
		if (controller_bitmap != NULL)
		{
			controller_bitmap->set_visible(!profile_valid);

			if (!profile_valid)
			{
				short sprite_frame;
				switch (input_get_gamepad_type(controller))
				{
				case _gamepad_type_unknown:
				case _gamepad_type_duke:
					sprite_frame = attached ? 2 : 0;
					break;
				case _gamepad_type_s:
					sprite_frame = attached ? 1 : 0;
					break;
				default:
					match_unreachable(THIS_FILE, 313);
				}

				controller_bitmap->set_current_sprite_frame(sprite_frame);
			}
		}
	}

	update_player_widgets(player_widgets, NUMBEROF(player_widgets));
	c_user_interface_widget::update();
}

bool c_screen_4way_signin::handle_automation_event(s_event_record *event)
{
	bool handled = false;

	switch (event->event_value)
	{
	case _automation_mode_splitscreen_multiplayer:
	case _automation_mode_system_link_auto:
	case _automation_mode_system_link_auto_host:
	case _automation_mode_system_link_auto_join:
	case _automation_mode_system_link_manual:
	case _automation_mode_xbox_live_auto:
	case _automation_mode_xbox_live_auto_host:
	case _automation_mode_xbox_live_auto_join:
	case _automation_mode_xbox_live_manual:
	case _automation_mode_matchmaking:
	{
		s_event_record new_event;
		csmemcpy(&new_event, event, sizeof(s_event_record));
		new_event.type = _event_type_button_press;
		handled = handle_event(&new_event);
		break;
	}
	default:
		console_printf("unhandled automation type");
		break;
	}

	return handled;
}

bool c_screen_4way_signin::handle_signed_in_controller_button_event(s_event_record *event)
{
	e_controller_component component = event->component;
	bool handled = true;

	if (component == _controller_component_button_a || component == _controller_component_button_start)
	{
		c_screen_widget_setup_parameters parameters;
		parameters.initialize(FLAG(event->controller), _user_interface_channel_gameshell_screen, _console_window, NULL);

		switch (m_multiplayer_mode)
		{
		case _multiplayer_mode_coop:
		{
			bool local = true;
			bool is_online = online_connection_established();
			if (user_interface_create_new_squad(local, is_online))
			{
				user_interface_reset_game_settings();
				user_interface_set_desired_multiplayer_mode(_desired_multiplayer_mode_coop);
				long difficulty;
				global_preferences_get_last_campaign_difficulty_coop(&difficulty);
				user_interface_set_selected_campaign_difficulty(difficulty);
				user_interface_set_reload_from_persistent_storage(false);
				user_interface_game_settings_set_campaign_difficulty((short)difficulty);
			}
			else
			{
				error(_error_silent, "### ERROR couldn't create squad for split-screen!");
			}
			break;
		}
		case _multiplayer_mode_splitscreen:
		{
			bool local = true;
			bool is_online = false;
			if (user_interface_create_new_squad(local, is_online))
			{
				user_interface_set_desired_multiplayer_mode(_desired_multiplayer_mode_custom);
			}
			else
			{
				error(_error_silent, "### ERROR couldn't create squad for split-screen!");
			}
			break;
		}
		case _multiplayer_mode_system_link:
			parameters.m_load_function = c_screen_network_squad_browser::load_for_system_link;
			break;
		case _multiplayer_mode_xbox_live:
			parameters.m_load_function = c_screen_xbox_live_main_menu::load;
			break;
		case _multiplayer_mode_game_invite:
			if (online_connection_established())
			{
				accept_game_invite_from_target_online_player(event->controller, NULL, 0);
				m_multiplayer_mode = _multiplayer_mode_xbox_live;
			}
			else
			{
				display_error_dialog_ok(
					_user_interface_channel_gameshell_dialog,
					_ui_error_cant_join_gameinvite_without_signon,
					_console_window,
					FLAG(event->controller),
					NULL,
					NULL);
			}
			break;
		}

		if (parameters.m_load_function != NULL)
		{
			parameters.load();
		}
	}
	else if (component == _controller_component_button_b || component == _controller_component_button_back)
	{
		if (user_interface_controller_get_signed_in_controller_count() == 1)
		{
			if (!user_interface_go_back_to_screen(_user_interface_channel_gameshell_screen, _console_window, _screen_xbox_live_main_menu) &&
				!user_interface_go_back_to_screen(_user_interface_channel_gameshell_screen, _console_window, _screen_main_menu))
			{
				user_interface_enter_game_shell(_main_menu_entry_point_main_menu);
			}
		}
		else
		{
			if (user_interface_controller_get_signed_in_guest_count(event->controller) > 0)
			{
				display_error_dialog_ok(
					_user_interface_channel_gameshell_dialog,
					_ui_error_cant_sign_out_master_with_guests,
					_console_window,
					FLAG(event->controller),
					NULL,
					NULL);
			}
			else
			{
				c_controller_sign_in_setup *sign_in_setup = user_interface_controller_get_sign_in_setup(event->controller);
				if (m_multiplayer_mode == _multiplayer_mode_game_invite)
				{
					sign_in_setup->sign_out(NULL);
				}
				else
				{
					sign_in_setup->sign_out_confirm(_ui_error_confirm_controller_sign_out, NULL);
				}
			}

			SET_FLAG(m_controller_mask, event->controller, true);
		}
	}
	else
	{
		handled = false;
	}

	return handled;
}

bool c_screen_4way_signin::handle_signed_out_controller_button_event(s_event_record *event)
{
	bool handled = true;

	if (event->component == _controller_component_button_a || event->component == _controller_component_button_start)
	{
		bool online = online_connection_established() || m_multiplayer_mode == _multiplayer_mode_game_invite;
		user_interface_controller_sign_in(event->controller, online);
	}
	else if (event->component == _controller_component_button_b || event->component == _controller_component_button_back)
	{
		if (user_interface_controller_get_signed_in_controller_count() == 0)
		{
			display_error_dialog_ok_cancel(
				_user_interface_channel_gameshell_dialog,
				_ui_confirm_decline_crossgame_invite,
				_console_window,
				FLAG(event->controller),
				decline_game_invite_callback,
				NULL,
				NULL);
		}
	}

	return handled;
}

static bool decline_game_invite_callback(e_controller_index controller_index)
{
	c_screen_widget_setup_parameters parameters;
	parameters.initialize(FLAG(controller_index), _user_interface_channel_gameshell_screen, _console_window, c_screen_press_start_introduction::load);
	parameters.load();
	return true;
}

bool c_screen_4way_signin::handle_event(s_event_record *event)
{
	bool handled = false;

	if (!user_interface_active_on_channel_in_any_window(_user_interface_channel_game_error))
	{
		if (user_interface_controller_is_player_profile_valid(event->controller))
		{
			switch (event->type)
			{
			case _event_type_automation:
				handled = handle_automation_event(event);
				break;
			case _event_type_button_press:
				handled = handle_signed_in_controller_button_event(event);
				break;
			}
		}
		else
		{
			if (event->type == _event_type_button_press)
			{
				handled = handle_signed_out_controller_button_event(event);
			}
		}

		if (!handled)
		{
			handled = c_screen_widget::handle_event(event);
		}
	}
	else
	{
		handled = true;
	}

	return handled;
}

c_screen_widget *(*c_screen_4way_signin::get_load_function())(c_screen_widget_setup_parameters *)
{
	c_screen_widget *(*load_function)(c_screen_widget_setup_parameters *);

	switch (m_multiplayer_mode)
	{
	case _multiplayer_mode_coop:
		load_function = load_for_coop;
		break;
	case _multiplayer_mode_splitscreen:
		load_function = load_for_splitscreen;
		break;
	case _multiplayer_mode_system_link:
		load_function = load_for_system_link;
		break;
	case _multiplayer_mode_xbox_live:
		load_function = load_for_xbox_live;
		break;
	case _multiplayer_mode_game_invite:
		load_function = load_for_game_invite;
		break;
	default:
		match_unreachable(THIS_FILE, 604);
	}

	return load_function;
}
