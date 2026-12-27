/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "game/multiplayer_game_hopper_file.h"
#include "game/scenarios_online_signatures.h"
#include "generated/matchmaking_dialog_text.inl"
#include "input/controllers.h"
#include "interface/screens/generic_online_task_process.h"
#include "interface/screens/online_menu_player_data.h"
#include "interface/screens/screen_delegate_squad_leader.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_live_feedback_dialog.h"
#include "interface/screens/screen_multiple_choice_dialog.h"
#include "interface/screens/screen_postgame_statistics.h"
#include "interface/screens/screen_xbox_live_message_send.h"
#include "interface/screens/screen_xbox_live_task_progress_dialog.h"
#include "interface/user_interface.h"
#include "interface/user_interface_banned_players_file.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_online.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_window.h"
#include "main/console.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/network_game_definitions.h"
#include "networking/online/online.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_clan_xbox.h"
#include "networking/online/online_error.h"
#include "networking/online/online_friends_list_xbox.h"
#include "networking/online/online_messaging_xbox.h"
#include "networking/online/online_presence_xbox.h"
#include "networking/online/online_task.h"
#include "networking/online/online_task_xbox.h"
#include "networking/online/online_xbox.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\interface\\user_interface_online.cpp"

/* ---------- prototypes */

extern "C" long __stdcall XOnlineFriendsJoinGame(dword dwUserIndex, _XONLINE_FRIEND const *pFriend);

void accept_clan_request_from_target_online_user_without_verification(e_controller_index controller_index);
static void confirm_accept_cross_game_invite(e_controller_index controller_index);
static bool end_friendship_callback(e_controller_index controller_index);
static void warn_must_leave_matchmaking_before_joining(e_controller_index controller_index);
static void warn_about_leaving_party_upon_squad_join(e_controller_index controller_index);
static bool leaving_party_upon_squad_join_item_selection_callback(e_controller_index controller_index, short selected_index);
static void warn_about_bringing_party_upon_squad_join(e_controller_index controller_index);
static bool bringing_party_upon_squad_join_item_selection_callback(e_controller_index controller_index, short selected_index);
static bool join_clan_leave_current_clan_first_callback(e_controller_index controller_index);
static void terminate_clan_membership_for_self_and_accept_clan_request_callback(c_screen_xbox_live_task_progress_dialog *dialog);
static bool confirmed_promotion_of_target_player_to_clan_superuser(e_controller_index controller_index);
static void delete_pending_messages_from_target_player(e_controller_index controller_index);
static bool matchmaking_files_ready();
static bool matchmaking_files_downloading();
static bool matchmaking_files_dialog_update(c_screen_error_dialog *dialog, e_ui_error error_code);

/* ---------- code */

void send_message_to_target_online_user(e_controller_index controller_index, e_online_message_type message_type)
{
	c_screen_widget_setup_parameters setup_parameters;
	setup_parameters.initialize(
		FLAG(controller_index),
		_user_interface_channel_gameshell_dialog,
		_console_window,
		NULL);

	switch (message_type)
	{
	case _message_type_friend_request:
		setup_parameters.m_load_function = c_screen_xbox_live_message_send::load_for_friend_request;
		break;
	case _message_type_clan_request:
		setup_parameters.m_load_function = c_screen_xbox_live_message_send::load_for_clan_request;
		break;
	case _message_type_game_invite:
		setup_parameters.m_load_function = c_screen_xbox_live_message_send::load_for_game_invite;
		break;
	case _message_type_chatter:
		setup_parameters.m_load_function = c_screen_xbox_live_message_send::load_for_chatter;
		break;
	}

	if (setup_parameters.m_load_function != NULL)
	{
		setup_parameters.load();
	}
}

void join_squad_of_target_online_user(e_controller_index controller_index)
{
	join_squad_of_target_online_user_from_state(controller_index, _join_friend_game_session_state_initial);
}

void join_squad_of_target_online_user_from_state(e_controller_index controller_index, e_join_friend_game_session_state state)
{
	s_target_online_player target_player;
	user_interface_get_target_player(&target_player);

	if (target_player.type == _target_online_player_type_online_friend)
	{
		user_interface_set_target_player_joining_game(true);
		user_interface_initiate_join_to_online_friend_game_session(&target_player.online_friend, controller_index, state);
	}
	else
	{
		error(_error_silent, "can only join the squad of a friend");
	}
}

void display_feedback_interface_on_target_online_player(e_controller_index controller_index)
{
	c_screen_widget_setup_parameters setup_parameters;
	setup_parameters.initialize(
		FLAG(controller_index),
		_user_interface_channel_gameshell_dialog,
		_console_window,
		c_live_feedback_dialog::load_for_player);
	setup_parameters.load();
}

void display_feedback_interface_on_target_players_message(e_controller_index controller_index)
{
	c_screen_widget_setup_parameters setup_parameters;
	setup_parameters.initialize(
		FLAG(controller_index),
		_user_interface_channel_gameshell_dialog,
		_console_window,
		c_live_feedback_dialog::load_for_message);
	setup_parameters.load();
}

