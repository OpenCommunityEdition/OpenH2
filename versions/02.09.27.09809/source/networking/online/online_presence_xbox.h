#ifndef __ONLINE_PRESENCE_XBOX_H__
#define __ONLINE_PRESENCE_XBOX_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "networking/online/online.h"
#include "networking/online/online_xbox.h"
#include "networking/transport/transport_security.h"

/* ---------- constants */

/* s_online_user_presence::flags */
enum
{
	_online_presence_online_bit = 0,
	_online_presence_voice_bit,
	_online_presence_playing_bit,
	_online_presence_joinable_bit,
	_online_presence_received_friend_request_bit,
	_online_presence_sent_friend_request_bit,
	_online_presence_received_game_invite_same_title_bit,
	_online_presence_received_game_invite_bit,
	_online_presence_sent_game_invite_bit,
	_online_presence_received_message_bit,
	_online_presence_received_clan_request_bit,
	_online_presence_sent_clan_request_bit,
	_online_presence_received_tournament_reminder_bit,
	_online_presence_received_tournament_invite_bit
};

/* ---------- types */

#pragma pack(push, 1)
struct s_online_user_presence
{
	s_xuid xuid;
	dword flags;
	s_transport_secure_identifier session_id;
	dword title_id;
	byte state_data_size;
	byte state_data[MAX_STATEDATA_SIZE];
};
#pragma pack(pop)

/* ---------- prototypes */

void online_presence_add_group(long task_index, dword group_index, dword user_count, s_xuid const *xuids);
void online_presence_clear(long task_index);
void online_presence_get_latest(long task_index, dword group_index, dword user_count, s_online_user_presence *const presence_data);
void online_presence_submit_task(long task_index);
long online_presence_task_initialize(e_controller_index controller);
bool online_presence_title_id_is_same(dword title_id);

#endif // __ONLINE_PRESENCE_XBOX_H__
