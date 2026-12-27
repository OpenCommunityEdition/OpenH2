/*
ONLINE_MENU_CHANNEL.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "input/controllers.h"
#include "interface/online_menu_channel.h"
#include "interface/screens/screen_online_notification_beeper.h"
#include "interface/screens/screen_online_y_menu_collapsed_tab.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_utilities.h"
#include "math/integer_math.h"
#include "networking/online/online.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_messaging_xbox.h"
#include "scenario/scenario.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\interface\\online_menu_channel.cpp"

enum
{
	k_notification_check_interval_milliseconds = 1000,
	k_notification_display_duration_milliseconds = 5000
};

/* the frames of the beeper's bitmap */
enum
{
	_notification_icon_friend_invite = 1,
	_notification_icon_default = 6,
	_notification_icon_game_invite = 18
};

/* ---------- prototypes */

#ifdef _XBOX
extern "C" long __stdcall CompareFileTime(s_file_time const *file_time_1, s_file_time const *file_time_2);
#else
extern "C" __declspec(dllimport) long __stdcall CompareFileTime(s_file_time const *file_time_1, s_file_time const *file_time_2);
#endif

/* ---------- public code */

c_online_menu_channel::c_online_menu_channel() :
	c_user_interface_channel(),
	m_collapsed_online_menu_tab(NULL),
	m_online_notification_beeper(NULL),
	m_last_notification_check_time(0)
{
	csmemset(m_notifications, 0, sizeof(m_notifications));
}

void c_online_menu_channel::dispose_from_old_map()
{
	dispose_collapsed_online_menu();
	dispose_online_notification_beeper();
	c_user_interface_channel::dispose_from_old_map();
}

void c_online_menu_channel::update()
{
	if (user_interface_get_loaded_scenario_type() == _scenario_type_main_menu)
	{
		collapsed_online_menu_update();
	}

	check_for_notification_receipt();
	monitor_notification_beepers();
	c_user_interface_channel::update();
}

void c_online_menu_channel::render(rectangle2d const *bounds)
{
	c_user_interface_channel::render(bounds);

	if (m_collapsed_online_menu_tab != NULL)
	{
		c_user_interface_channel::user_interface_channel_render_internal(bounds, m_collapsed_online_menu_tab);
	}

	if (m_online_notification_beeper != NULL)
	{
		c_user_interface_channel::user_interface_channel_render_internal(bounds, m_online_notification_beeper);
	}
}

void c_online_menu_channel::collapsed_online_menu_update()
{
	bool should_display =
		!active() &&
		online_connection_established() &&
		!user_interface_single_player_level_load_render_magic_in_progress() &&
		user_interface_matchmaking_get_progress() != _matchmaking_progress_configuring_match &&
		user_interface_matchmaking_get_progress() != _matchmaking_progress_post_match;

	if (should_display)
	{
		if (m_collapsed_online_menu_tab == NULL)
		{
			load_collapsed_online_menu();
		}

		if (m_collapsed_online_menu_tab != NULL)
		{
			m_collapsed_online_menu_tab->update();
		}
	}
	else
	{
		dispose_collapsed_online_menu();
	}
}

void c_online_menu_channel::load_collapsed_online_menu()
{
	match_assert(THIS_FILE, 131, m_collapsed_online_menu_tab==NULL);

	c_screen_widget_setup_parameters parameters;
	parameters.initialize(
		user_interface_controller_get_live_account_controllers_mask(),
		_user_interface_channel_online_menu,
		_console_window,
		c_screen_online_menu_collapsed::load);
	m_collapsed_online_menu_tab = parameters.load();

	if (m_collapsed_online_menu_tab == NULL)
	{
		error(_error_silent, "the collapsed online menu tab failed to load");
	}
	else
	{
		m_collapsed_online_menu_tab->set_current_animation_from_tag_recursive(_widget_animation_state_intro_going_forward);
	}
}

void c_online_menu_channel::dispose_collapsed_online_menu()
{
	if (m_collapsed_online_menu_tab != NULL)
	{
		dispose_screen(m_collapsed_online_menu_tab);
		m_collapsed_online_menu_tab = NULL;
	}
}