void accept_game_invite_from_target_online_player(
	e_controller_index controller_index,
	s_message_summary const *message,
	unsigned __int64 session_id)
{
	s_target_online_player target_player;
	user_interface_set_target_player_joining_game(false);
	user_interface_get_target_player(&target_player);

	switch (target_player.type)
	{
	case _target_online_player_type_online_user:
		if (message != NULL && session_id != 0)
		{
			_XONLINE_FRIEND online_friend;
			online_build_online_friend_from_online_user(&online_friend, &target_player.online_user);
			online_friend.dwFriendState |= XONLINE_FRIENDSTATE_FLAG_RECEIVEDINVITE;
			online_friend.dwFriendState |= XONLINE_FRIENDSTATE_FLAG_ONLINE;
			target_player.online_friend = online_friend;
			target_player.type = _target_online_player_type_online_friend;
			csmemcpy(&target_player.online_friend.sessionID, &session_id, sizeof(session_id));
			target_player.online_friend.dwTitleID = message->title_id;
			csmemcpy(&target_player.online_friend.gameinviteTime, &message->sent_time, sizeof(target_player.online_friend.gameinviteTime));
			message = NULL;
			online_respond_to_game_invitation(controller_index, &target_player.online_friend, _invitation_response_accept);
			target_player.online_friend.dwFriendState = XONLINE_FRIENDSTATE_FLAG_ONLINE;
			user_interface_set_target_player(&target_player, _clan_info_task_clear);
		}
		else
		{
			error(_error_silent, "invalid parameters passed to accept_game_invite_from_target_online_player");
			return;
		}
		/* fall through */

	case _target_online_player_type_online_friend:
		if (message != NULL && session_id != 0)
		{
			csmemcpy(&target_player.online_friend.sessionID, &session_id, sizeof(session_id));
			target_player.online_friend.dwTitleID = message->title_id;
			csmemcpy(&target_player.online_friend.gameinviteTime, &message->sent_time, sizeof(target_player.online_friend.gameinviteTime));
			user_interface_set_target_player(&target_player, _clan_info_task_clear);
		}
		user_interface_initiate_join_to_online_friend_game_session(
			&target_player.online_friend,
			controller_index,
			_join_friend_game_session_state_initial);
		break;

	default:
		match_unreachable(THIS_FILE, 224);
		break;
	}
}

void decline_game_invite_from_target_online_player(
	e_controller_index controller_index,
	s_message_summary const *message,
	unsigned __int64 session_id)
{
	s_target_online_player target_player;
	user_interface_get_target_player(&target_player);

	switch (target_player.type)
	{
	case _target_online_player_type_online_user:
		if (message != NULL && session_id != 0)
		{
			_XONLINE_FRIEND online_friend;
			online_build_online_friend_from_online_user(&online_friend, &target_player.online_user);
			csmemcpy(&online_friend.sessionID, &session_id, sizeof(session_id));
			online_friend.dwTitleID = message->title_id;
			csmemcpy(&online_friend.gameinviteTime, &message->sent_time, sizeof(online_friend.gameinviteTime));
			online_friend.dwFriendState |= XONLINE_FRIENDSTATE_FLAG_RECEIVEDINVITE;
			online_friend.dwFriendState |= XONLINE_FRIENDSTATE_FLAG_ONLINE;
			target_player.online_friend = online_friend;
			target_player.type = _target_online_player_type_online_friend;
			online_respond_to_game_invitation(controller_index, &target_player.online_friend, _invitation_response_decline);
		}
		else
		{
			error(_error_silent, "invalid parameters passed to decline_game_invite_from_target_online_player");
		}
		break;

	case _target_online_player_type_online_friend:
		console_printf("declining invitation to join %s's game...", user_interface_get_target_player_gamertag(&target_player));
		if (message != NULL && session_id != 0)
		{
			target_player.online_friend.dwFriendState |= XONLINE_FRIENDSTATE_FLAG_RECEIVEDINVITE;
			csmemcpy(&target_player.online_friend.sessionID, &session_id, sizeof(session_id));
			target_player.online_friend.dwTitleID = message->title_id;
			csmemcpy(&target_player.online_friend.gameinviteTime, &message->sent_time, sizeof(target_player.online_friend.gameinviteTime));
			online_respond_to_game_invitation(controller_index, &target_player.online_friend, _invitation_response_decline);
		}
		else
		{
			online_respond_to_friend_game_invitation(controller_index, &target_player.online_friend, _invitation_response_decline);
		}
		break;

	default:
		match_unreachable(THIS_FILE, 295);
		break;
	}
}

void cancel_game_invite_to_target_online_player(e_controller_index controller_index)
{
	s_target_online_player target_player;
	user_interface_get_target_player(&target_player);

	switch (target_player.type)
	{
	case _target_online_player_type_online_user:
		{
			_XONLINE_FRIEND online_friend;
			online_build_online_friend_from_online_user(&online_friend, &target_player.online_user);
			online_friend.dwFriendState |= XONLINE_FRIENDSTATE_FLAG_SENTINVITE;
			target_player.online_friend = online_friend;
			target_player.type = _target_online_player_type_online_friend;
		}
		/* fall through */

	case _target_online_player_type_online_friend:
		console_printf("cancelling invitation for %s", user_interface_get_target_player_gamertag(&target_player));
		online_cancel_game_invitation(controller_index, &target_player.online_friend);
		break;

	default:
		match_unreachable(THIS_FILE, 329);
		break;
	}
}

