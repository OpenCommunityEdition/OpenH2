/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "input/controllers.h"
#include "interface/screens/online_menu_player_data.h"
#include "interface/screens/screen_clan_member_privileges.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_online_y_menu_player_selected_list.h"
#include "interface/screens/screen_xbox_live_message_display.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_online.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "main/level_definitions.h"
#include "main/levels.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "networking/network_event.h"
#include "networking/network_game_definitions.h"
#include "networking/online/online.h"
#include "networking/online/online_clan_data_cache.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_clan_xbox.h"
#include "networking/online/online_friends_list_xbox.h"
#include "networking/online/online_messaging_xbox.h"
#include "networking/online/online_mute_list_xbox.h"
#include "networking/online/online_presence_xbox.h"
#include "networking/online/online_session_xbox.h"
#include "networking/online/online_task.h"
#include "networking/online/online_task_xbox.h"
#include "networking/online/online_xbox.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_qos.h"
#include "networking/transport/transport_security.h"
#include "saved_games/game_variant.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\interface\\screens\\screen_online_y_menu_player_selected_list.cpp"

enum
{
	k_status_text_widget_count = 8,
	k_qos_retry_interval_milliseconds = 60000,
	k_player_scroll_interval_milliseconds = 1000,
	k_qos_bandwidth_bps = 0x10000
};

enum e_player_selected_option
{
	_option_view_message = 0,
	_option_accept_friend_request,
	_option_decline_friend_request,
	_option_send_message,
	_option_join_squad,
	_option_join_game,
	_option_transfer_leadership,
	_option_send_feedback,
	_option_send_game_invite,
	_option_cancel_game_invite,
	_option_send_friend_request,
	_option_cancel_friend_request,
	_option_send_clan_request,
	_option_change_clan_privileges,
	_option_set_mute,
	_option_unset_mute,
	_option_boot_from_squad,
	_option_end_friendship,
	_option_boot_from_clan,
	_option_cancel_clan_request,
	k_player_selected_option_count
};

/* ---------- types */

struct s_player_selected_option_datum : s_datum_header
{
	short option;
};

/* ---------- prototypes */

static bool confirm_boot_clan_member_callback(e_controller_index controller_index);
static bool confirm_boot_player_callback(e_controller_index controller_index);

/* ---------- code */

c_online_menu_player_selected_list::c_online_menu_player_selected_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_option_selected_slot(this, &c_online_menu_player_selected_list::option_selected),
	m_selection_type(_player_selection_type_none),
	m_list_populated(false)
{
	m_list_data = user_interface_data_new_tracked(
		"Y-menu player selected list",
		k_player_selected_option_count,
		sizeof(s_player_selected_option_datum),
		THIS_FILE,
		50);
	match_assert(THIS_FILE, 51, m_list_data!=NULL);
	data_make_valid(m_list_data);
	connect(&m_item_selected_signal, &m_option_selected_slot);
}

void c_online_menu_player_selected_list::initialize(void)
{
	c_list_widget::initialize();
}

void c_online_menu_player_selected_list::update(void)
{
	c_list_widget::update();
	if (!m_list_populated &&
		!get_parent_screen()->screen_has_overlays() &&
		online_menu_friends_list_enumerated())
	{
		populate_list();
	}
}

