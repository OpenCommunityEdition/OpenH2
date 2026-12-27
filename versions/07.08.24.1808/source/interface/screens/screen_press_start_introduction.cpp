/* ---------- headers */

#include "cseries/cseries.h"
#include "bink/bink_playback.h"
#include "bitmaps/bitmap_group.h"
#include "cache/cache_files.h"
#include "cache/texture_cache.h"
#include "cache/tnp_cache_engine.h"
#include "cseries/cseries_errors.h"
#include "input/controllers.h"
#include "input/input.h"
#include "input/input_xbox.h"
#include "interface/attract_mode.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_main_menu.h"
#include "interface/screens/screen_press_start_introduction.h"
#include "interface/user_interface_automation.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_dialog_callbacks.h"
#include "interface/user_interface_guide.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_online.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_utilities.h"
#include "interface/user_interface_widget_button.h"
#include "interface/user_interface_widget_group.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "networking/network_time.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_xbox.h"
#include "networking/transport/transport.h"
#include "saved_games/saved_game_files.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "text/unicode.h"

#include "cseries/system_headers.h"

/* ---------- constants */

#define THIS_FILE "..\\interface\\screens\\screen_press_start_introduction.cpp"

enum
{
	k_fade_in_delay_milliseconds = 500,
	k_fade_in_milliseconds = 2000
};

/* ---------- prototypes */

extern "C" unsigned long __stdcall XNotifyDelayUI(unsigned long milliseconds);

bool confirmed_exit_game(e_controller_index controller_index);
bool start_screen_signin_callback(e_controller_index controller_index);

static bool signin_controller_from_start_screen(e_controller_index controller_index);

/* ---------- globals */

static bool g_notification_ui_enabled = false;
static bool g_fading_in = true;

/* ---------- public code */

c_screen_widget *c_screen_press_start_introduction::load(c_screen_widget_setup_parameters *parameters)
{
	SET_FLAG(parameters->m_flags, _screen_widget_setup_clear_history_bit, true);

	c_screen_press_start_introduction *screen = UI_NEW(THIS_FILE, 41)
		c_screen_press_start_introduction(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 42, screen != NULL);
	screen->set_allocated(true);
	user_interface_advance_to_screen(screen, parameters);
	return screen;
}

c_screen_press_start_introduction::c_screen_press_start_introduction(
	e_user_interface_channel channel,
	e_window_index window_index,
	short controller_mask) :
	c_screen_widget(_screen_press_start_introduction, channel, window_index, controller_mask),
	m_start_button(0, controller_mask),
	m_start_button_pressed_slot(this, &c_screen_press_start_introduction::start_button_pressed),
	m_start_pressed(false)
{
}

void c_screen_press_start_introduction::initialize(c_screen_widget_setup_parameters *parameters)
{
	long tag_index = user_interface_locate_tag(m_id);
	c_button_widget *buttons[] = { &m_start_button };
	s_screen_layout_map layout_map =
	{
		NULL,
		1,
		{
			{ 1, buttons, NULL, 0 }
		}
	};

	setup_from_tag(tag_index, &layout_map);
	connect(&m_start_button.m_pressed_signal, &m_start_button_pressed_slot);
	m_start_time = network_time_get();
	c_user_interface_widget::initialize();

	c_text_widget *text_widget = (c_text_widget *)try_and_get_nth_widget_of_type(_widget_type_text, 1, false);
	if (text_widget != NULL)
	{
		c_user_interface_text *text = text_widget->get_text();
		real_rgb_color color = { 0.19f, 0.24f, 0.36f };
		rectangle2d bounds = { -260, -630, -300, 430 };

		text_widget->set_bounds(&bounds);
		text->set_color(&color);
		text->set_justification(_text_justification_right);
	}

	if (m_start_button.get_parent() == this)
	{
		transfer_focus_to_child(&m_start_button);
	}

	online_logout();
	user_interface_controller_sign_out_all();
	attract_mode_reset_timer();
	user_interface_dispose_all_active_ui_except_gameshell_and_game_error();
}