void accept_friend_request_from_target_online_player(e_controller_index controller_index)
{
	s_target_online_player target_player;
	_XONLINE_FRIEND online_friend;
	user_interface_get_target_player(&target_player);

	switch (target_player.type)
	{
	case _target_online_player_type_online_friend:
		csmemcpy(&online_friend, &target_player.online_friend, sizeof(online_friend));
		break;

	case _target_online_player_type_online_user:
		online_build_online_friend_from_online_user(&online_friend, &target_player.online_user);
		break;

	default:
		match_unreachable(THIS_FILE, 351);
		break;
	}

	console_printf("accepted friend request from %s", user_interface_get_target_player_gamertag(&target_player));
	online_buddylist_answer_request(controller_index, &online_friend, _online_peer_reply_yes);
}

void decline_friend_request_from_target_online_player(e_controller_index controller_index)
{
	s_target_online_player target_player;
	_XONLINE_FRIEND online_friend;
	user_interface_get_target_player(&target_player);

	switch (target_player.type)
	{
	case _target_online_player_type_online_friend:
		csmemcpy(&online_friend, &target_player.online_friend, sizeof(online_friend));
		break;

	case _target_online_player_type_online_user:
		online_build_online_friend_from_online_user(&online_friend, &target_player.online_user);
		break;

	default:
		match_unreachable(THIS_FILE, 376);
		break;
	}

	console_printf("declined friend request from %s", user_interface_get_target_player_gamertag(&target_player));
	online_buddylist_answer_request(controller_index, &online_friend, _online_peer_reply_no);
}

void decline_and_block_friend_request_from_target_online_player(e_controller_index controller_index)
{
	s_target_online_player target_player;
	_XONLINE_FRIEND online_friend;
	user_interface_get_target_player(&target_player);

	switch (target_player.type)
	{
	case _target_online_player_type_online_friend:
		csmemcpy(&online_friend, &target_player.online_friend, sizeof(online_friend));
		break;

	case _target_online_player_type_online_user:
		online_build_online_friend_from_online_user(&online_friend, &target_player.online_user);
		break;

	default:
		match_unreachable(THIS_FILE, 401);
		break;
	}

	console_printf("declined & blocked friend request from %s", user_interface_get_target_player_gamertag(&target_player));
	online_buddylist_answer_request(controller_index, &online_friend, _online_peer_reply_never);
}

void cancel_friend_request_to_target_online_player(e_controller_index controller_index)
{
	s_target_online_player target_player;
	_XONLINE_FRIEND online_friend;
	user_interface_get_target_player(&target_player);

	switch (target_player.type)
	{
	case _target_online_player_type_online_friend:
		csmemcpy(&online_friend, &target_player.online_friend, sizeof(online_friend));
		break;

	case _target_online_player_type_online_user:
		online_build_online_friend_from_online_user(&online_friend, &target_player.online_user);
		break;

	default:
		match_unreachable(THIS_FILE, 426);
		break;
	}

	console_printf("canceled friend request to %s", user_interface_get_target_player_gamertag(&target_player));
	online_buddylist_remove(controller_index, &online_friend);
}

void end_friendship_with_target_online_player(e_controller_index controller_index)
{
	display_confirmation_dialog(
		_user_interface_channel_gameshell_dialog,
		_console_window,
		FLAG(controller_index),
		end_friendship_callback,
		_ui_error_confirm_confirm_friend_removal);
}

void accept_clan_request_from_target_online_user(e_controller_index controller_index)
{
	s_online_clan clan;
	bool has_clan = online_menu_get_clan(&clan);

	if (has_clan)
	{
		bool only_member = clan.member_count == 1;
		bool is_last_overlord = online_menu_is_last_overlord_in_clan(controller_index, &clan.xuid);

		if (only_member || !is_last_overlord)
		{
			display_confirmation_dialog(
				_user_interface_channel_game_error,
				_console_window,
				FLAG(controller_index),
				join_clan_leave_current_clan_first_callback,
				_ui_error_confirm_leave_clan);
		}
		else
		{
			display_error_dialog_ok(
				_user_interface_channel_game_error,
				_ui_error_warning_last_overlord_cant_leave_clan,
				_console_window,
				FLAG(controller_index),
				NULL,
				NULL);
		}
	}
	else
	{
		accept_clan_request_from_target_online_user_without_verification(controller_index);
	}
}

