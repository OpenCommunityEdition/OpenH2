/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "input/controllers.h"
#include "interface/screens/online_menu_player_data.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_online_y_menu.h"
#include "interface/screens/screen_online_y_menu_clanmates_list.h"
#include "interface/screens/screen_online_y_menu_friends_list.h"
#include "interface/screens/screen_online_y_menu_player_selected_list.h"
#include "interface/screens/virtual_keyboard.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_online.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_tab_view.h"
#include "interface/user_interface_widget_window.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_clan_xbox.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\interface\\screens\\screen_online_y_menu_clanmates_list.cpp"

/* ---------- types */

struct s_online_menu_display_order_datum : s_datum_header
{
	long datum_index;
};

/* ---------- public code */

c_clanmates_list::c_clanmates_list(short controller_mask) :
	c_base_online_list(controller_mask),
	m_list_items(),
	m_last_clan_member_count(NONE),
	m_player_selected_slot(this, &c_clanmates_list::player_selected)
{
	connect(&m_item_selected_signal, &m_player_selected_slot);
}

void c_clanmates_list::initialize(void)
{
	m_list_data = online_menu_get_clan_data();
	m_owns_list_data = false;
	m_last_clan_member_count = NONE;
	c_list_widget::initialize();
}

void c_clanmates_list::update(void)
{
	m_list_data = online_menu_get_clan_data();
	if (m_list_data != NULL)
	{
		if (m_last_clan_member_count != m_list_data->actual_count)
		{
			m_last_clan_member_count = m_list_data->actual_count;
			reset_list_item_indices();
		}
	}
	else
	{
		m_last_clan_member_count = NONE;
	}
	c_list_widget::update();
}

void c_clanmates_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	c_screen_online_menu_expanded *expanded = (c_screen_online_menu_expanded *)get_parent()->get_parent()->get_parent();
	if (expanded->clanmates_list_pane_is_active())
	{
		long datum_index = online_connection_established() ? item->get_data_index() : NONE;
		s_online_menu_friend_datum *clanmate = NULL;
		s_online_menu_display_order_datum *display_order = NULL;
		match_assert(THIS_FILE, 86, item!=NULL);

		if (m_list_data != NULL && online_menu_get_clan_display_order() != NULL)
		{
			display_order = (s_online_menu_display_order_datum *)datum_try_and_get(online_menu_get_clan_display_order(), datum_index);
			if (display_order != NULL)
			{
				clanmate = (s_online_menu_friend_datum *)datum_try_and_get(m_list_data, display_order->datum_index);
			}
		}

		if (clanmate != NULL)
		{
			bool is_placeholder = (clanmate->xuid.userid == 0);
			format_player_entry(false, is_placeholder, item, clanmate);
		}
		else
		{
			item->update_player_widgets(NULL, 0);
		}
	}
}

void c_clanmates_list::player_selected(s_event_record * const &event_record, long const &datum_index)
{
	if (datum_index != NONE && online_connection_established())
	{
		c_screen_widget_setup_parameters setup_parameters;
		s_online_menu_friend_datum *clanmate = NULL;
		s_online_menu_display_order_datum *display_order = NULL;

		if (m_list_data != NULL && online_menu_get_clan_display_order() != NULL)
		{
			display_order = (s_online_menu_display_order_datum *)datum_try_and_get(online_menu_get_clan_display_order(), datum_index);
			if (display_order != NULL)
			{
				clanmate = (s_online_menu_friend_datum *)datum_try_and_get(m_list_data, display_order->datum_index);
			}
		}

		setup_parameters.initialize(FLAG(event_record->controller), _user_interface_channel_gameshell_dialog, _console_window, NULL);

		if (clanmate != NULL && clanmate->xuid.userid == 0)
		{
			s_online_clan clan;
			bool has_clan = user_interface_controller_get_xbox_live_clan(event_record->controller, &clan);
			if (has_clan)
			{
				s_clan_member member;
				if (user_interface_controller_get_xbox_live_clan_member_data(event_record->controller, &member) && member.properties.privilege_level >= _game_clan_privilege_level_member)
				{
					user_interface_set_target_player(NULL, _clan_info_task_clear);
					m_gamertag_buffer[0] = 0;
					virtual_keyboard_invoke(event_record->controller, _context_invite_clanmate_by_gamertag, m_gamertag_buffer, XONLINE_GAMERTAG_SIZE);
				}
				else
				{
					display_error_dialog_ok(_user_interface_channel_game_error, _ui_error_teams_insufficient_privileges, _console_window, FLAG(event_record->controller), NULL, NULL);
				}
			}
			else if (!user_interface_controller_clan_search_in_progress(event_record->controller))
			{
				virtual_keyboard_invoke(event_record->controller, _context_new_clan_name, NULL, 0);
			}
		}
		else if (clanmate != NULL)
		{
			s_target_online_player target_player;
			target_player.type = _target_online_player_type_online_friend;
			online_menu_friend_datum_to_online_friend(clanmate, &target_player.online_friend);
			user_interface_set_target_player(&target_player, _clan_info_task_search);
			setup_parameters.m_load_function = c_screen_online_player_selected_dialog::load_display_message_or_player_selected_clanmate;
			setup_parameters.load();
		}
		else
		{
			error(_error_silent, "clan member not found!");
			user_interface_play_sound(_user_interface_sound_effect_error);
		}
	}
	else
	{
		error(_error_silent, "bad clan list item index!");
		user_interface_play_sound(_user_interface_sound_effect_error);
	}
}

s_message_summary const *c_clanmates_list::get_message_summaries(long *count)
{
	c_screen_online_menu_clanmates_list_pane *parent = (c_screen_online_menu_clanmates_list_pane *)get_parent();
	match_assert(THIS_FILE, 224, parent!=NULL);
	match_assert(THIS_FILE, 225, parent->get_type()==_widget_type_screen);
	match_assert(THIS_FILE, 226, parent->get_id()==_screen_online_y_menu_gameshell || parent->get_id()==_screen_online_y_menu_ingame);
	return parent->get_message_summaries(count);
}
