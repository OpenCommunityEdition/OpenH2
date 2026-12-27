#ifndef __USER_INTERFACE_ONLINE_H__
#define __USER_INTERFACE_ONLINE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "networking/online/online_xbox.h"

/* ---------- constants */

enum e_target_online_player_type
{
	_target_online_player_type_none = 0,
	_target_online_player_type_online_user,
	_target_online_player_type_online_friend,
	_target_online_player_type_gamertag
};

enum e_join_friend_game_session_state
{
	_join_friend_game_session_state_initial = 0,
	_join_friend_game_session_state_leave_party,
	_join_friend_game_session_state_bring_party,
	_join_friend_game_session_state_delegate_then_join,
	_join_friend_game_session_state_join_after_delegating
};

/* ---------- forward declarations */

enum e_game_clan_privilege_level;
enum e_online_message_type;
struct s_message_summary;

/* ---------- types */

struct s_target_online_player
{
	e_target_online_player_type type;
	union
	{
		_XONLINE_USER online_user;
		_XONLINE_FRIEND online_friend;
		char gamertag[XONLINE_GAMERTAG_SIZE];
	};
	bool joining_game;
};

/* ---------- prototypes */

void accept_game_invite_from_target_online_player(e_controller_index controller_index, s_message_summary const *message, unsigned __int64 session_id);
bool user_interface_can_send_game_invite(e_controller_index controller_index);
bool user_interface_check_matchmaking_files();
void join_squad_of_target_online_user(e_controller_index controller_index);
void join_squad_of_target_online_user_from_state(e_controller_index controller_index, e_join_friend_game_session_state state);
void user_interface_initiate_join_to_online_friend_game_session(
	_XONLINE_FRIEND const *online_friend,
	e_controller_index controller_index,
	e_join_friend_game_session_state state);
void display_feedback_interface_on_target_online_player(e_controller_index controller_index);
void cancel_game_invite_to_target_online_player(e_controller_index controller_index);
void cancel_friend_request_to_target_online_player(e_controller_index controller_index);
void end_friendship_with_target_online_player(e_controller_index controller_index);
void accept_clan_request_from_target_online_user(e_controller_index controller_index);
void accept_friend_request_from_target_online_player(e_controller_index controller_index);
void decline_and_block_clan_request_from_target_online_user(e_controller_index controller_index);
void decline_and_block_friend_request_from_target_online_player(e_controller_index controller_index);
void decline_clan_request_from_target_online_user(e_controller_index controller_index);
void change_clan_member_privilege_level_for_target_online_user(e_controller_index controller_index, e_game_clan_privilege_level new_level);
void decline_friend_request_from_target_online_player(e_controller_index controller_index);
void decline_game_invite_from_target_online_player(e_controller_index controller_index, s_message_summary const *message, unsigned __int64 session_id);
void display_feedback_interface_on_target_players_message(e_controller_index controller_index);
void send_message_to_target_online_user(e_controller_index controller_index, e_online_message_type message_type);

#endif // __USER_INTERFACE_ONLINE_H__