void accept_clan_request_from_target_online_user_without_verification(e_controller_index controller_index)
{
	s_xuid const *xuid = user_interface_get_join_or_leave_clan_xuid();

	if (xuid != NULL && xuid->userid != 0)
	{
		long task_index = online_clan_answer_membership_request(controller_index, xuid, _online_peer_reply_yes);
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
}

void decline_clan_request_from_target_online_user(e_controller_index controller_index)
{
	s_xuid const *xuid = user_interface_get_join_or_leave_clan_xuid();

	if (xuid != NULL && xuid->userid != 0)
	{
		long task_index = online_clan_answer_membership_request(controller_index, xuid, _online_peer_reply_no);
		if (task_index != NONE)
		{
			user_interface_display_task_progress_dialog(
				task_index,
				controller_index,
				online_generic_task_update_fuction_update_online_menu_data_on_success,
				NULL,
				NULL);
		}
	}
}

void decline_and_block_clan_request_from_target_online_user(e_controller_index controller_index)
{
	s_xuid const *xuid = user_interface_get_join_or_leave_clan_xuid();

	if (xuid != NULL && xuid->userid != 0)
	{
		long task_index = online_clan_answer_membership_request(controller_index, xuid, _online_peer_reply_never);
		if (task_index != NONE)
		{
			user_interface_display_task_progress_dialog(
				task_index,
				controller_index,
				online_generic_task_update_fuction_update_online_menu_data_on_success,
				NULL,
				NULL);
		}
	}
}

void cancel_clan_request_to_target_online_user(e_controller_index controller_index)
{
	s_target_online_player target_player;
	user_interface_get_target_player(&target_player);
	s_xuid const *target_xuid = user_interface_get_target_player_xuid(&target_player);

	if (target_xuid != NULL && target_xuid->userid != 0)
	{
		s_online_clan clan;
		if (online_menu_get_clan(&clan))
		{
			long task_index = online_clan_remove(controller_index, &clan.xuid, target_xuid);
			if (task_index != NONE)
			{
				user_interface_display_task_progress_dialog(
					task_index,
					controller_index,
					online_generic_task_update_fuction_update_online_menu_data_on_success,
					NULL,
					NULL);
			}
		}
		else
		{
			error(_error_silent, "tried to cancel a clan invite, but we have no clan?!");
		}
	}
	else
	{
		error(_error_silent, "target player xuid invalid");
	}
}

void change_clan_member_privilege_level_for_target_online_user(
	e_controller_index controller_index,
	e_game_clan_privilege_level new_level)
{
	s_online_clan self_clan;
	bool has_clan = online_menu_get_clan(&self_clan);

	if (has_clan)
	{
		s_xuid const *target_xuid;
		bool have_session;
		bool clan_join_requested = false;
		dword friend_flags;
		char const *str_gamertag;
		s_target_online_player target_player;
		e_game_clan_privilege_level my_privilege;
		s_clan_member member_info_target;
		s_online_clan target_clan;
		user_interface_get_target_player(&target_player);
		target_xuid = user_interface_get_target_player_xuid(&target_player);
		str_gamertag = user_interface_get_target_player_gamertag(&target_player);
		user_interface_get_target_player_clan(&target_clan, &member_info_target);
		bool member_known = member_info_target.xuid.userid != 0;
		bool in_friends_list;
		bool clanmate;
		dword title_id;

		online_user_get_useful_presence_info(target_xuid, &in_friends_list, &clanmate, &friend_flags, &title_id, &have_session, NULL);
		clan_join_requested = TEST_BIT(friend_flags, _online_presence_sent_clan_request_bit);

		if (!member_known && clan_join_requested)
		{
			csmemcpy(&member_info_target.xuid, target_xuid, sizeof(s_xuid));
			csstrnzcpy(member_info_target.gamertag, str_gamertag, sizeof(member_info_target.gamertag));
			member_known = true;
		}

		if (member_known)
		{
			s_clan_member my_member;
			user_interface_controller_get_xbox_live_clan_member_data(controller_index, &my_member);
			my_privilege = my_member.properties.privilege_level;
			e_game_clan_privilege_level target_privilege = member_info_target.properties.privilege_level;

			if (target_xuid != NULL && target_xuid->userid != 0)
			{
				if (clan_join_requested || my_member.properties.privilege_level >= _game_clan_privilege_level_staff)
				{
					if (clan_join_requested || my_privilege > target_privilege)
					{
						if (new_level == _game_clan_privilege_level_none)
						{
							long remove_task_index = online_clan_remove(controller_index, &self_clan.xuid, target_xuid);
							if (remove_task_index != NONE)
							{
								user_interface_display_task_progress_dialog(
									remove_task_index,
									controller_index,
									online_generic_task_update_fuction_update_online_menu_data_on_success,
									NULL,
									NULL);
							}
						}
						else if (new_level <= my_privilege)
						{
							if (new_level == _game_clan_privilege_level_overlord)
							{
								display_confirmation_dialog(
									_user_interface_channel_gameshell_dialog,
									_console_window,
									FLAG(controller_index),
									confirmed_promotion_of_target_player_to_clan_superuser,
									_ui_error_confirm_promotion_to_superuser);
							}
							else
							{
								member_info_target.properties.privilege_level = new_level;
								long set_task_index = online_clan_member_set_details(controller_index, &self_clan.xuid, &member_info_target);
								if (set_task_index != NONE)
								{
									user_interface_display_task_progress_dialog(
										set_task_index,
										controller_index,
										online_generic_task_update_fuction_update_online_menu_data_on_success,
										NULL,
										NULL);
								}
							}
						}
						else
						{
							display_error_dialog_ok(
								_user_interface_channel_game_error,
								_ui_error_teams_insufficient_privileges,
								_console_window,
								FLAG(controller_index),
								NULL,
								NULL);
						}
					}
					else
					{
						display_error_dialog_ok(
							_user_interface_channel_game_error,
							_ui_error_teams_insufficient_privileges,
							_console_window,
							FLAG(controller_index),
							NULL,
							NULL);
					}
				}
				else
				{
					display_error_dialog_ok(
						_user_interface_channel_game_error,
						_ui_error_teams_insufficient_privileges,
						_console_window,
						FLAG(controller_index),
						NULL,
						NULL);
				}
			}
			else
			{
				display_error_dialog_ok(
					_user_interface_channel_game_error,
					_ui_error_teams_not_a_member,
					_console_window,
					FLAG(controller_index),
					NULL,
					NULL);
			}
		}
		else
		{
			display_error_dialog_ok(
				_user_interface_channel_game_error,
				_ui_error_teams_cannot_set_privileges_on_member_whose_data_not_known,
				_console_window,
				FLAG(controller_index),
				NULL,
				NULL);
		}
	}
	else
	{
		display_error_dialog_ok(
			_user_interface_channel_game_error,
			_ui_error_teams_not_a_member,
			_console_window,
			FLAG(controller_index),
			NULL,
			NULL);
	}
}

void terminate_clan_membership_for_self_and_accept_clan_request(e_controller_index controller_index)
{
	s_online_clan clan;
	_XONLINE_USER account;
	user_interface_controller_get_xbox_live_account(controller_index, &account);

	if (account.xuid.userid != 0 &&
		account.szGamertag[0] != '\0' &&
		user_interface_controller_get_xbox_live_clan(controller_index, &clan) &&
		clan.xuid.userid != 0)
	{
		long task_index = (clan.member_count > 1)
			? online_clan_remove(controller_index, &clan.xuid, online_user_get_xuid(&account))
			: online_clan_delete(controller_index, &clan.xuid);

		if (task_index != NONE)
		{
			user_interface_display_task_progress_dialog(
				task_index,
				controller_index,
				terminate_clan_membership_for_self_and_accept_clan_request_callback,
				NULL,
				NULL);
		}
	}
	else
	{
		error(_error_silent, "invalid data for player #%d attempting to leave clan", controller_index);
	}
}

void user_interface_initiate_join_to_online_friend_game_session(
	_XONLINE_FRIEND const *online_friend,
	e_controller_index controller_index,
	e_join_friend_game_session_state state)
{
	match_assert(THIS_FILE, 826, online_friend!=NULL);

	dword presence_flags = online_buddylist_get_friend_presence_stats_flags(online_friend);
	bool am_squad_leader = user_interface_squad_is_leader();
	long num_machines = user_interface_squad_get_machine_count();
	e_life_cycle_state life_cycle = network_life_cycle_get_state();
	bool is_same_title = online_buddylist_friend_playing_same_title(online_friend);
	bool proceed_with_join = false;
	bool must_leave_matchmaking = false;
	bool should_leave_party = false;
	bool should_warn_about_bringing_party = false;
	e_join_at_next_map_launch launch_mode = _join_at_next_map_launch_ask;

	if (!TEST_BIT(presence_flags, _online_presence_online_bit))
	{
		display_error_dialog_ok(
			_user_interface_channel_game_error,
			_ui_error_join_session_not_found,
			_console_window,
			FLAG(controller_index),
			NULL,
			NULL);
		return;
	}

	switch (life_cycle)
	{
	case _life_cycle_state_none:
	case _life_cycle_state_pre_game:
	case _life_cycle_state_start_game:
	case _life_cycle_state_in_game:
	case _life_cycle_state_post_game:
	case _life_cycle_state_post_match:
		proceed_with_join = true;
		break;

	case _life_cycle_state_matchmaking:
	case _life_cycle_state_start_match:
	case _life_cycle_state_in_match:
		must_leave_matchmaking = true;
		break;

	case _life_cycle_state_joining:
		error(_error_silent, "cannot initiate a session join - already in _session_game_mode_joining");
		break;

	default:
		error(_error_silent, "unknown network session mode!");
		break;
	}

	if (proceed_with_join)
	{
		match_assert(THIS_FILE, 885, life_cycle!=_life_cycle_state_matchmaking && life_cycle!=_life_cycle_state_start_match && life_cycle!=_life_cycle_state_in_match);

		if (am_squad_leader || state == _join_friend_game_session_state_join_after_delegating)
		{
			if (num_machines > 1)
			{
				if (state == _join_friend_game_session_state_bring_party)
				{
					launch_mode = _join_at_next_map_launch_bring_squad;
				}
				else if (state == _join_friend_game_session_state_join_after_delegating)
				{
					user_interface_networking_set_xbox_voluntarily_left_session(true);
					if (is_same_title)
					{
						user_interface_leave_squad(true);
					}
				}
				else if (state == _join_friend_game_session_state_delegate_then_join)
				{
					c_screen_squad_leader_player_select *screen = static_cast<c_screen_squad_leader_player_select *>(
						load_console_dialog(FLAG(controller_index), c_screen_squad_leader_player_select::load));
					match_assert(THIS_FILE, 915, screen!=NULL);
					screen->set_join_target_online_friend_squad_upon_delegation(true);
					proceed_with_join = false;
				}
				else
				{
					should_warn_about_bringing_party = true;
					proceed_with_join = false;
				}
			}
		}
		else if (num_machines > 1)
		{
			if (state == _join_friend_game_session_state_leave_party)
			{
				launch_mode = _join_at_next_map_launch_leave_squad;
				user_interface_networking_set_xbox_voluntarily_left_session(true);
				if (is_same_title)
				{
					user_interface_leave_squad(true);
				}
			}
			else
			{
				should_leave_party = true;
				proceed_with_join = false;
			}
		}
	}

	if (must_leave_matchmaking)
	{
		warn_must_leave_matchmaking_before_joining(controller_index);
	}
	else if (should_leave_party)
	{
		warn_about_leaving_party_upon_squad_join(controller_index);
	}
	else if (should_warn_about_bringing_party)
	{
		warn_about_bringing_party_upon_squad_join(controller_index);
	}
	else if (proceed_with_join)
	{
		bool joining_game = user_interface_get_target_player_joining_game();
		match_assert(THIS_FILE, 966, life_cycle!=_life_cycle_state_matchmaking && life_cycle!=_life_cycle_state_start_match && life_cycle!=_life_cycle_state_in_match);

		if (TEST_BIT(presence_flags, _online_presence_received_game_invite_same_title_bit) ||
			TEST_BIT(presence_flags, _online_presence_received_game_invite_bit))
		{
			online_respond_to_friend_game_invitation(controller_index, online_friend, _invitation_response_accept);
		}

		if (!is_same_title)
		{
			if (joining_game)
			{
				user_interface_set_target_player_joining_game(false);
				DEBUG_XBOX_MEMORY_CONSUMER("XOnlineFriendsJoinGame", 982);
				long result = XOnlineFriendsJoinGame(controller_index, online_friend);
				xbox_memory_consumer_end();
				if (result >= 0)
				{
					NETWORK_EVENT(_network_event_level_verbose, ("online:friends: XOnlineFriendsJoinGame succeeded for controller #%d", controller_index));
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("online:friends: XOnlineFriendsJoinGame() failed w/ error %s", online_error_get_string(result)));
				}
			}

			confirm_accept_cross_game_invite(controller_index);
		}
		else
		{
			dword no_invite_time[2];
			csmemset(no_invite_time, 0, sizeof(no_invite_time));
			bool joining_via_invite = csmemcmp(&online_friend->gameinviteTime, no_invite_time, sizeof(no_invite_time)) != 0;

			user_interface_dispose_expanded_online_y_menu();

			if (life_cycle == _life_cycle_state_in_game)
			{
				user_interface_try_to_join_target_online_user_at_next_map_load(launch_mode);

				if (am_squad_leader && launch_mode == _join_at_next_map_launch_bring_squad)
				{
					user_interface_squad_end_game();
				}
				else
				{
					bool leave_immediately = true;
					user_interface_networking_set_xbox_voluntarily_left_session(true);
					user_interface_leave_squad(leave_immediately);
				}
			}
			else
			{
				if (!user_interface_networking_player_in_current_session(reinterpret_cast<s_player_identifier const *>(online_friend)))
				{
					user_interface_clear_multiplayer_game_statistics();
				}
				user_interface_join_online_friend_squad(online_friend, controller_index, joining_via_invite);
			}
		}
	}
}