void c_online_menu_channel::display_online_notification_beeper(e_controller_index controller_index)
{
	if (m_online_notification_beeper == NULL)
	{
		c_screen_widget_setup_parameters parameters;
		parameters.initialize(
			0,
			_user_interface_channel_online_menu,
			_console_window,
			c_screen_online_notification_beeper::load);
		m_online_notification_beeper = (c_screen_online_notification_beeper *)parameters.load();

		if (m_online_notification_beeper == NULL)
		{
			error(_error_silent, "the online notification beeper ui failed to load");
		}
		else
		{
			s_online_user_compact const *user = &m_notifications[controller_index].notification.message_summary.sender;
			m_online_notification_beeper->set_current_animation_from_tag_recursive(_widget_animation_state_intro_going_forward);
			m_online_notification_beeper->set_sender_gamertag(online_user_compact_get_gamertag(user));

			long icon_index = _notification_icon_default;
			switch (m_notifications[controller_index].notification.type)
			{
			case _online_notification_friend_invite:
				icon_index = _notification_icon_friend_invite;
				break;

			case _online_notification_game_invite:
				icon_index = _notification_icon_game_invite;
				break;
			}

			m_online_notification_beeper->set_icon(icon_index);
		}
	}
}

void c_online_menu_channel::dispose_online_notification_beeper()
{
	if (m_online_notification_beeper != NULL)
	{
		dispose_screen(m_online_notification_beeper);
		csmemset(m_notifications, 0, sizeof(m_notifications));
		m_online_notification_beeper = NULL;
		m_last_notification_check_time = 0;
	}
}

void c_online_menu_channel::check_for_notification_receipt()
{
	if (online_connection_established())
	{
		unsigned long current_time = user_interface_milliseconds();
		bool time_to_check = (current_time - m_last_notification_check_time) >= k_notification_check_interval_milliseconds;

		if (time_to_check)
		{
			for (e_controller_index controller = first_controller();
				controller != k_no_controller;
				controller = next_controller(controller))
			{
				bool signed_in = user_interface_controller_xbox_live_account_signed_in(controller);
				if (signed_in)
				{
					s_online_notification notification;
					bool retrieved = online_notification_retrieve(controller, &notification);
					if (retrieved)
					{
						s_file_time const *timestamp = &notification.message_summary.sent_time;
						if (CompareFileTime(timestamp, &m_notifications[controller].notification.message_summary.sent_time) == 1)
						{
							csmemcpy(&m_notifications[controller].notification, &notification, sizeof(s_online_notification));
						}

						m_notifications[controller].new_notification = true;
						user_interface_controller_set_notification_pending(controller, true);
					}
					else if (m_notifications[controller].new_notification && m_notifications[controller].display_expiration_time == 0)
					{
						m_notifications[controller].display_expiration_time = user_interface_milliseconds() + k_notification_display_duration_milliseconds;
						m_notifications[controller].new_notification = false;
					}
				}
			}

			m_last_notification_check_time = current_time;
		}
	}
}

void c_online_menu_channel::monitor_notification_beepers()
{
	if (m_online_notification_beeper != NULL)
	{
		bool active_beeper = false;
		unsigned long current_time = user_interface_milliseconds();

		for (e_controller_index controller = first_controller();
			controller != k_no_controller;
			controller = next_controller(controller))
		{
			if (m_notifications[controller].display_expiration_time != 0)
			{
				if (m_notifications[controller].display_expiration_time < current_time)
				{
					m_notifications[controller].display_expiration_time = 0;
				}
				else
				{
					active_beeper = true;
					break;
				}
			}
		}

		if (!active_beeper)
		{
			dispose_online_notification_beeper();
		}
		else
		{
			m_online_notification_beeper->update();
		}
	}
	else
	{
		bool should_display = false;
		e_controller_index controller;

		for (controller = first_controller();
			controller != k_no_controller;
			controller = next_controller(controller))
		{
			if (m_notifications[controller].display_expiration_time != 0)
			{
				should_display = true;
				break;
			}
		}

		if (should_display)
		{
			display_online_notification_beeper(controller);

			if (m_online_notification_beeper != NULL)
			{
				m_online_notification_beeper->update();
			}
		}
	}
}