void c_screen_press_start_introduction::update()
{
	if (m_start_pressed)
	{
		m_start_pressed = false;

		s_event_record *event = &m_start_event;
		sign_in(event);
	}

	if (!bink_playback_in_progress() && !g_notification_ui_enabled)
	{
		g_notification_ui_enabled = true;
		XNotifyDelayUI(0);
	}

	if (!user_interface_active_on_channel_in_window(_user_interface_channel_gameshell_dialog, _console_window) &&
		!get_current_animation_transitioning())
	{
		long desired_local_user_count = user_interface_get_automation_desired_local_user_count();
		long signed_in_live_account_count = user_interface_controller_get_signed_in_live_account_count();

		if (user_interface_get_automation_mode() == _automation_mode_matchmaking)
		{
			error(_error_silent, "automation: have %d / %d players", signed_in_live_account_count, desired_local_user_count);

			if (signed_in_live_account_count >= desired_local_user_count)
			{
				c_screen_widget_setup_parameters parameters;
				parameters.initialize(NONE, _user_interface_channel_gameshell_screen, _console_window, c_screen_main_menu::load);
				parameters.load();
			}
		}
		else
		{
			for (e_controller_index controller = user_interface_controller_get_next_controller(k_no_controller);
				controller != k_no_controller;
				controller = user_interface_controller_get_next_controller(controller))
			{
				if (user_interface_controller_is_player_profile_valid(controller))
				{
					c_screen_widget_setup_parameters parameters;
					parameters.initialize(FLAG(controller), _user_interface_channel_gameshell_screen, _console_window, c_screen_main_menu::load);
					parameters.load();
					user_interface_play_sound(_user_interface_sound_effect_initial_login);
					break;
				}
			}
		}
	}

	{
		s_user_interface_screen_widget_definition const *screen_definition = get_screen_definition();
		match_assert(THIS_FILE, 224, screen_definition);

		for (long index = 0; index < screen_definition->local_bitmaps.count; index++)
		{
			tag_reference *reference = TAG_BLOCK_GET_ELEMENT(&screen_definition->local_bitmaps, index, tag_reference);
			if (reference->index != NONE)
			{
				struct bitmap_group *bitmap_group = bitmap_group_get(reference->index);
				long bitmap_count = bitmap_group->bitmaps.count;
				for (long bitmap_index = 0; bitmap_index < bitmap_count; bitmap_index++)
				{
					bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, bitmap_index, bitmap_data);
					texture_cache_bitmap_load(bitmap, 0.0f);
				}
			}
		}
	}

	c_user_interface_widget::update();

	c_text_widget *press_start_text = try_and_get_nth_text_widget(2);
	if (user_interface_active_on_channel_in_window(_user_interface_channel_gameshell_dialog, _console_window))
	{
		if (press_start_text != NULL)
		{
			press_start_text->set_visible(false);
		}
	}
	else if (press_start_text != NULL)
	{
		press_start_text->set_visible(true);
	}

	/* while the game is copied from the disc in the background */
	long percent_done;
	short sprite_frame = 1;
	if (g_tnp_cache_engine.get_percent_done(&percent_done) >= 0 && percent_done <= 100)
	{
		c_static_wchar_string<512> format;
		wchar_t string[200];

		user_interface_global_string_get(_string_id_copy_percent_done_format_string, &format);
		usnzprintf(string, NUMBEROF(string), format.get_string(), percent_done);

		c_text_widget *percent_text = (c_text_widget *)try_and_get_nth_widget_of_type(_widget_type_text, 3, false);
		if (percent_text != NULL)
		{
			sprite_frame = 0;
			percent_text->set_string(string);
		}
		if (percent_done >= 100)
		{
			percent_text->set_string(L"");
		}
	}

	c_bitmap_widget *copy_bitmap = (c_bitmap_widget *)try_and_get_nth_widget_of_type(_widget_type_bitmap, 14, false);
	if (copy_bitmap != NULL)
	{
		copy_bitmap->set_current_sprite_frame(sprite_frame);
	}
}

void c_screen_press_start_introduction::post_render(rectangle2d const *window_bounds)
{
	if (g_fading_in)
	{
		long elapsed = network_time_since(m_start_time);
		dword color;

		if (elapsed <= k_fade_in_delay_milliseconds)
		{
			color = 0xff000000;
		}
		else
		{
			real alpha = 1.0f - PIN(elapsed - k_fade_in_delay_milliseconds, 0, k_fade_in_milliseconds) * 0.0005f;

			color = (dword)real_to_long_round(alpha * 255.0f) << 24;
			if (alpha <= 0.0f)
			{
				g_fading_in = false;
			}
		}

		user_interface_render_quad_in_viewport(window_bounds, color);
	}

	c_screen_widget::post_render(window_bounds);
}

void c_screen_press_start_introduction::start_button_pressed(s_event_record *const &event, short const &button_index)
{
	m_start_pressed = true;
	m_start_event = *event;
}