static void confirm_accept_cross_game_invite(e_controller_index controller_index)
{
	display_error_dialog_ok(
		_user_interface_channel_gameshell_dialog,
		_ui_warn_insert_cd_for_crossgame_invite,
		_console_window,
		FLAG(controller_index),
		NULL,
		NULL);
}

static bool end_friendship_callback(e_controller_index controller_index)
{
	s_target_online_player target_player;
	_XONLINE_FRIEND online_friend;
	user_interface_get_target_player(&target_player);

	switch (target_player.type)
	{
	case _target_online_player_type_online_friend:
		csmemcpy(&online_friend, &target_player.online_friend, sizeof(online_friend));
		break;

	case _target_online_player_type_online_user:
		online_build_online_friend_from_online_user(&online_friend, &target_player.online_user);
		break;

	default:
		match_unreachable(THIS_FILE, 1109);
		break;
	}

	user_interface_get_target_player(&target_player);
	console_printf("ended friendship with %s", user_interface_get_target_player_gamertag(&target_player));
	online_buddylist_remove(controller_index, &online_friend);
	delete_pending_messages_from_target_player(controller_index);

	return true;
}

static void warn_must_leave_matchmaking_before_joining(e_controller_index controller_index)
{
	display_error_dialog_ok(
		_user_interface_channel_game_error,
		_ui_error_cant_join_friend_while_in_matchmade_game,
		_console_window,
		FLAG(controller_index),
		NULL,
		NULL);
}

