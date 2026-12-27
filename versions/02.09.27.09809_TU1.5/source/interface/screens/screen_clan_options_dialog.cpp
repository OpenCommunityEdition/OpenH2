/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "interface/screens/generic_online_task_process.h"
#include "interface/screens/online_menu_player_data.h"
#include "interface/screens/screen_clan_options_dialog.h"
#include "interface/screens/screen_error_dialog.h"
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
#include "networking/online/online_clan_xbox.h"
#include "networking/online/online_presence_xbox.h"
#include "networking/online/online_task_xbox.h"
#include "networking/online/online_xbox.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\interface\\screens\\screen_clan_options_dialog.cpp"

/* ---------- types */

struct s_clan_option_datum : s_datum_header
{
	short option;
};

/* ---------- prototypes */

static bool leave_clan_callback(e_controller_index controller_index);

/* ---------- public code */

c_clan_options_list::c_clan_options_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_gamertag_buffer(NULL),
	m_spam_recipients(NULL),
	m_maximum_spam_recipients(0),
	m_clan_members_data(NULL),
	m_item_selected_slot(this, &c_clan_options_list::item_selected)
{
	e_controller_index controller_index = get_first_responding_controller();
	bool is_xbox_live_session = user_interface_squad_session_class_is_xbox_live();
	bool include_invite = false;
	bool can_invite_to_game = false;
	bool can_send_chatter = false;

	m_list_data = user_interface_data_new_tracked("clan options list", k_number_of_clan_options, sizeof(s_clan_option_datum), THIS_FILE, 49);
	match_assert(THIS_FILE, 50, m_list_data!=NULL);
	data_make_valid(m_list_data);

	_XONLINE_USER live_account;
	user_interface_controller_get_xbox_live_account(controller_index, &live_account);

	s_clan_member member;
	bool has_member_data = user_interface_controller_get_xbox_live_clan_member_data(controller_index, &member);
	if (has_member_data)
	{
		include_invite = (member.properties.privilege_level >= _game_clan_privilege_level_member);
		can_invite_to_game = (is_xbox_live_session && member.properties.privilege_level >= _game_clan_privilege_level_member);
		can_send_chatter = (member.properties.privilege_level >= _game_clan_privilege_level_member);
	}

	if (include_invite)
	{
		DATUM_GET(m_list_data, datum_new(m_list_data), s_clan_option_datum)->option = _clan_option_invite_player;
	}
	if (can_send_chatter)
	{
		DATUM_GET(m_list_data, datum_new(m_list_data), s_clan_option_datum)->option = _clan_option_message_clan;
	}
	if (can_invite_to_game)
	{
		DATUM_GET(m_list_data, datum_new(m_list_data), s_clan_option_datum)->option = _clan_option_invite_clan_to_game;
	}
	DATUM_GET(m_list_data, datum_new(m_list_data), s_clan_option_datum)->option = _clan_option_leave_clan;

	connect(&m_item_selected_signal, &m_item_selected_slot);
	user_interface_controller_force_update_clan_data(get_first_responding_controller());
}

void c_clan_options_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	s_format_text_item_table table[k_number_of_clan_options] =
	{
		{ _clan_option_invite_player, _string_id_add_clanmate_by_gamertag },
		{ _clan_option_message_clan, _string_id_message_spam_all_clanmates },
		{ _clan_option_invite_clan_to_game, _string_id_invite_spam_all_clanmates },
		{ _clan_option_leave_clan, _string_id_leave_clan }
	};
	format_text_item(item, skin, 0, table, k_number_of_clan_options);
}

