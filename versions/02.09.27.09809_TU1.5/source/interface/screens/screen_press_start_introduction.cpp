/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "cache/cache_files.h"
#include "cache/texture_cache.h"
#include "cseries/cseries_errors.h"
#include "input/controllers.h"
#include "interface/attract_mode.h"
#include "interface/screens/screen_4way_signin.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_main_menu.h"
#include "interface/screens/screen_press_start_introduction.h"
#include "interface/user_interface_automation.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_dialog_callbacks.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_online.h"
#include "interface/user_interface_widget_button.h"
#include "interface/user_interface_widget_group.h"
#include "math/integer_math.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_xbox.h"
#include "networking/transport/transport.h"
#include "saved_games/saved_game_files.h"
#include "tag_files/tag_groups.h"

#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\interface\\screens\\screen_press_start_introduction.cpp"

/* 15 minutes in units of 100 nanoseconds */
unsigned __int64 const k_maximum_game_invite_age = 9000000000ui64;

/* ---------- prototypes */

static bool accept_game_invite_callback(e_controller_index controller_index);
static bool signin_controller_from_start_screen(e_controller_index controller_index);

/* ---------- public code */

c_screen_widget *c_screen_press_start_introduction::load(c_screen_widget_setup_parameters *parameters)
{
	SET_FLAG(parameters->m_flags, _screen_widget_setup_clear_history_bit, true);

	c_screen_press_start_introduction *screen = UI_NEW(THIS_FILE, 33)
		c_screen_press_start_introduction(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 34, screen != NULL);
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
	m_start_button_pressed_slot(this, &c_screen_press_start_introduction::start_button_pressed)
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
	c_user_interface_widget::initialize();

	c_text_widget *text_widget = static_cast<c_text_widget *>(try_and_get_nth_widget_of_type(_widget_type_text, 1, false));
	if (text_widget != NULL)
	{
		c_user_interface_text *text = text_widget->get_text();
		real_rgb_color color;
		color.red = 0.19f;
		color.green = 0.24f;
		color.blue = 0.36f;

		rectangle2d bounds;
		bounds.y0 = -160;
		bounds.x0 = -230;
		bounds.y1 = -180;
		bounds.x1 = 230;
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
		s_user_interface_screen_widget_definition const *definition = get_screen_definition();
		for (long index = 0; index < definition->local_bitmaps.count; index++)
		{
			tag_reference *reference = static_cast<tag_reference *>(definition->local_bitmaps.address) + index;
			if (reference->index != NONE)
			{
				struct bitmap_group *bitmap_group = bitmap_group_get(reference->index);
				long bitmap_count = bitmap_group->bitmaps.count;
				for (long bitmap_index = 0; bitmap_index < bitmap_count; bitmap_index++)
				{
					bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, bitmap_index, bitmap_data);
					texture_cache_bitmap_precache(bitmap, 0.0f);
				}
			}
		}
	}

	c_user_interface_widget::update();
}

void c_screen_press_start_introduction::start_button_pressed(s_event_record *const &event, short const &button_index)
{
	bool handled_invite = false;
	_XONLINE_ACCEPTED_GAMEINVITE invite;

	if (online_search_for_stored_game_invite(&invite))
	{
		s_file_time current_file_time;
		GetSystemTimeAsFileTime((FILETIME *)&current_file_time);

		unsigned __int64 accepted_time;
		unsigned __int64 current_time;
		csmemcpy(&accepted_time, &invite.InviteAcceptTime, sizeof(accepted_time));
		csmemcpy(&current_time, &current_file_time, sizeof(current_time));

		if (current_time > accepted_time && (current_time - accepted_time) < k_maximum_game_invite_age)
		{
			s_target_online_player target_player;
			target_player.type = _target_online_player_type_online_friend;
			csmemcpy(&target_player.online_friend, &invite.InvitingFriend, sizeof(target_player.online_friend));
			target_player.online_friend.gameinviteTime = invite.InviteAcceptTime;
			user_interface_set_target_player(&target_player, _clan_info_task_clear);
			display_error_dialog_ok_cancel(
				_user_interface_channel_gameshell_dialog,
				_ui_confirm_proceed_to_crossgame_invite,
				_console_window,
				FLAG(event->controller),
				accept_game_invite_callback,
				NULL,
				NULL);
			handled_invite = true;
		}
	}

	if (!handled_invite &&
		!user_interface_controller_is_player_profile_valid(_controller0) &&
		!user_interface_controller_is_player_profile_valid(_controller1) &&
		!user_interface_controller_is_player_profile_valid(_controller2) &&
		!user_interface_controller_is_player_profile_valid(_controller3))
	{
		if (saved_game_files_sufficient_storage_block_available(user_interface_get_total_minimal_storage_block_size()) &&
			saved_game_files_verify_storage_requirements())
		{
			signin_controller_from_start_screen(event->controller);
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
	match_assert(THIS_FILE, 314, event!=NULL);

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
	match_assert(THIS_FILE, 337, event!=NULL);
	match_assert(THIS_FILE, 339, event->type==_event_type_automation);

	if (event->event_value == _automation_mode_matchmaking)
	{
		_XONLINE_USER accounts[XONLINE_MAX_STORED_ONLINE_USERS];
		long available_account_count = online_enumerate_accounts(k_any_controller, accounts);
		long desired_local_user_count = user_interface_get_automation_desired_local_user_count();
		long guest_count = user_interface_get_automation_desired_total_guest_count();
		long signed_in_live_account_count = user_interface_controller_get_signed_in_live_account_count();

		if (available_account_count >= desired_local_user_count - guest_count)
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

				for (e_controller_index controller = user_interface_controller_get_next_controller(k_no_controller);
					controller != k_no_controller;
					controller = user_interface_controller_get_next_controller(controller))
				{
					if (user_interface_controller_xbox_live_account_signed_in(controller) &&
						!user_interface_controller_xbox_live_is_guest_account(controller))
					{
						long needed_guest_count = user_interface_get_automation_desired_controller_guest_count(controller) -
							user_interface_controller_get_signed_in_guest_count(controller);
						if (needed_guest_count > 0)
						{
							bool guest = true;
							char const *gamertag = "";
							_XONLINE_USER user;
							user_interface_controller_get_xbox_live_account(controller, &user);
							gamertag = user.szGamertag;
							user_interface_set_automation_desired_controller_player_profile(available_controller, "player", gamertag, guest);
							handled = true;
						}
					}
				}

				if (!handled)
				{
					bool guest = false;
					char const *gamertag = "fakeplayer";
					long master_count = user_interface_controller_get_signed_in_master_live_account_count();
					gamertag = accounts[master_count].szGamertag;
					user_interface_set_automation_desired_controller_player_profile(available_controller, "player", gamertag, guest);
				}
			}
		}
		else
		{
			error(
				_error_silent,
				"###automation error: attempting to log on %d live account users but only found %d live accountson the local box",
				desired_local_user_count - guest_count,
				available_account_count);
			user_interface_set_automation_mode(_automation_mode_none);
		}

		handled = true;
	}

	return handled;
}

/* ---------- private code */

static bool accept_game_invite_callback(e_controller_index controller_index)
{
	c_screen_widget_setup_parameters parameters;
	parameters.initialize(
		user_interface_controller_get_signed_in_controllers_mask(),
		_user_interface_channel_gameshell_screen,
		_console_window,
		c_screen_4way_signin::load_for_game_invite);
	parameters.load();
	return true;
}

static bool signin_controller_from_start_screen(e_controller_index controller_index)
{
	bool live_available = transport_available();
	user_interface_controller_sign_in(controller_index, live_available);
	return true;
}