static void warn_about_leaving_party_upon_squad_join(e_controller_index controller_index)
{
	string_id choices[2] =
	{
		_string_id_cancel_leave_party,
		_string_id_proceed_leave_party,
	};

	display_multiple_choice_dialog(
		_user_interface_channel_gameshell_dialog,
		_console_window,
		FLAG(controller_index),
		leaving_party_upon_squad_join_item_selection_callback,
		_string_id_warn_leave_party,
		NUMBEROF(choices),
		choices);
}

static bool leaving_party_upon_squad_join_item_selection_callback(e_controller_index controller_index, short selected_index)
{
	bool result = true;
	s_target_online_player target_player;
	user_interface_get_target_player(&target_player);
	match_assert(THIS_FILE, 1176, target_player.type==_target_online_player_type_online_friend);

	switch (selected_index)
	{
	case 1:
		user_interface_initiate_join_to_online_friend_game_session(
			&target_player.online_friend,
			controller_index,
			_join_friend_game_session_state_leave_party);
		break;
	}

	return result;
}

static void warn_about_bringing_party_upon_squad_join(e_controller_index controller_index)
{
	string_id choices[3] =
	{
		_string_id_cancel_bring_party,
		_string_id_proceed_bring_party,
		_string_id_dont_bring_party,
	};

	display_multiple_choice_dialog(
		_user_interface_channel_gameshell_dialog,
		_console_window,
		FLAG(controller_index),
		bringing_party_upon_squad_join_item_selection_callback,
		_string_id_warn_bring_party,
		NUMBEROF(choices),
		choices);
}