void c_online_menu_player_selected_list::populate_list(void)
{
	e_controller_index user_controller = get_first_responding_controller();
	s_target_online_player target;
	user_interface_get_target_player(&target);

	_XONLINE_USER user;
	user_interface_controller_get_xbox_live_account(user_controller, &user);

	s_online_clan clan;
	s_clan_member local_clan_member_data;
	user_interface_controller_get_xbox_live_clan_member_data(user_controller, &local_clan_member_data);

	s_xuid const *online_player_xuid = user_interface_get_target_player_xuid(&target);
	if (online_player_xuid != NULL && XUID_VALID(*online_player_xuid))
	{
		data_delete_all(m_list_data);

		bool target_player_is_friend;
		bool target_player_is_clanmate;
		unsigned long presence_flags;
		unsigned long title_id;
		bool session_id_valid;
		online_user_get_useful_presence_info(online_player_xuid, &target_player_is_friend, &target_player_is_clanmate,
			&presence_flags, &title_id, &session_id_valid, NULL);

		bool target_player_has_friend_info = target.type == _target_online_player_type_online_friend;
		bool is_self = online_users_are_identical(online_player_xuid, online_user_get_xuid(&user), false);
		bool target_player_online = TEST_FLAG(presence_flags, _online_presence_online_bit);
		bool player_in_current_session = user_interface_networking_player_in_current_session(reinterpret_cast<s_player_identifier const *>(online_player_xuid));
		long target_player_index = user_interface_squad_get_player_index(reinterpret_cast<s_player_identifier const *>(online_player_xuid));
		bool player_in_same_squad = user_interface_network_player_is_in_squad(reinterpret_cast<s_player_identifier const *>(online_player_xuid));
		bool player_is_joinable = TEST_FLAG(presence_flags, _online_presence_joinable_bit) || player_in_current_session;
		bool can_join_target = target_player_online && session_id_valid && player_is_joinable && !is_self &&
			!player_in_same_squad && target_player_has_friend_info;
		bool can_join_online_squad = online_presence_title_id_is_same(title_id) && can_join_target;
		bool have_message = online_messages_received_from_user(user_controller, online_player_xuid, get_selection_type());
		bool muting_player = online_mutelist_controller_muting_player(user_controller, online_player_xuid);
		bool is_xbox_live_session = user_interface_squad_session_class_is_xbox_live();
		bool am_squad_leader = user_interface_squad_is_leader();
		bool local_squad_member = player_in_current_session && target_player_index != NONE &&
			user_interface_squad_is_local_player(target_player_index);

		bool have_clan = online_menu_get_clan(&clan);
		bool is_established_friend = target_player_is_friend &&
			!TEST_FLAG(presence_flags, _online_presence_sent_friend_request_bit) &&
			!TEST_FLAG(presence_flags, _online_presence_received_friend_request_bit);
		bool is_current_clan_member = target_player_is_clanmate &&
			!TEST_FLAG(presence_flags, _online_presence_sent_clan_request_bit) &&
			!TEST_FLAG(presence_flags, _online_presence_received_clan_request_bit);
		bool joining_is_allowed = user_interface_squad_is_joining_allowed();

		bool show_option_view_message = have_message;
		bool show_option_answer_friend_request = get_selection_type() == _player_selection_type_friend &&
			!online_messages_received_from_user_includes_friend_invite(user_controller, online_player_xuid) &&
			TEST_FLAG(presence_flags, _online_presence_received_friend_request_bit);
		bool show_option_send_message = (is_established_friend || is_current_clan_member) && !is_self;
		bool show_option_join_squad = can_join_online_squad && !is_self && joining_is_allowed;
		bool show_option_join_game = !show_option_join_squad && can_join_target && !is_self && joining_is_allowed;
		bool show_option_transfer_squad_leadership = am_squad_leader && player_in_same_squad && !local_squad_member;
		bool show_option_send_feedback = !is_self &&
			(get_selection_type() == _player_selection_type_player || get_selection_type() == _player_selection_type_pcr);
		bool show_option_send_game_invite = !player_in_same_squad && !is_self &&
			((get_selection_type() == _player_selection_type_pcr && player_in_current_session) ||
			 (get_selection_type() != _player_selection_type_player && show_option_send_message));
		bool show_option_cancel_game_invite = is_xbox_live_session && !is_self && TEST_FLAG(presence_flags, _online_presence_sent_game_invite_bit);
		bool show_option_send_friend_request = !target_player_is_friend && !is_self;
		bool show_option_cancel_friend_request = target_player_is_friend &&
			TEST_FLAG(presence_flags, _online_presence_sent_friend_request_bit) &&
			(get_selection_type() == _player_selection_type_friend || get_selection_type() == _player_selection_type_player);
		bool show_option_end_friendship = target_player_is_friend &&
			!TEST_FLAG(presence_flags, _online_presence_sent_friend_request_bit) &&
			!TEST_FLAG(presence_flags, _online_presence_received_friend_request_bit) &&
			get_selection_type() == _player_selection_type_friend;
		bool show_option_send_clan_request = have_clan && !target_player_is_clanmate && !is_self &&
			local_clan_member_data.properties.privilege_level >= _game_clan_privilege_level_member &&
			get_selection_type() != _player_selection_type_pcr && get_selection_type() != _player_selection_type_clanmate;
		bool show_option_cancel_clan_request = target_player_is_clanmate && !is_self &&
			TEST_FLAG(presence_flags, _online_presence_sent_clan_request_bit) &&
			get_selection_type() == _player_selection_type_clanmate;
		bool show_option_boot_from_clan = !show_option_cancel_clan_request && is_current_clan_member &&
			local_clan_member_data.properties.privilege_level >= _game_clan_privilege_level_staff && !is_self &&
			get_selection_type() == _player_selection_type_clanmate;
		bool show_option_change_clan_privileges = is_current_clan_member &&
			local_clan_member_data.properties.privilege_level >= _game_clan_privilege_level_staff && !is_self &&
			get_selection_type() == _player_selection_type_clanmate;
		bool show_option_mute = !muting_player && !is_self;
		bool show_option_unmute = muting_player && !is_self;
		bool show_option_boot_player = am_squad_leader && player_in_same_squad && !local_squad_member && user_interface_squad_is_booting_allowed();

		if (show_option_view_message)
		{
			DATUM_GET(m_list_data, datum_new(m_list_data), s_player_selected_option_datum)->option = _option_view_message;
		}
		if (show_option_answer_friend_request)
		{
			DATUM_GET(m_list_data, datum_new(m_list_data), s_player_selected_option_datum)->option = _option_accept_friend_request;
			DATUM_GET(m_list_data, datum_new(m_list_data), s_player_selected_option_datum)->option = _option_decline_friend_request;
		}
		if (show_option_send_message)
		{
			DATUM_GET(m_list_data, datum_new(m_list_data), s_player_selected_option_datum)->option = _option_send_message;
		}
		if (show_option_join_squad)
		{
			DATUM_GET(m_list_data, datum_new(m_list_data), s_player_selected_option_datum)->option = _option_join_squad;
		}
		if (show_option_join_game)
		{
			DATUM_GET(m_list_data, datum_new(m_list_data), s_player_selected_option_datum)->option = _option_join_game;
		}
		if (show_option_transfer_squad_leadership)
		{
			DATUM_GET(m_list_data, datum_new(m_list_data), s_player_selected_option_datum)->option = _option_transfer_leadership;
		}
		if (show_option_send_game_invite)
		{
			DATUM_GET(m_list_data, datum_new(m_list_data), s_player_selected_option_datum)->option = _option_send_game_invite;
		}
		if (show_option_cancel_game_invite)
		{
			DATUM_GET(m_list_data, datum_new(m_list_data), s_player_selected_option_datum)->option = _option_cancel_game_invite;
		}
		if (show_option_send_friend_request)
		{
			DATUM_GET(m_list_data, datum_new(m_list_data), s_player_selected_option_datum)->option = _option_send_friend_request;
		}
		if (show_option_cancel_friend_request)
		{
			DATUM_GET(m_list_data, datum_new(m_list_data), s_player_selected_option_datum)->option = _option_cancel_friend_request;
		}
		if (show_option_send_clan_request)
		{
			DATUM_GET(m_list_data, datum_new(m_list_data), s_player_selected_option_datum)->option = _option_send_clan_request;
		}
		if (show_option_change_clan_privileges)
		{
			DATUM_GET(m_list_data, datum_new(m_list_data), s_player_selected_option_datum)->option = _option_change_clan_privileges;
		}
		if (show_option_mute)
		{
			DATUM_GET(m_list_data, datum_new(m_list_data), s_player_selected_option_datum)->option = _option_set_mute;
		}
		if (show_option_unmute)
		{
			DATUM_GET(m_list_data, datum_new(m_list_data), s_player_selected_option_datum)->option = _option_unset_mute;
		}
		if (show_option_boot_player)
		{
			DATUM_GET(m_list_data, datum_new(m_list_data), s_player_selected_option_datum)->option = _option_boot_from_squad;
		}
		if (show_option_end_friendship)
		{
			DATUM_GET(m_list_data, datum_new(m_list_data), s_player_selected_option_datum)->option = _option_end_friendship;
		}
		if (show_option_boot_from_clan)
		{
			DATUM_GET(m_list_data, datum_new(m_list_data), s_player_selected_option_datum)->option = _option_boot_from_clan;
		}
		if (show_option_cancel_clan_request)
		{
			DATUM_GET(m_list_data, datum_new(m_list_data), s_player_selected_option_datum)->option = _option_cancel_clan_request;
		}
		if (show_option_send_feedback)
		{
			DATUM_GET(m_list_data, datum_new(m_list_data), s_player_selected_option_datum)->option = _option_send_feedback;
		}

		reset_list_item_indices();
	}
	else
	{
		error(_error_silent, "target player is not valid!");
	}

	m_list_populated = true;
}

void c_online_menu_player_selected_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	s_format_text_item_table table[k_player_selected_option_count] =
	{
		{ _option_view_message, _string_id_view_message },
		{ _option_accept_friend_request, _string_id_accept_friend_request },
		{ _option_decline_friend_request, _string_id_decline_friend_request },
		{ _option_send_message, _string_id_send_message },
		{ _option_join_squad, _string_id_join_squad },
		{ _option_join_game, _string_id_join_game },
		{ _option_transfer_leadership, _string_id_abdicate_leadership },
		{ _option_send_feedback, _string_id_send_feedback },
		{ _option_send_game_invite, _string_id_send_game_invite },
		{ _option_cancel_game_invite, _string_id_cancel_game_invite },
		{ _option_send_friend_request, _string_id_send_friend_request },
		{ _option_cancel_friend_request, _string_id_cancel_friend_request },
		{ _option_send_clan_request, _string_id_send_clan_request },
		{ _option_change_clan_privileges, _string_id_change_clan_privileges },
		{ _option_set_mute, _string_id_mute },
		{ _option_unset_mute, _string_id_unmute },
		{ _option_boot_from_squad, _string_id_boot_from_squad },
		{ _option_end_friendship, _string_id_remove_from_friends_list },
		{ _option_boot_from_clan, _string_id_remove_from_clan },
		{ _option_cancel_clan_request, _string_id_cancel_clan_request },
	};
	format_text_item(item, skin, 0, table, k_player_selected_option_count);
}