void c_screen_press_start_introduction::sign_in(s_event_record *const &event)
{
	if (!user_interface_controller_is_player_profile_valid(_controller0) &&
		!user_interface_controller_is_player_profile_valid(_controller1) &&
		!user_interface_controller_is_player_profile_valid(_controller2) &&
		!user_interface_controller_is_player_profile_valid(_controller3))
	{
		if (saved_game_files_sufficient_storage_block_available(user_interface_get_total_minimal_storage_block_size()) &&
			saved_game_files_verify_storage_requirements())
		{
			e_xlive_signin_state signin_state = user_interface_guide_get()->signin_state;

			if (signin_state == _xlive_signin_state_signed_in_to_live || signin_state == _xlive_signin_state_signed_in_locally)
			{
				signin_controller_from_start_screen(event->controller);
			}
			else
			{
				user_interface_guide_get()->show_signin(false, start_screen_signin_callback);
			}
		}
		else
		{
			display_error_dialog_ok_cancel(
				_user_interface_channel_gameshell_dialog,
				_ui_error_need_more_free_blocks_to_save,
				_console_window,
				FLAG(event->controller),
				launch_dashboard_need_more_space_for_all_saved_games,
				signin_controller_from_start_screen,
				NULL);
		}
	}
}

bool c_screen_press_start_introduction::handle_event(s_event_record *event)
{
	bool handled = false;
	match_assert(THIS_FILE, 439, event!=NULL);

	bool start = false;

	if (event->type == _event_type_character)
	{
		switch ((long)event->component)
		{
		case _key_f4:
			if (input_key_frames_down(_key_alt) <= 0)
			{
				start = true;
				break;
			}
			/* alt and F4: as escape */
		case _key_escape:
			display_confirmation_dialog(_user_interface_channel_gameshell_dialog, _console_window, k_any_controller, confirmed_exit_game, _ui_error_confirm_boot_to_dash);
			handled = true;
			break;
		case _key_home:
			break;
		default:
			start = true;
			break;
		}
	}
	else if (event->type == _event_type_button_press ||
		event->type == _event_type_tab_up ||
		event->type == _event_type_tab_left ||
		event->type == _event_type_tab_down ||
		event->type == _event_type_tab_right ||
		event->type == _event_type_mouse_click)
	{
		start = true;
	}

	if (start)
	{
		s_event_record start_event;

		start_event.type = _event_type_button_press;
		start_event.component = _controller_component_button_start;
		start_event.controller = event->controller;
		start_event.event_value = UNSIGNED_CHAR_MAX;
		m_start_pressed = true;
		m_start_event = start_event;
		handled = true;
	}

	if (event->type == _event_type_automation)
	{
		handled = handle_automation_event(event);
	}

	if (!handled)
	{
		handled = c_screen_widget::handle_event(event);
	}

	return handled;
}

bool c_screen_press_start_introduction::handle_automation_event(s_event_record *event)
{
	bool handled = false;
	match_assert(THIS_FILE, 527, event!=NULL);
	match_assert(THIS_FILE, 529, event->type==_event_type_automation);

	if (event->event_value == _automation_mode_matchmaking)
	{
		_XONLINE_USER accounts[XONLINE_MAX_STORED_ONLINE_USERS];
		long available_account_count = online_enumerate_accounts(k_any_controller, accounts);
		long desired_local_user_count = user_interface_get_automation_desired_local_user_count();
		long signed_in_live_account_count = user_interface_controller_get_signed_in_live_account_count();

		if (available_account_count >= desired_local_user_count)
		{
			if (signed_in_live_account_count < desired_local_user_count)
			{
				e_controller_index available_controller = k_no_controller;
				for (e_controller_index controller = user_interface_controller_get_next_controller(k_no_controller);
					controller != k_no_controller;
					controller = user_interface_controller_get_next_controller(controller))
				{
					if (!user_interface_controller_xbox_live_account_signed_in(controller))
					{
						available_controller = controller;
						break;
					}
				}

				user_interface_set_automation_desired_controller_player_profile(available_controller, "player", "fakeplayer");
			}
		}
		else
		{
			error(
				_error_silent,
				"###automation error: attempting to log on %d live account users but only found %d live accountson the local box",
				desired_local_user_count,
				available_account_count);
			user_interface_set_automation_mode(_automation_mode_none);
		}

		handled = true;
	}

	return handled;
}

/* ---------- private code */

static bool signin_controller_from_start_screen(e_controller_index controller_index)
{
	bool live_available = transport_available();
	user_interface_controller_sign_in(controller_index, live_available);
	return true;
}