static bool bringing_party_upon_squad_join_item_selection_callback(e_controller_index controller_index, short selected_index)
{
	bool result = true;
	s_target_online_player target_player;
	user_interface_get_target_player(&target_player);
	match_assert(THIS_FILE, 1233, target_player.type==_target_online_player_type_online_friend);

	switch (selected_index)
	{
	case 1:
		user_interface_initiate_join_to_online_friend_game_session(
			&target_player.online_friend,
			controller_index,
			_join_friend_game_session_state_bring_party);
		break;
	case 2:
		user_interface_initiate_join_to_online_friend_game_session(
			&target_player.online_friend,
			controller_index,
			_join_friend_game_session_state_delegate_then_join);
		break;
	}

	return result;
}

static bool join_clan_leave_current_clan_first_callback(e_controller_index controller_index)
{
	bool result = true;
	s_online_clan current_clan;
	bool in_clan = online_menu_get_clan(&current_clan);
	bool cant_leave = false;

	if (in_clan)
	{
		bool only_member = current_clan.member_count == 1;
		bool is_last_overlord = online_menu_is_last_overlord_in_clan(controller_index, &current_clan.xuid);

		if (!only_member && is_last_overlord)
		{
			cant_leave = true;
		}
	}

	if (cant_leave)
	{
		display_error_dialog_ok(
			_user_interface_channel_game_error,
			_ui_error_warning_last_overlord_cant_leave_clan,
			_console_window,
			FLAG(controller_index),
			NULL,
			NULL);
	}
	else
	{
		terminate_clan_membership_for_self_and_accept_clan_request(controller_index);
	}

	return result;
}

static void terminate_clan_membership_for_self_and_accept_clan_request_callback(c_screen_xbox_live_task_progress_dialog *dialog)
{
	match_assert(THIS_FILE, 1309, dialog!=NULL);

	long online_task_index = dialog->get_task_index();
	bool done = false;
	bool failed = false;

	if (online_task_index != NONE)
	{
		e_online_task_status status = online_task_get_status(online_task_index);

		switch (status)
		{
		case _online_task_complete_success:
			done = true;
			break;
		case _online_task_complete_failure:
		case _online_task_inactive:
		case _online_task_invalid:
			done = failed = true;
			break;
		}
	}
	else
	{
		done = true;
	}

	if (done)
	{
		dialog->close_dialog();

		if (failed)
		{
			long hresult = dialog->get_completion_hresult();
			e_ui_error error_code = online_error_to_game_error_condition(static_cast<dword>(hresult));
			display_error_dialog_ok(
				_user_interface_channel_game_error,
				error_code,
				_console_window,
				dialog->get_controller_mask(),
				NULL,
				NULL);
		}
		else
		{
			accept_clan_request_from_target_online_user_without_verification(dialog->get_first_responding_controller());
		}

		user_interface_controller_force_update_clan_data(dialog->get_first_responding_controller());
	}
}

static bool confirmed_promotion_of_target_player_to_clan_superuser(e_controller_index controller_index)
{
	bool result = true;
	s_xuid const *target_xuid;
	e_game_clan_privilege_level desired_level = _game_clan_privilege_level_overlord;
	s_online_clan our_clan;
	s_target_online_player target_player;
	user_interface_get_target_player(&target_player);
	target_xuid = user_interface_get_target_player_xuid(&target_player);
	s_clan_member member_info_target;
	long online_task_index;
	s_online_clan target_clan;
	user_interface_get_target_player_clan(&target_clan, &member_info_target);
	user_interface_controller_get_xbox_live_clan(controller_index, &our_clan);

	member_info_target.properties.privilege_level = desired_level;
	online_task_index = online_clan_member_set_details(controller_index, &our_clan.xuid, &member_info_target);
	if (online_task_index != NONE)
	{
		user_interface_display_task_progress_dialog(
			online_task_index,
			controller_index,
			online_generic_task_update_fuction_update_online_menu_data_on_success,
			NULL,
			NULL);
	}

	return result;
}

static void delete_pending_messages_from_target_player(e_controller_index controller_index)
{
	s_xuid const *player_xuid;
	long message_ct = k_maximum_number_of_messages;
	s_message_summary *received_msg;
	s_target_online_player target_player;
	user_interface_get_target_player(&target_player);
	player_xuid = user_interface_get_target_player_xuid(&target_player);
	s_message_summary messages[k_maximum_number_of_messages];
	online_received_messages_enumerate(controller_index, messages, &message_ct);

	for (received_msg = messages; message_ct != 0; message_ct--, received_msg++)
	{
		s_xuid const *sender_xuid = online_user_compact_get_xuid(&received_msg->sender);
		if (online_message_is_title_specific_custom(received_msg) && online_users_are_identical(sender_xuid, player_xuid, true))
		{
			online_received_message_delete(controller_index, received_msg->message_id, false);
		}
	}
}