void c_online_menu_player_selected_list::option_selected(s_event_record * const &event_record, long const &datum_index)
{
	bool close_screen = true;
	if (datum_index != NONE)
	{
		s_player_selected_option_datum *datum = DATUM_GET(m_list_data, datum_index, s_player_selected_option_datum);
		switch (datum->option)
		{
		case _option_view_message:
			view_message(event_record, &close_screen);
			break;
		case _option_accept_friend_request:
			accept_friend_request(event_record, &close_screen);
			break;
		case _option_decline_friend_request:
			decline_friend_request(event_record, &close_screen);
			break;
		case _option_send_message:
			send_message(event_record, &close_screen);
			break;
		case _option_join_squad:
			join_squad(event_record, &close_screen);
			break;
		case _option_join_game:
			join_squad(event_record, &close_screen);
			break;
		case _option_transfer_leadership:
			transfer_squad_leadership(event_record, &close_screen);
			break;
		case _option_send_feedback:
			send_feedback(event_record, &close_screen);
			break;
		case _option_send_game_invite:
			send_game_invite(event_record, &close_screen);
			break;
		case _option_cancel_game_invite:
			cancel_game_invite(event_record, &close_screen);
			break;
		case _option_send_friend_request:
			send_friend_request(event_record, &close_screen);
			break;
		case _option_cancel_friend_request:
			cancel_friend_request(event_record, &close_screen);
			break;
		case _option_send_clan_request:
			send_clan_request(event_record, &close_screen);
			break;
		case _option_change_clan_privileges:
			change_clan_privileges(event_record, &close_screen);
			break;
		case _option_set_mute:
			set_mute(event_record, &close_screen);
			break;
		case _option_unset_mute:
			unset_mute(event_record, &close_screen);
			break;
		case _option_boot_from_squad:
			boot_from_squad(event_record, &close_screen);
			break;
		case _option_end_friendship:
			end_friendship(event_record, &close_screen);
			break;
		case _option_boot_from_clan:
			boot_from_clan(event_record, &close_screen);
			break;
		case _option_cancel_clan_request:
			cancel_clan_request(event_record, &close_screen);
			break;
		default:
			match_unreachable(THIS_FILE, 261);
		}
	}

	if (close_screen)
	{
		get_parent_screen()->transition_out();
	}
}

void c_online_menu_player_selected_list::send_message(s_event_record * const &event_record, bool *close_screen)
{
	send_message_to_target_online_user(event_record->controller, _message_type_chatter);
}

void c_online_menu_player_selected_list::accept_friend_request(s_event_record * const &event_record, bool *close_screen)
{
	accept_friend_request_from_target_online_player(event_record->controller);
}

void c_online_menu_player_selected_list::decline_friend_request(s_event_record * const &event_record, bool *close_screen)
{
	decline_friend_request_from_target_online_player(event_record->controller);
}

void c_online_menu_player_selected_list::view_message(s_event_record * const &event_record, bool *close_screen)
{
	c_screen_online_player_selected_dialog::view_message_internal(
		FLAG(event_record->controller),
		static_cast<c_screen_online_player_selected_dialog *>(get_parent())->get_selection_type());
}

bool c_online_menu_player_selected_list::confirm_quit_campaign_callback(e_controller_index controller_index)
{
	join_squad_of_target_online_user(controller_index);
	return true;
}

void c_online_menu_player_selected_list::join_squad(s_event_record * const &event_record, bool *close_screen)
{
	if (game_is_campaign())
	{
		display_error_dialog_ok_cancel(
			_user_interface_channel_game_error,
			_ui_error_confirm_quit_without_save,
			_console_window,
			FLAG(event_record->controller),
			&c_online_menu_player_selected_list::confirm_quit_campaign_callback,
			NULL,
			NULL);
	}
	else
	{
		join_squad_of_target_online_user(event_record->controller);
	}
}

void c_online_menu_player_selected_list::transfer_squad_leadership(s_event_record * const &event_record, bool *close_screen)
{
	s_target_online_player target_player;
	user_interface_get_target_player(&target_player);
	s_xuid const *target_xuid = user_interface_get_target_player_xuid(&target_player);
	if (target_xuid != NULL && user_interface_network_player_is_in_squad(reinterpret_cast<s_player_identifier const *>(target_xuid)))
	{
		long player_index = user_interface_squad_get_player_index(reinterpret_cast<s_player_identifier const *>(target_xuid));
		user_interface_squad_delegate_leadership(player_index);
	}
	*close_screen = true;
}

void c_online_menu_player_selected_list::send_feedback(s_event_record * const &event_record, bool *close_screen)
{
	display_feedback_interface_on_target_online_player(event_record->controller);
	*close_screen = false;
}

void c_online_menu_player_selected_list::send_game_invite(s_event_record * const &event_record, bool *close_screen)
{
	if (user_interface_can_send_game_invite(event_record->controller))
	{
		send_message_to_target_online_user(event_record->controller, _message_type_game_invite);
	}
}

void c_online_menu_player_selected_list::cancel_game_invite(s_event_record * const &event_record, bool *close_screen)
{
	cancel_game_invite_to_target_online_player(event_record->controller);
}

void c_online_menu_player_selected_list::send_friend_request(s_event_record * const &event_record, bool *close_screen)
{
	send_message_to_target_online_user(event_record->controller, _message_type_friend_request);
}

void c_online_menu_player_selected_list::cancel_friend_request(s_event_record * const &event_record, bool *close_screen)
{
	cancel_friend_request_to_target_online_player(event_record->controller);
}

void c_online_menu_player_selected_list::end_friendship(s_event_record * const &event_record, bool *close_screen)
{
	end_friendship_with_target_online_player(event_record->controller);
}

void c_online_menu_player_selected_list::send_clan_request(s_event_record * const &event_record, bool *close_screen)
{
	send_message_to_target_online_user(event_record->controller, _message_type_clan_request);
}

void c_online_menu_player_selected_list::boot_from_clan(s_event_record * const &event_record, bool *close_screen)
{
	display_error_dialog_ok_cancel(
		_user_interface_channel_gameshell_dialog,
		_ui_error_confirm_boot_clan_member,
		_console_window,
		FLAG(event_record->controller),
		confirm_boot_clan_member_callback,
		NULL,
		NULL);
}

static bool confirm_boot_clan_member_callback(e_controller_index controller_index)
{
	change_clan_member_privilege_level_for_target_online_user(controller_index, _game_clan_privilege_level_none);
	return true;
}

void c_online_menu_player_selected_list::cancel_clan_request(s_event_record * const &event_record, bool *close_screen)
{
	change_clan_member_privilege_level_for_target_online_user(event_record->controller, _game_clan_privilege_level_none);
}

