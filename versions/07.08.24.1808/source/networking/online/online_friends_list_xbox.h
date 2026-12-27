#ifndef __ONLINE_FRIENDS_LIST_XBOX_H__
#define __ONLINE_FRIENDS_LIST_XBOX_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "networking/online/online.h"

/* ---------- constants */

enum e_invitation_response
{
	_invitation_response_accept = 0,
	_invitation_response_decline,
	_invitation_response_block
};

enum e_online_player_feedback
{
	_online_player_feedback_none = NONE,

	_online_player_feedback_good_attitude = 0,
	_online_player_feedback_good_session,
	_online_player_feedback_bad_nickname,
	_online_player_feedback_bad_gameplay,
	_online_player_feedback_screaming,
	_online_player_feedback_harassment,
	_online_player_feedback_lewdness,
	_online_player_feedback_bad_clan_name,
	_online_player_feedback_spam_message,
	_online_player_feedback_inappropriate_message,
	k_number_of_online_feedback_types
};

/* ---------- forward declarations */

struct _XONLINE_FRIEND;
struct _XONLINE_USER;
struct s_halo_state_data;
struct s_online_user_presence;

/* ---------- prototypes */

void online_buddylist_build_presence_for_friend(_XONLINE_FRIEND const *buddy, s_online_user_presence *presence);
long online_buddylist_enumerate(e_controller_index controller_index);
word online_buddylist_get(long task_index, _XONLINE_FRIEND *const buddies);
dword online_build_friend_state_flags_from_presence(dword presence_flags);
bool online_buddylist_friend_playing_same_title(_XONLINE_FRIEND const *buddy);
void online_buddylist_get_friend_current_title_name(_XONLINE_FRIEND const *buddy, wchar_t *title_name, short maximum_title_name_length);
bool online_friend_is_playing_mgs_title(_XONLINE_FRIEND const *online_friend, s_halo_state_data *out_friend_state_data);
dword online_buddylist_get_friend_presence_stats_flags(_XONLINE_FRIEND const *buddy);
void online_buddylist_remove(e_controller_index controller_index, _XONLINE_FRIEND const *old_buddy);
void online_build_online_friend_from_online_user(_XONLINE_FRIEND *online_friend, _XONLINE_USER const *online_user);
void online_buddylist_answer_request(e_controller_index controller_index, _XONLINE_FRIEND const *prospective_buddy, e_online_peer_reply reply);
void online_respond_to_buddylist_invitation(e_controller_index controller_index, _XONLINE_FRIEND const *prospective_buddy, e_invitation_response invitation_response);
void online_respond_to_friend_game_invitation(e_controller_index controller_index, _XONLINE_FRIEND const *hosting_player, e_invitation_response invitation_response);
void online_respond_to_game_invitation(e_controller_index controller_index, _XONLINE_FRIEND const *hosting_player, e_invitation_response invitation_response);
void online_user_feedback(e_controller_index controller_index, s_xuid const *xuid, e_online_player_feedback feedback);
void online_cancel_game_invitation(e_controller_index controller_index, _XONLINE_FRIEND const *buddy);
long online_buddylist_startup(e_controller_index controller_index);

#endif // __ONLINE_FRIENDS_LIST_XBOX_H__
