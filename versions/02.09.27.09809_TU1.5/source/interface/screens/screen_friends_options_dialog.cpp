/*
SCREEN_FRIENDS_OPTIONS_DIALOG.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "input/controllers.h"
#include "interface/screens/online_menu_player_data.h"
#include "interface/screens/screen_appear_offline.h"
#include "interface/screens/screen_friends_options_dialog.h"
#include "interface/screens/screen_voice_mask.h"
#include "interface/screens/screen_voice_through_tv.h"
#include "interface/screens/screen_xbox_live_message_send.h"
#include "interface/screens/virtual_keyboard.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_online.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "networking/online/online.h"
#include "networking/online/online_presence_xbox.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\interface\\screens\\screen_friends_options_dialog.cpp"

/* ---------- types */

struct s_friends_options_datum : s_datum_header
{
	short option;
};

/* ---------- public code */

c_friends_options_list::c_friends_options_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_gamertag_buffer(NULL),
	m_spam_recipients(NULL),
	m_maximum_spam_recipients(0),
	m_friends_data(NULL),
	m_item_selected_slot(this, &c_friends_options_list::item_selected)
{
	bool is_xbox_live = user_interface_squad_session_class_is_xbox_live();

	m_list_data = user_interface_data_new_tracked("friends options list", NUMBER_OF_FRIENDS_OPTIONS, sizeof(s_friends_options_datum), THIS_FILE, 41);
	match_assert(THIS_FILE, 42, m_list_data!=NULL);
	data_make_valid(m_list_data);

	(DATUM_GET(m_list_data, datum_new(m_list_data), s_friends_options_datum))->option = _friends_option_add_friend;
	(DATUM_GET(m_list_data, datum_new(m_list_data), s_friends_options_datum))->option = _friends_option_message_all_friends;

	if (is_xbox_live)
	{
		(DATUM_GET(m_list_data, datum_new(m_list_data), s_friends_options_datum))->option = _friends_option_invite_all_friends;
	}

	(DATUM_GET(m_list_data, datum_new(m_list_data), s_friends_options_datum))->option = _friends_option_voice_through_tv;
	(DATUM_GET(m_list_data, datum_new(m_list_data), s_friends_options_datum))->option = _friends_option_voice_mask;
	(DATUM_GET(m_list_data, datum_new(m_list_data), s_friends_options_datum))->option = _friends_option_appear_offline;

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_friends_options_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	s_format_text_item_table const format_table[NUMBER_OF_FRIENDS_OPTIONS] =
	{
		{ _friends_option_add_friend, _string_id_add_friend_by_gamertag },
		{ _friends_option_message_all_friends, _string_id_message_spam_all_friends },
		{ _friends_option_invite_all_friends, _string_id_invite_spam_all_friends },
		{ _friends_option_voice_through_tv, _string_id_voice_output },
		{ _friends_option_voice_mask, _string_id_voice_masking },
		{ _friends_option_appear_offline, _string_id_xbox_live_settings }
	};

	format_text_item(item, skin, 0, format_table, NUMBER_OF_FRIENDS_OPTIONS);
}