void c_online_menu_player_selected_list::set_mute(s_event_record * const &event_record, bool *close_screen)
{
	s_target_online_player target_player;
	_XONLINE_MUTELISTUSER mute_user = { 0 };
	user_interface_get_target_player(&target_player);

#ifdef _XBOX
	switch (target_player.type)
	{
	case _target_online_player_type_online_user:
		mute_user.xuid = target_player.online_user.xuid;
		break;
	case _target_online_player_type_online_friend:
		mute_user.xuid = target_player.online_friend.xuid;
		break;
	default:
		match_unreachable(THIS_FILE, 448);
	}
#endif

	online_mutelist_add(event_record->controller, &mute_user);
	*close_screen = true;
}

void c_online_menu_player_selected_list::unset_mute(s_event_record * const &event_record, bool *close_screen)
{
	s_target_online_player target_player;
	_XONLINE_MUTELISTUSER mute_user = { 0 };
	user_interface_get_target_player(&target_player);
#ifdef _XBOX
	mute_user.xuid = target_player.online_user.xuid;
#endif
	online_mutelist_remove(event_record->controller, &mute_user);
	*close_screen = true;
}

void c_online_menu_player_selected_list::change_clan_privileges(s_event_record * const &event_record, bool *close_screen)
{
	c_screen_widget_setup_parameters parameters;
	parameters.initialize(FLAG(event_record->controller), _user_interface_channel_gameshell_dialog, _console_window, &c_screen_clan_member_privileges::load);
	parameters.load();
}

void c_online_menu_player_selected_list::boot_from_squad(s_event_record * const &event_record, bool *close_screen)
{
	display_error_dialog_ok_cancel(
		_user_interface_channel_gameshell_dialog,
		_ui_error_confirm_boot_player,
		_console_window,
		FLAG(event_record->controller),
		confirm_boot_player_callback,
		NULL,
		NULL);
}

static bool confirm_boot_player_callback(e_controller_index controller_index)
{
	s_target_online_player target_player;
	user_interface_get_target_player(&target_player);
	s_xuid const *target_xuid = user_interface_get_target_player_xuid(&target_player);
	if (target_xuid != NULL && user_interface_network_player_is_in_squad(reinterpret_cast<s_player_identifier const *>(target_xuid)))
	{
		long player_index = user_interface_squad_get_player_index(reinterpret_cast<s_player_identifier const *>(target_xuid));
		if (!user_interface_squad_boot_player(player_index))
		{
			error(_error_silent, "failed to boot selected player from our squad!");
			user_interface_play_sound(_user_interface_sound_effect_error);
		}
	}
	return true;
}