bool user_interface_can_send_game_invite(e_controller_index controller_index)
{
	bool result = false;

	if (!user_interface_squad_exists() ||
		!user_interface_squad_session_class_is_xbox_live() ||
		user_interface_squad_is_offline() ||
		user_interface_game_settings_get_campaign_difficulty() != NONE)
	{
		display_error_dialog_ok(
			_user_interface_channel_gameshell_dialog,
			_ui_error_warning_party_required,
			_console_window,
			FLAG(controller_index),
			NULL,
			NULL);
	}
	else if (network_life_cycle_get_state() == _life_cycle_state_matchmaking ||
		network_life_cycle_get_state() == _life_cycle_state_start_match ||
		network_life_cycle_get_state() == _life_cycle_state_in_match)
	{
		display_error_dialog_ok(
			_user_interface_channel_gameshell_dialog,
			_ui_error_warning_player_in_mm_game,
			_console_window,
			FLAG(controller_index),
			NULL,
			NULL);
	}
	else if (user_interface_squad_get_open_player_slot_count() == 0)
	{
		display_error_dialog_ok(
			_user_interface_channel_gameshell_dialog,
			_ui_error_warning_party_full,
			_console_window,
			FLAG(controller_index),
			NULL,
			NULL);
	}
	else if (user_interface_squad_get_join_permission() == _permission_game_closed)
	{
		display_error_dialog_ok(
			_user_interface_channel_gameshell_dialog,
			_ui_error_warning_party_closed,
			_console_window,
			FLAG(controller_index),
			NULL,
			NULL);
	}
	else
	{
		result = true;
	}

	return result;
}

bool user_interface_check_matchmaking_files()
{
	bool ready = true;

	if (online_connection_established() && (matchmaking_files_downloading() || !matchmaking_files_ready()))
	{
		ready = false;
		display_error_dialog_ok(
			_user_interface_channel_game_error,
			_ui_error_booted_from_session,
			_console_window,
			NONE,
			NULL,
			matchmaking_files_dialog_update);
	}

	return ready;
}

static bool matchmaking_files_ready()
{
	bool ready = true;

	ready &= network_configuration_ready() && !network_configuration_using_default_data();
	ready &= multiplayer_game_hopper_file_ready();
	ready &= user_interface_banned_players_ready();
	ready &= user_interface_banned_machine_ready();
	ready &= scenarios_online_signatures_ready();

	return ready;
}

static bool matchmaking_files_downloading()
{
	bool downloading = network_configuration_downloading(NULL);

	downloading |= multiplayer_game_hopper_file_downloading(NULL);
	downloading |= user_interface_banned_players_downloading();
	downloading |= user_interface_banned_machine_downloading();
	downloading |= scenarios_online_signatures_downloading();

	return downloading;
}

/* The translated strings in the Debug executable are local wchar_t arrays. */
#define SET_MATCHMAKING_UPDATE_TEXT(language) \
	{ \
		wchar_t title[] = MATCHMAKING_TITLE_##language; \
		if (pending) \
		{ \
			wchar_t message[] = MATCHMAKING_UPDATE_PENDING_##language; \
			dialog->set_title_and_message(title, message); \
		} \
		else \
		{ \
			wchar_t message[] = MATCHMAKING_UPDATE_FAILED_##language; \
			dialog->set_title_and_message(title, message); \
		} \
	}

static bool matchmaking_files_dialog_update(c_screen_error_dialog *dialog, e_ui_error error_code)
{
	match_assert(THIS_FILE, 1528, dialog);
	match_assert(THIS_FILE, 1529, error_code == _ui_error_booted_from_session);

	bool pending = matchmaking_files_downloading() || matchmaking_files_ready();
	e_language language = get_current_language();
	if (language < 0 || language >= k_language_count)
	{
		language = _language_english;
	}

	switch (language)
	{
	case _language_japanese:
		SET_MATCHMAKING_UPDATE_TEXT(JAPANESE);
		break;
	case _language_german:
		SET_MATCHMAKING_UPDATE_TEXT(GERMAN);
		break;
	case _language_french:
		SET_MATCHMAKING_UPDATE_TEXT(FRENCH);
		break;
	case _language_spanish:
		SET_MATCHMAKING_UPDATE_TEXT(SPANISH);
		break;
	case _language_italian:
		SET_MATCHMAKING_UPDATE_TEXT(ITALIAN);
		break;
	case _language_korean:
		SET_MATCHMAKING_UPDATE_TEXT(KOREAN);
		break;
	case _language_traditional_chinese:
		SET_MATCHMAKING_UPDATE_TEXT(TRADITIONAL_CHINESE);
		break;
	default:
		if (pending)
		{
			dialog->set_title_and_message(MATCHMAKING_TITLE_ENGLISH, MATCHMAKING_UPDATE_PENDING_ENGLISH);
		}
		else
		{
			dialog->set_title_and_message(MATCHMAKING_TITLE_ENGLISH, MATCHMAKING_UPDATE_FAILED_ENGLISH);
		}
		break;
	}

	return false;
}

#undef SET_MATCHMAKING_UPDATE_TEXT