void c_friends_options_list::item_selected(s_event_record * const &event, long const &datum_index)
{
	s_friends_options_datum *datum = (s_friends_options_datum *)datum_try_and_get(m_list_data, datum_index);

	if (datum != NULL)
	{
		switch (datum->option)
		{
		case _friends_option_add_friend:
			{
				if (m_gamertag_buffer != NULL)
				{
					user_interface_set_target_player(NULL, _clan_info_task_clear);
					m_gamertag_buffer[0] = 0;
					virtual_keyboard_invoke(event->controller, _context_invite_friend_by_gamertag, m_gamertag_buffer, XONLINE_GAMERTAG_SIZE);
				}
			}
			break;

		case _friends_option_message_all_friends:
			{
				c_screen_widget_setup_parameters setup_parameters;

				if (m_friends_data != NULL && m_friends_data->actual_count > 0)
				{
					long count = 0;
					s_online_menu_friend_datum *online_friend;
					c_data_iterator<s_online_menu_friend_datum> iterator;
					iterator.begin(m_friends_data);

					while (count < m_maximum_spam_recipients && iterator.next())
					{
						online_friend = iterator.get_datum();
						if (online_friend->xuid.userid != 0 &&
							!(online_friend->presence_flags & FLAG(_online_presence_sent_friend_request_bit)) &&
							!(online_friend->presence_flags & FLAG(_online_presence_received_friend_request_bit)))
						{
							csmemcpy(&m_spam_recipients[count++], &online_friend->xuid, sizeof(s_xuid));
						}
					}

					if (count > 0)
					{
						setup_parameters.initialize(
							FLAG(event->controller),
							_user_interface_channel_gameshell_dialog,
							_console_window,
							c_screen_xbox_live_message_send::load_for_chatter);
						c_screen_xbox_live_message_send *screen = (c_screen_xbox_live_message_send *)setup_parameters.load();
						if (screen != NULL)
						{
							screen->set_send_to_entire_friends_list(m_spam_recipients, count);
						}
					}
				}
				else
				{
					user_interface_play_sound(_user_interface_sound_effect_error);
				}
			}
			break;

		case _friends_option_invite_all_friends:
			{
				c_screen_widget_setup_parameters setup_parameters;

				if (m_friends_data != NULL && m_friends_data->actual_count > 0)
				{
					if (user_interface_can_send_game_invite(event->controller))
					{
						long count = 0;
						s_online_menu_friend_datum *online_friend;
						c_data_iterator<s_online_menu_friend_datum> iterator;
						iterator.begin(m_friends_data);

						while (count < m_maximum_spam_recipients && iterator.next())
						{
							online_friend = iterator.get_datum();
							if (online_friend->xuid.userid != 0 &&
								!user_interface_network_player_is_in_squad((s_player_identifier const *)&online_friend->xuid) &&
								!(online_friend->presence_flags & FLAG(_online_presence_sent_friend_request_bit)) &&
								!(online_friend->presence_flags & FLAG(_online_presence_received_friend_request_bit)) &&
								(online_friend->presence_flags & FLAG(_online_presence_online_bit)))
							{
								csmemcpy(&m_spam_recipients[count++], &online_friend->xuid, sizeof(s_xuid));
							}
						}

						if (count > 0)
						{
							setup_parameters.initialize(
								FLAG(event->controller),
								_user_interface_channel_gameshell_dialog,
								_console_window,
								c_screen_xbox_live_message_send::load_for_game_invite);
							c_screen_xbox_live_message_send *screen = (c_screen_xbox_live_message_send *)setup_parameters.load();
							if (screen != NULL)
							{
								screen->set_send_to_entire_friends_list(m_spam_recipients, count);
							}
						}
						else
						{
							user_interface_play_sound(_user_interface_sound_effect_error);
						}
					}
				}
				else
				{
					user_interface_play_sound(_user_interface_sound_effect_error);
				}
			}
			break;

		case _friends_option_voice_through_tv:
			{
				c_screen_widget_setup_parameters setup_parameters;
				setup_parameters.initialize(
					FLAG(event->controller),
					_user_interface_channel_gameshell_dialog,
					_console_window,
					c_screen_voice_through_tv::load);
				setup_parameters.load();
			}
			break;

		case _friends_option_voice_mask:
			{
				c_screen_widget_setup_parameters setup_parameters;
				setup_parameters.initialize(
					FLAG(event->controller),
					_user_interface_channel_gameshell_dialog,
					_console_window,
					c_screen_voice_mask::load);
				setup_parameters.load();
			}
			break;

		case _friends_option_appear_offline:
			{
				c_screen_widget_setup_parameters setup_parameters;
				setup_parameters.initialize(
					FLAG(event->controller),
					_user_interface_channel_gameshell_dialog,
					_console_window,
					c_screen_xbox_live_appear_offline::load);
				setup_parameters.load();
			}
			break;
		}
	}

	get_parent_screen()->transition_out();
}