c_screen_online_player_selected_dialog::c_screen_online_player_selected_dialog(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_screen_with_menu(_screen_online_player_selected_dialog, channel, window_index, controller_mask, &m_list),
	m_list(controller_mask),
	m_find_friend_session_task(NONE),
	m_query_session_qos_index(NONE),
	m_player_scroll_offset(0),
	m_last_scroll_time(0),
	m_last_qos_time(0),
	m_squad_status_valid(false),
	m_player_online(false),
	m_player_is_friend_or_clanmate(false),
	m_player_is_in_session(false),
	m_selection_type(_player_selection_type_none)
{
	_XONLINE_USER user;
	user_interface_controller_get_xbox_live_account(get_first_responding_controller(), &user);
	user_interface_set_driving_online_menu_player(&user);

	if (!user_interface_active_on_channel_in_window(_user_interface_channel_online_menu, _console_window))
	{
		online_menu_initialize_friends_and_clan_data(get_first_responding_controller());
	}

	update_presence_state();
}

c_screen_widget *c_screen_online_player_selected_dialog::view_message_internal(long controller_mask, e_player_selection_type selection_type)
{
	c_screen_widget_setup_parameters parameters;
	parameters.initialize(static_cast<short>(controller_mask), _user_interface_channel_gameshell_dialog, _console_window, &c_screen_xbox_live_message_display::load);
	c_screen_xbox_live_message_display *screen = static_cast<c_screen_xbox_live_message_display *>(parameters.load());
	if (screen != NULL)
	{
		screen->set_selection_type(selection_type);
	}
	return screen;
}

c_screen_online_player_selected_dialog::~c_screen_online_player_selected_dialog(void)
{
	if (m_find_friend_session_task != NONE)
	{
		online_task_dispose(m_find_friend_session_task);
		m_find_friend_session_task = NONE;
	}

	if (m_query_session_qos_index != NONE)
	{
		transport_qos_delete(m_query_session_qos_index);
		m_query_session_qos_index = NONE;
	}

	if (!user_interface_active_on_channel_in_window(_user_interface_channel_online_menu, _console_window))
	{
		online_menu_dispose_friends_and_clan_data();
	}
}

void c_screen_online_player_selected_dialog::update_presence_state(void)
{
	m_player_online = false;
	m_player_is_friend_or_clanmate = false;

	s_target_online_player target_player;
	user_interface_get_target_player(&target_player);
	s_xuid const *target_xuid = user_interface_get_target_player_xuid(&target_player);
	if (target_xuid != NULL && XUID_VALID(*target_xuid))
	{
		bool is_friend;
		bool target_player_is_clanmate;
		unsigned long state_flags;
		unsigned long title_id;
		_XONLINE_FRIEND online_friend;
		online_user_get_useful_presence_info(target_xuid, &is_friend, &target_player_is_clanmate, &state_flags, &title_id, &m_player_is_in_session, &online_friend);

		if (!m_player_is_in_session)
		{
			m_squad_status_valid = false;
		}

		if (is_friend || target_player_is_clanmate)
		{
			bool friend_request_was_received = TEST_FLAG(state_flags, _online_presence_received_friend_request_bit);
			bool sent_friend_request = TEST_FLAG(state_flags, _online_presence_sent_friend_request_bit);
			bool received_clan_request = TEST_FLAG(state_flags, _online_presence_received_clan_request_bit);
			bool sent_clan_request = TEST_FLAG(state_flags, _online_presence_sent_clan_request_bit);

			bool is_established_friend = (is_friend && !sent_friend_request && !friend_request_was_received) ||
				(target_player_is_clanmate && !sent_clan_request && !received_clan_request);

			m_player_is_friend_or_clanmate = is_established_friend;
			m_player_online = is_established_friend && TEST_FLAG(state_flags, _online_presence_online_bit);

			target_player.online_friend = online_friend;
			target_player.type = _target_online_player_type_online_friend;
		}

		user_interface_set_target_player(&target_player, _clan_info_task_keep);
	}
}

void c_screen_online_player_selected_dialog::format_status_text_for_online_user(_XONLINE_FRIEND const *online_friend)
{
	c_static_wchar_string<256> status_string;
	c_static_wchar_string<256> format_string;
	c_static_wchar_string<256> title_string;

	unsigned long status_flags = online_buddylist_get_friend_presence_stats_flags(online_friend);
	c_text_widget *status_text_widget = try_and_get_nth_text_widget(2);
	online_buddylist_get_friend_current_title_name(online_friend, const_cast<wchar_t *>(title_string.get_string()), 256);

	if (title_string.length() > 0)
	{
		bool is_playing = TEST_FLAG(status_flags, _online_presence_playing_bit);
		if (is_playing)
		{
			get_string_by_string_id(_string_id_playing_in_other_game, &format_string);
			status_string.print(format_string.get_string(), title_string.get_string());
		}
		else
		{
			get_string_by_string_id(_string_id_online_in_other_game, &format_string);
			status_string.print(format_string.get_string(), title_string.get_string());
		}
	}
	else
	{
		get_string_by_string_id(_string_id_online_generic, &status_string);
	}

	if (status_text_widget != NULL)
	{
		status_text_widget->set_visible(true);
		status_text_widget->set_string(status_string);
	}
}

void c_screen_online_player_selected_dialog::format_status_text_for_online_mgs(_XONLINE_FRIEND const *online_friend, s_halo_state_data const *friend_state_data)
{
	c_text_widget *status_text = try_and_get_nth_text_widget(3);
	c_text_widget *time_text = try_and_get_nth_text_widget(4);
	c_static_wchar_string<256> status_string;
	c_static_wchar_string<256> temp_string;

	unsigned long status_flags = online_buddylist_get_friend_presence_stats_flags(online_friend);
	bool is_joinable = TEST_FLAG(status_flags, _online_presence_joinable_bit);

	format_status_text_for_online_user(online_friend);

	if (friend_state_data->player_state == _mgs_player_state_in_menu)
	{
		if (friend_state_data->party_state != _party_state_not_in_party)
		{
			get_string_by_string_id(_string_id_online_in_a_party, &status_string);
			switch (friend_state_data->party_state)
			{
			case _party_state_in_closed_party:
				get_string_by_string_id(_string_id_online_closed, &temp_string);
				status_string.append(temp_string);
				break;
			case _party_state_in_invite_only_party:
				get_string_by_string_id(_string_id_online_invite_only, &temp_string);
				status_string.append(temp_string);
				break;
			default:
				if (is_joinable)
				{
					get_string_by_string_id(_string_id_online_joinable, &temp_string);
					status_string.append(temp_string);
				}
				else
				{
					get_string_by_string_id(_string_id_online_not_joinable, &temp_string);
					status_string.append(temp_string);
				}
				break;
			}
		}
		else
		{
			get_string_by_string_id(_string_id_online_in_menu, &status_string);
			get_string_by_string_id(_string_id_online_not_joinable, &temp_string);
			status_string.append(temp_string);
		}
	}
	else if (friend_state_data->player_state == _mgs_player_state_solo_game)
	{
		get_string_by_string_id(_string_id_online_playing_campaign, &status_string);
		get_string_by_string_id(_string_id_online_not_joinable, &temp_string);
		status_string.append(temp_string);
	}
	else if (friend_state_data->game_state == _game_state_in_arranged_game)
	{
		get_string_by_string_id(_string_id_online_playing_party_game, &status_string);
		switch (friend_state_data->party_state)
		{
		case _party_state_in_closed_party:
			get_string_by_string_id(_string_id_online_closed, &temp_string);
			status_string.append(temp_string);
			break;
		case _party_state_in_invite_only_party:
			get_string_by_string_id(_string_id_online_invite_only, &temp_string);
			status_string.append(temp_string);
			break;
		default:
			if (is_joinable)
			{
				get_string_by_string_id(_string_id_online_joinable, &temp_string);
				status_string.append(temp_string);
			}
			else
			{
				get_string_by_string_id(_string_id_online_not_joinable, &temp_string);
				status_string.append(temp_string);
			}
			break;
		}
	}
	else if (friend_state_data->game_state == _game_state_in_ranked_game || friend_state_data->game_state == _game_state_in_unranked_game)
	{
		get_string_by_string_id(_string_id_online_in_matchmaking, &status_string);
		get_string_by_string_id(_string_id_online_not_joinable, &temp_string);
		status_string.append(temp_string);
	}
	else
	{
		get_string_by_string_id(_string_id_online_generic, &status_string);
	}

	if (status_text != NULL)
	{
		status_text->set_visible(true);
		status_text->set_string(status_string);
	}

	if (time_text != NULL && get_time_string(&status_string, friend_state_data))
	{
		time_text->set_visible(true);
		time_text->set_string(status_string);
	}
}

void c_screen_online_player_selected_dialog::format_status_text_for_online_halo(_XONLINE_FRIEND const *online_friend, s_halo_state_data const *friend_state_data)
{
	c_static_wchar_string<256> status_string;
	c_static_wchar_string<256> format_string;
	c_text_widget *status_text_array[k_status_text_widget_count];
	unsigned long current_text = 0;

	unsigned long status_flags = online_buddylist_get_friend_presence_stats_flags(online_friend);
	bool is_in_session = user_interface_networking_player_in_current_session(reinterpret_cast<s_player_identifier const *>(&online_friend->xuid));
	bool in_squad = user_interface_squad_exists() && user_interface_network_player_is_in_squad(reinterpret_cast<s_player_identifier const *>(&online_friend->xuid));
	long squad_slot_index = in_squad ? user_interface_squad_get_player_index(reinterpret_cast<s_player_identifier const *>(&online_friend->xuid)) : NONE;
	bool is_squad_leader = squad_slot_index != NONE && in_squad && user_interface_squad_is_player_leader(squad_slot_index);
	bool has_invite_received = TEST_FLAG(status_flags, _online_presence_received_game_invite_bit);
	unsigned long now = user_interface_milliseconds();

	for (unsigned long i = 0; i < k_status_text_widget_count; i++)
	{
		status_text_array[i] = try_and_get_nth_text_widget(i + 2);
		if (status_text_array[i] == NULL)
		{
			return;
		}
	}

	if (m_find_friend_session_task == NONE &&
		m_query_session_qos_index == NONE &&
		now - m_last_qos_time > k_qos_retry_interval_milliseconds &&
		m_player_is_in_session == true)
	{
		m_find_friend_session_task = online_session_find_friends_game_session(online_friend);
	}

	if (is_squad_leader)
	{
		status_text_array[current_text]->set_visible(true);
		status_text_array[current_text++]->set_string_from_string_id(_string_id_online_your_party_leader);
	}
	else if (in_squad)
	{
		status_text_array[current_text]->set_visible(true);
		status_text_array[current_text++]->set_string_from_string_id(_string_id_online_in_your_party);
	}
	else if (is_in_session)
	{
		status_text_array[current_text]->set_visible(true);
		status_text_array[current_text++]->set_string_from_string_id(_string_id_online_in_your_game);
	}
	else if (m_squad_status_valid && m_squad_status_data.life_cycle_state != _life_cycle_state_none)
	{
		bool campaign_game = m_squad_status_data.campaign_id != _campaign_id_none && m_squad_status_data.map_id != _map_id_none;
		string_id engine_strings[k_number_of_game_engine_types] =
		{
			_string_id_unknown,
			_string_id_ctf,
			_string_id_slayer,
			_string_id_oddball,
			_string_id_koth,
			_string_id_race,
			_string_id_headhunter,
			_string_id_juggernaut,
			_string_id_territories,
			_string_id_assault,
			_string_id_unknown,
		};

		if (m_squad_status_data.player_count > 0 && now - m_last_scroll_time > k_player_scroll_interval_milliseconds)
		{
			m_last_scroll_time = now;
			m_player_scroll_offset = (m_player_scroll_offset + 1) % m_squad_status_data.player_count;
		}

		if (m_squad_status_data.life_cycle_state == _life_cycle_state_pre_game)
		{
			if (m_squad_status_data.session_privacy_mode == _network_game_privacy_open || (m_squad_status_data.session_privacy_mode == _network_game_privacy_invitation_only && has_invite_received))
			{
				short open_slots = m_squad_status_data.open_public_slot_count + m_squad_status_data.open_private_slot_count;
				get_string_by_string_id(_string_id_in_open_pregame_lobby, &format_string);
				status_string.print(format_string.get_string(), open_slots);
			}
			else
			{
				short filled_slots = m_squad_status_data.current_private_players + m_squad_status_data.current_public_players;
				get_string_by_string_id(_string_id_in_closed_pregame_lobby, &format_string);
				status_string.print(format_string.get_string(), filled_slots);
			}
			status_text_array[current_text]->set_visible(true);
			status_text_array[current_text++]->set_string(status_string);
		}
		else if (m_squad_status_data.life_cycle_state == _life_cycle_state_start_game || m_squad_status_data.life_cycle_state == _life_cycle_state_in_game)
		{
			if (campaign_game)
			{
				get_string_by_string_id(_string_id_online_playing_campaign, &status_string);
			}
			else if (m_squad_status_data.session_privacy_mode == _network_game_privacy_open || (m_squad_status_data.session_privacy_mode == _network_game_privacy_invitation_only && has_invite_received))
			{
				short open_slots = m_squad_status_data.open_public_slot_count + m_squad_status_data.open_private_slot_count;
				get_string_by_string_id(_string_id_in_open_arranged_game, &format_string);
				status_string.print(format_string.get_string(), open_slots);
			}
			else
			{
				short filled_slots = m_squad_status_data.current_private_players + m_squad_status_data.current_public_players;
				get_string_by_string_id(_string_id_in_closed_arranged_game, &format_string);
				status_string.print(format_string.get_string(), filled_slots);
			}
			status_text_array[current_text]->set_visible(true);
			status_text_array[current_text++]->set_string(status_string);
		}
		else if (m_squad_status_data.life_cycle_state == _life_cycle_state_post_game || m_squad_status_data.life_cycle_state == _life_cycle_state_post_match)
		{
			if (m_squad_status_data.session_privacy_mode == _network_game_privacy_open || (m_squad_status_data.session_privacy_mode == _network_game_privacy_invitation_only && has_invite_received))
			{
				short open_slots = m_squad_status_data.open_public_slot_count + m_squad_status_data.open_private_slot_count;
				get_string_by_string_id(_string_id_in_open_postgame_lobby, &format_string);
				status_string.print(format_string.get_string(), open_slots);
			}
			else
			{
				short filled_slots = m_squad_status_data.current_private_players + m_squad_status_data.current_public_players;
				get_string_by_string_id(_string_id_in_closed_postgame_lobby, &format_string);
				status_string.print(format_string.get_string(), filled_slots);
			}
			status_text_array[current_text]->set_visible(true);
			status_text_array[current_text++]->set_string(status_string);
		}
		else if (m_squad_status_data.life_cycle_state == _life_cycle_state_joining)
		{
			get_string_by_string_id(_string_id_joining_a_game, &status_string);
			status_text_array[current_text]->set_visible(true);
			status_text_array[current_text++]->set_string(status_string);
		}
		else if (m_squad_status_data.life_cycle_state == _life_cycle_state_matchmaking)
		{
			short filled_slots = m_squad_status_data.current_private_players + m_squad_status_data.current_public_players;
			get_string_by_string_id(_string_id_searching_for_games, &format_string);
			status_string.print(format_string.get_string(), filled_slots);
			status_text_array[current_text]->set_visible(true);
			status_text_array[current_text++]->set_string(status_string);
		}
		else if (m_squad_status_data.life_cycle_state == _life_cycle_state_start_match || m_squad_status_data.life_cycle_state == _life_cycle_state_in_match)
		{
			short filled_slots = m_squad_status_data.current_private_players + m_squad_status_data.current_public_players;
			get_string_by_string_id(_string_id_playing_matchmade_game, &format_string);
			status_string.print(format_string.get_string(), filled_slots);
			status_text_array[current_text]->set_visible(true);
			status_text_array[current_text++]->set_string(status_string);
		}

		if (m_squad_status_data.life_cycle_state != _life_cycle_state_in_match &&
			m_squad_status_data.life_cycle_state != _life_cycle_state_in_game &&
			m_squad_status_data.network_game_type != _network_game_type_none)
		{
			if (campaign_game)
			{
				get_string_by_string_id(_string_id_game_type_coop, &status_string);
			}
			else if (m_squad_status_data.network_game_type == _network_game_type_custom_game)
			{
				get_string_by_string_id(_string_id_game_type_arranged, &status_string);
			}
			else if (m_squad_status_data.network_game_type == _network_game_type_clan)
			{
				get_string_by_string_id(_string_id_game_type_clan, &status_string);
			}
			else
			{
				get_string_by_string_id(_string_id_game_type_match, &status_string);
			}
			status_text_array[current_text]->set_visible(true);
			status_text_array[current_text++]->set_string(status_string);
		}

		if (m_squad_status_data.life_cycle_state == _life_cycle_state_in_match ||
			m_squad_status_data.life_cycle_state == _life_cycle_state_in_game ||
			m_squad_status_data.network_game_type == _network_game_type_custom_game)
		{
			if (m_squad_status_data.campaign_id != _campaign_id_none && m_squad_status_data.map_id != _map_id_none)
			{
				s_campaign_ui_level_definition const *level_definition = levels_get_ui_campaign_map(m_squad_status_data.campaign_id, m_squad_status_data.map_id);
				if (level_definition != NULL)
				{
					get_string_by_string_id(_string_id_map, &format_string);
					status_string.print(format_string.get_string(), campaign_ui_level_definition_get_name(level_definition));
					status_text_array[current_text]->set_visible(true);
					status_text_array[current_text++]->set_string(status_string);
				}
			}
			else if (m_squad_status_data.map_id != _map_id_none)
			{
				s_multiplayer_ui_level_definition const *level_definition = levels_get_multiplayer_ui_level(m_squad_status_data.map_id);
				if (level_definition != NULL)
				{
					get_string_by_string_id(_string_id_map, &format_string);
					status_string.print(format_string.get_string(), multiplayer_ui_level_definition_get_name(level_definition));
					status_text_array[current_text]->set_visible(true);
					status_text_array[current_text++]->set_string(status_string);
				}
			}
		}

		if (m_squad_status_data.game_engine_type != _game_engine_type_none)
		{
			c_static_wchar_string<256> engine_name;
			c_static_wchar_string<256> teams_string;
			get_string_by_string_id(_string_id_rule_type, &format_string);
			get_string_by_string_id(engine_strings[m_squad_status_data.game_engine_type], &engine_name);
			if (m_squad_status_data.game_has_teams)
			{
				get_string_by_string_id(_string_id_team, &teams_string);
			}
			else
			{
				get_string_by_string_id(_string_id_ffa, &teams_string);
			}
			status_string.print(format_string.get_string(), teams_string.get_string(), engine_name.get_string());
			status_text_array[current_text]->set_visible(true);
			status_text_array[current_text++]->set_string(status_string);
		}

		if (!campaign_game && (m_squad_status_data.life_cycle_state == _life_cycle_state_in_game || m_squad_status_data.life_cycle_state == _life_cycle_state_in_match))
		{
			long player_index = NONE;
			if (m_squad_status_data.game_timer_type == _game_engine_timer_remaining)
			{
				long minutes = m_squad_status_data.game_timer_seconds / 60;
				long seconds = m_squad_status_data.game_timer_seconds % 60;
				get_string_by_string_id(_string_id_round_time_remaining, &format_string);
				status_string.print(format_string.get_string(), minutes, seconds);
				status_text_array[current_text]->set_visible(true);
				status_text_array[current_text++]->set_string(status_string);
			}
			else if (m_squad_status_data.game_timer_type == _game_engine_timer_elapsed)
			{
				long minutes = m_squad_status_data.game_timer_seconds / 60;
				long seconds = m_squad_status_data.game_timer_seconds % 60;
				get_string_by_string_id(_string_id_round_time_elapsed, &format_string);
				status_string.print(format_string.get_string(), minutes, seconds);
				status_text_array[current_text]->set_visible(true);
				status_text_array[current_text++]->set_string(status_string);
			}

			for (long i = 0; i < m_squad_status_data.player_count; i++)
			{
				/* Original bug: always looks at the first player. */
				if (online_users_are_identical((s_xuid const *)&m_squad_status_data.player_identifiers[0], &online_friend->xuid, true))
				{
					player_index = i;
					break;
				}
			}

			if (player_index != NONE)
			{
				if (!m_squad_status_data.game_has_teams)
				{
					long high_score = 0;
					for (long i = 0; i < m_squad_status_data.player_count; i++)
					{
						if (i != player_index && m_squad_status_data.player_scores[i] > high_score)
						{
							high_score = m_squad_status_data.player_scores[i];
						}
					}
					get_string_by_string_id(_string_id_player_score, &format_string);
					status_string.print(format_string.get_string(), m_squad_status_data.player_scores[player_index], high_score);
					status_text_array[current_text]->set_visible(true);
					status_text_array[current_text++]->set_string(status_string);
				}
				else
				{
					long player_team = m_squad_status_data.player_teams[player_index];
					long high_score = 0;
					for (long i = 0; i < k_multiplayer_team_count; i++)
					{
						if (TEST_FLAG(m_squad_status_data.valid_team_mask, i) && i != player_team && m_squad_status_data.team_scores[i] > high_score)
						{
							high_score = m_squad_status_data.team_scores[i];
						}
					}
					get_string_by_string_id(_string_id_team_score, &format_string);
					status_string.print(format_string.get_string(), m_squad_status_data.team_scores[player_team], high_score);
					status_text_array[current_text]->set_visible(true);
					status_text_array[current_text++]->set_string(status_string);
				}
			}
		}

		if (k_status_text_widget_count - current_text >= static_cast<unsigned long>(m_squad_status_data.player_count))
		{
			m_player_scroll_offset = 0;
		}

		for (long i = 0; current_text < k_status_text_widget_count && i < m_squad_status_data.player_count; i++)
		{
			long index = (m_player_scroll_offset + i) % m_squad_status_data.player_count;
			get_string_by_string_id(_string_id_player_number_name, &format_string);
			status_string.print(format_string.get_string(), index + 1, m_squad_status_data.player_names[index]);
			status_text_array[current_text]->set_visible(true);
			status_text_array[current_text++]->set_string(status_string);
		}

		match_assert(THIS_FILE, 1207, current_text<=NUMBEROF(status_text_array));
	}
	else
	{
		format_status_text_for_online_mgs(online_friend, friend_state_data);
	}
}

bool c_screen_online_player_selected_dialog::get_time_string(c_static_wchar_string<256> *status_string, s_halo_state_data const *friend_state_data)
{
	c_static_wchar_string<256> format_string;
	bool success = false;

	match_assert(THIS_FILE, 1222, status_string!=NULL);
	match_assert(THIS_FILE, 1223, friend_state_data!=NULL);

	if (friend_state_data->elapsed_time > 0)
	{
		long minutes = friend_state_data->elapsed_time / 60;
		long sec = friend_state_data->elapsed_time % 60;
		get_string_by_string_id(_string_id_online_time_elapsed, &format_string);
		status_string->print(format_string.get_string(), minutes, sec);
		success = true;
	}
	else if (friend_state_data->remaining_time > 0)
	{
		long minutes = friend_state_data->remaining_time / 60;
		long sec = friend_state_data->remaining_time % 60;
		get_string_by_string_id(_string_id_online_time_remaining, &format_string);
		status_string->print(format_string.get_string(), minutes, sec);
		success = true;
	}

	return success;
}

void c_screen_online_player_selected_dialog::format_status_text_for_offline_user(void)
{
	c_text_widget *status_text = try_and_get_nth_text_widget(2);
	if (status_text != NULL)
	{
		status_text->set_visible(true);
		if (m_player_is_friend_or_clanmate)
		{
			status_text->set_string_from_string_id(_string_id_offline);
		}
		else
		{
			status_text->set_string_from_string_id(_string_id_status_unavailable);
		}
	}
}

void c_screen_online_player_selected_dialog::update(void)
{
	s_target_online_player player;
	s_xuid clan_xuid;
	wchar_t gamertag[XONLINE_GAMERTAG_SIZE];
	wchar_t clan_name[k_maximum_clan_name_length];
	c_static_wchar_string<256> header_string;
	c_static_wchar_string<256> format_string;

	if (!user_interface_active_on_channel_in_window(_user_interface_channel_online_menu, _console_window))
	{
		online_menu_update_friends_and_clan_data();
	}

	update_presence_state();

	user_interface_get_target_player(&player);
	s_xuid const *player_xuid = user_interface_get_target_player_xuid(&player);
	ascii_string_to_wchar_string(user_interface_get_target_player_gamertag(&player), gamertag, XONLINE_GAMERTAG_SIZE);

	if (g_clan_data_cache.get_clan_data(_clan_get_clan_data_query_if_necessary, player_xuid, clan_name, &clan_xuid) && clan_xuid.userid != 0)
	{
		user_interface_global_string_get(_string_id_player_gamertag_clan_format_string, &format_string);
		header_string.print(format_string.get_string(), gamertag, clan_name);
		m_header_text.set_string(header_string);
	}
	else
	{
		m_header_text.set_string(gamertag);
	}

	if (m_find_friend_session_task != NONE)
	{
		e_online_task_status status = online_task_get_status(m_find_friend_session_task);
		bool succeeded = false;
		bool dispose = true;

		switch (status)
		{
		case _online_task_in_progress:
			dispose = false;
			break;
		case _online_task_partial_results_available:
			dispose = false;
			break;
		case _online_task_complete_success:
			succeeded = true;
			break;
		}

		if (succeeded)
		{
			s_advertised_game_session session;
			if (online_session_found(m_find_friend_session_task, &session))
			{
				match_assert(THIS_FILE, 1327, m_query_session_qos_index==NONE);
				s_transport_qos_target target;
				target.id = session.id;
				target.key = session.key;
				target.address = session.host_address;
				m_query_session_qos_index = transport_qos_target_new(_transport_qos_type_probe_only, 1, &target, k_qos_bandwidth_bps);
				if (m_query_session_qos_index != NONE)
				{
					NETWORK_EVENT(_network_event_level_message, (
						"player_selected: find_online_friend succeeded, initiated qos to id/address %s/%s",
						transport_secure_identifier_get_string(&session.id),
						transport_secure_address_get_string(&session.host_address)));
				}
				else
				{
					NETWORK_EVENT(_network_event_level_message, ("player_selected: find_online_friend failed, could not initiate qos"));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_message, ("player_selected: find_online_friend failed, could not find session"));
			}
		}

		if (dispose)
		{
			online_task_dispose(m_find_friend_session_task);
			m_find_friend_session_task = NONE;
			NETWORK_EVENT(_network_event_level_message, ("player_selected: disposing find_online_friend task"));
		}
	}
	else if (m_query_session_qos_index != NONE && transport_qos_is_complete(m_query_session_qos_index))
	{
		s_transport_qos_result result;
		if (transport_qos_get_result(m_query_session_qos_index, 0, &result))
		{
			if (squad_status_decode_from_block(result.data_block_size, result.data_block, &m_squad_status_data))
			{
				NETWORK_EVENT(_network_event_level_message, ("player_selected: successfully found online friend"));
				m_squad_status_valid = true;
				m_last_qos_time = user_interface_milliseconds();
			}
			else
			{
				NETWORK_EVENT(_network_event_level_message, ("player_selected: failed to decode qos results"));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_message, ("player_selected: failed to qos friend session"));
		}
		transport_qos_delete(m_query_session_qos_index);
		m_query_session_qos_index = NONE;
	}

	for (long i = 0; i < k_status_text_widget_count; i++)
	{
		c_text_widget *text_widget = try_and_get_nth_text_widget(i + 2);
		if (text_widget != NULL)
		{
			text_widget->set_visible(false);
		}
	}

	if (m_player_online)
	{
		s_target_online_player target_player;
		user_interface_get_target_player(&target_player);
		s_halo_state_data state_data;
		bool playing_mgs = online_friend_is_playing_mgs_title(&target_player.online_friend, &state_data);
		if (online_presence_title_id_is_same(target_player.online_friend.dwTitleID))
		{
			format_status_text_for_online_halo(&target_player.online_friend, &state_data);
		}
		else if (playing_mgs)
		{
			format_status_text_for_online_mgs(&target_player.online_friend, &state_data);
		}
		else
		{
			format_status_text_for_online_user(&target_player.online_friend);
		}
	}
	else
	{
		format_status_text_for_offline_user();
	}

	c_user_interface_widget::update();
}

c_screen_widget *c_screen_online_player_selected_dialog::load_display_message_or_player_selected(c_screen_widget_setup_parameters *parameters, e_player_selection_type selection_type)
{
	e_controller_index controller;
	if (parameters->m_controller_mask & FLAG(_controller0))
	{
		controller = _controller0;
	}
	else if (parameters->m_controller_mask & FLAG(_controller1))
	{
		controller = _controller1;
	}
	else if (parameters->m_controller_mask & FLAG(_controller2))
	{
		controller = _controller2;
	}
	else if (parameters->m_controller_mask & FLAG(_controller3))
	{
		controller = _controller3;
	}

	s_target_online_player target_player;
	user_interface_get_target_player(&target_player);
	s_xuid const *target_xuid = user_interface_get_target_player_xuid(&target_player);
	c_screen_widget *screen;
	if (target_xuid != NULL &&
		XUID_VALID(*target_xuid) &&
		online_messages_received_from_user(controller, target_xuid, selection_type))
	{
		screen = view_message_internal(parameters->m_controller_mask, selection_type);
	}
	else
	{
		screen = UI_NEW(THIS_FILE, 1463)
			c_screen_online_player_selected_dialog(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
		if (screen != NULL)
		{
			screen->set_allocated(true);
			user_interface_advance_to_screen(screen, parameters);
			static_cast<c_screen_online_player_selected_dialog *>(screen)->set_selection_type(selection_type);
		}
	}
	return screen;
}

c_screen_widget *c_screen_online_player_selected_dialog::load(c_screen_widget_setup_parameters *parameters)
{
	return load_internal(parameters, _player_selection_type_none);
}

c_screen_widget *c_screen_online_player_selected_dialog::load_friend(c_screen_widget_setup_parameters *parameters)
{
	return load_internal(parameters, _player_selection_type_friend);
}

c_screen_widget *c_screen_online_player_selected_dialog::load_clanmate(c_screen_widget_setup_parameters *parameters)
{
	return load_internal(parameters, _player_selection_type_clanmate);
}

c_screen_widget *c_screen_online_player_selected_dialog::load_player(c_screen_widget_setup_parameters *parameters)
{
	return load_internal(parameters, _player_selection_type_player);
}

c_screen_widget *c_screen_online_player_selected_dialog::load_pcr(c_screen_widget_setup_parameters *parameters)
{
	return load_internal(parameters, _player_selection_type_pcr);
}

c_screen_widget *c_screen_online_player_selected_dialog::load_internal(c_screen_widget_setup_parameters *parameters, e_player_selection_type selection_type)
{
	c_screen_online_player_selected_dialog *screen = UI_NEW(THIS_FILE, 1514)
		c_screen_online_player_selected_dialog(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	if (screen != NULL)
	{
		screen->set_allocated(true);
		user_interface_advance_to_screen(screen, parameters);
		screen->set_selection_type(selection_type);
	}
	return screen;
}

c_screen_widget *c_screen_online_player_selected_dialog::load_display_message_or_player_selected_friend(c_screen_widget_setup_parameters *parameters)
{
	return load_display_message_or_player_selected(parameters, _player_selection_type_friend);
}

c_screen_widget *c_screen_online_player_selected_dialog::load_display_message_or_player_selected_clanmate(c_screen_widget_setup_parameters *parameters)
{
	return load_display_message_or_player_selected(parameters, _player_selection_type_clanmate);
}

c_screen_widget *c_screen_online_player_selected_dialog::load_display_message_or_player_selected_player(c_screen_widget_setup_parameters *parameters)
{
	return load_display_message_or_player_selected(parameters, _player_selection_type_player);
}

c_screen_widget *c_screen_online_player_selected_dialog::load_display_message_or_player_selected_pcr(c_screen_widget_setup_parameters *parameters)
{
	return load_display_message_or_player_selected(parameters, _player_selection_type_pcr);
}

c_screen_widget *(*c_screen_online_player_selected_dialog::get_load_function(void))(c_screen_widget_setup_parameters *)
{
	c_screen_widget *(*load_function)(c_screen_widget_setup_parameters *) = &c_screen_online_player_selected_dialog::load;
	switch (m_selection_type)
	{
	case _player_selection_type_friend:
		load_function = &c_screen_online_player_selected_dialog::load_display_message_or_player_selected_friend;
		break;
	case _player_selection_type_clanmate:
		load_function = &c_screen_online_player_selected_dialog::load_display_message_or_player_selected_clanmate;
		break;
	case _player_selection_type_player:
		load_function = &c_screen_online_player_selected_dialog::load_display_message_or_player_selected_player;
		break;
	case _player_selection_type_pcr:
		load_function = &c_screen_online_player_selected_dialog::load_display_message_or_player_selected_pcr;
		break;
	}
	return load_function;
}
