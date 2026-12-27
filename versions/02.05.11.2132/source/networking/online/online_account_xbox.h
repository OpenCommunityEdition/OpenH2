#ifndef __ONLINE_ACCOUNT_XBOX_H__
#define __ONLINE_ACCOUNT_XBOX_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "networking/online/online.h"
#include "networking/online/online_task.h"
#include "networking/online/online_xbox.h"

/* ---------- constants */

enum e_online_notification_type
{
	_online_notification_none = 0,
	_online_notification_friend_invite,
	_online_notification_game_invite,
	_online_notification_game_invite_answer,
	k_number_of_online_notification_types
};

/* the flags of online_update_player_status */
enum
{
	_online_player_status_joinable_bit = 0,
	_online_player_status_playing_bit
};

/* ---------- prototypes */

word online_enumerate_accounts(char controller_index, _XONLINE_USER accounts[XONLINE_MAX_STORED_ONLINE_USERS]);
bool online_account_requires_passcode(_XONLINE_USER *account);
byte online_gamepad_button_to_passcode_byte(byte button);
void online_set_pin_for_user(char controller_index, byte pin[XONLINE_PASSCODE_LENGTH]);
void online_update_player_status(char controller_index, dword flags);
e_online_notification_type online_notification_retrieve(char controller_index);
bool online_get_logged_in_player(char controller_index, _XONLINE_USER *online_user);
bool online_search_for_stored_game_invite(_XONLINE_ACCEPTED_GAMEINVITE *stored_invite);

#endif // __ONLINE_ACCOUNT_XBOX_H__