void c_clan_options_list::item_selected(s_event_record *const &event_record, long const &datum_index)
{
	s_clan_option_datum *datum = static_cast<s_clan_option_datum *>(datum_try_and_get(m_list_data, datum_index));
	if (datum != NULL)
	{
		switch (datum->option)
		{
		case _clan_option_invite_player:
			{
				if (m_gamertag_buffer != NULL)
				{
					m_gamertag_buffer[0] = 0;
					virtual_keyboard_invoke(event_record->controller, _context_invite_clanmate_by_gamertag, m_gamertag_buffer, XONLINE_GAMERTAG_SIZE);
				}
			}
			break;

		case _clan_option_message_clan:
			{
				c_screen_widget_setup_parameters setup_parameters;
				if (m_clan_members_data != NULL && m_clan_members_data->actual_count > 0)
				{
					long count = 0;
					c_data_iterator<s_online_menu_clan_member_datum> iterator;
					s_online_menu_clan_member_datum *member_datum;
					iterator.begin(m_clan_members_data);
					while (count < m_maximum_spam_recipients && iterator.next())
					{
						member_datum = iterator.get_datum();
						if (member_datum->xuid.userid != 0 &&
							!TEST_BIT(member_datum->presence_flags, _online_presence_sent_clan_request_bit) &&
							!TEST_BIT(member_datum->presence_flags, _online_presence_received_clan_request_bit))
						{
							csmemcpy(&m_spam_recipients[count++], &member_datum->xuid, sizeof(s_xuid));
						}
					}

					if (count > 0)
					{
						setup_parameters.initialize(
							FLAG(event_record->controller),
							_user_interface_channel_gameshell_dialog,
							_console_window,
							c_screen_xbox_live_message_send::load_for_chatter);
						c_screen_xbox_live_message_send *screen = static_cast<c_screen_xbox_live_message_send *>(setup_parameters.load());
						if (screen != NULL)
						{
							screen->set_send_to_entire_clan_list(m_spam_recipients, count);
						}
					}
					else
					{
						user_interface_play_sound(_user_interface_sound_effect_error);
					}
				}
				else
				{
					user_interface_play_sound(_user_interface_sound_effect_error);
				}
			}
			break;

		case _clan_option_invite_clan_to_game:
			{
				c_screen_widget_setup_parameters setup_parameters;
				if (m_clan_members_data != NULL && m_clan_members_data->actual_count > 0)
				{
					if (user_interface_can_send_game_invite(event_record->controller))
					{
						long count = 0;
						c_data_iterator<s_online_menu_clan_member_datum> iterator;
						s_online_menu_clan_member_datum *member_datum;
						iterator.begin(m_clan_members_data);
						while (count < m_maximum_spam_recipients && iterator.next())
						{
							member_datum = iterator.get_datum();
							if (member_datum->xuid.userid != 0 &&
								!user_interface_network_player_is_in_squad(reinterpret_cast<s_player_identifier const *>(&member_datum->xuid)) &&
								!TEST_BIT(member_datum->presence_flags, _online_presence_sent_clan_request_bit) &&
								!TEST_BIT(member_datum->presence_flags, _online_presence_received_clan_request_bit) &&
								TEST_BIT(member_datum->presence_flags, _online_presence_online_bit))
							{
								csmemcpy(&m_spam_recipients[count++], &member_datum->xuid, sizeof(s_xuid));
							}
						}

						if (count > 0)
						{
							setup_parameters.initialize(
								FLAG(event_record->controller),
								_user_interface_channel_gameshell_dialog,
								_console_window,
								c_screen_xbox_live_message_send::load_for_game_invite);
							c_screen_xbox_live_message_send *screen = static_cast<c_screen_xbox_live_message_send *>(setup_parameters.load());
							if (screen != NULL)
							{
								screen->set_send_to_entire_clan_list(m_spam_recipients, count);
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

		case _clan_option_leave_clan:
			{
				s_online_clan clan;
				if (user_interface_controller_get_xbox_live_clan(event_record->controller, &clan))
				{
					bool last_member = (clan.member_count == 1);
					bool last_overlord = online_menu_is_last_overlord_in_clan(event_record->controller, &clan.xuid);
					if (last_member || !last_overlord)
					{
						display_confirmation_dialog(
							get_channel(),
							get_render_window(),
							FLAG(event_record->controller),
							leave_clan_callback,
							_ui_error_confirm_leave_clan);
					}
					else
					{
						display_error_dialog_ok(
							get_channel(),
							_ui_error_warning_last_overlord_cant_leave_clan,
							get_render_window(),
							FLAG(event_record->controller),
							NULL,
							NULL);
					}
				}
			}
			break;
		}
	}

	get_parent_screen()->transition_out();
}

/* ---------- private code */

static bool leave_clan_callback(e_controller_index controller_index)
{
	bool success = true;
	_XONLINE_USER account;
	s_online_clan clan;
	user_interface_controller_get_xbox_live_account(controller_index, &account);
	if (user_interface_controller_get_xbox_live_clan(controller_index, &clan))
	{
		s_xuid const *clan_xuid = &clan.xuid;
		s_xuid const *user_xuid = online_user_get_xuid(&account);
		long task_index = (clan.member_count > 1)
			? online_clan_remove(controller_index, clan_xuid, user_xuid)
			: online_clan_delete(controller_index, clan_xuid);
		if (task_index != NONE)
		{
			user_interface_display_task_progress_dialog(
				task_index,
				controller_index,
				online_generic_task_update_fuction_reload_online_menu_data_on_success,
				NULL,
				NULL);
		}
	}
	return success;
}
