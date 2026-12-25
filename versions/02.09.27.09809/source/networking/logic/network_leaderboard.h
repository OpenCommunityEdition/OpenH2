#ifndef __NETWORK_LEADERBOARD_H__
#define __NETWORK_LEADERBOARD_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/multiplayer_game_hopper.h"
#include "networking/online/online_statistics.h"

/* ---------- constants */

enum e_arbitration_status
{
	_arbitration_status_none = 0,
	_arbitration_status_registration_in_progress,
	_arbitration_status_registered,
	_arbitration_status_report_in_progress,
	_arbitration_status_succeeded,
	_arbitration_status_registration_failed,
	_arbitration_status_report_failed,
	_arbitration_status_extension_failed,
	_arbitration_status_canceled,
	k_arbitration_status_count
};

/* ---------- forward declarations */

class c_game_results;
struct s_transport_secure_identifier;

/* ---------- types */

struct s_network_leaderboard_string
{
	wchar_t string[32];
};

/* ---------- prototypes */

void network_leaderboard_complete_arbitration(c_game_results const *game_results);
void network_leaderboard_abort_arbitration(bool voluntary);
bool network_leaderboard_create_round_id(s_online_arbitration_round_id *round_id);
void network_leaderboard_initiate_arbitration(s_transport_secure_identifier const *session_id, unsigned __int64 game_instance, s_online_arbitration_round_id const *round_id, bool is_clan_based);
bool network_leaderboard_initialize();
void network_leaderboard_destory();
void network_leaderboard_update();
bool network_leaderboard_get_user_statistics(long user_index, e_network_game_hopper hopper, long *out_values);
s_transport_secure_identifier const *network_leaderboard_get_arbitrated_session_id();
e_arbitration_status network_leaderboard_get_arbitration_status(unsigned __int64 game_instance);
e_arbitration_status network_leaderboard_get_arbitration_status_using_round_id(s_online_arbitration_round_id const *round_id);
bool network_leaderboard_get_user_statistic(long user_index, e_network_game_hopper hopper, e_leaderboard_statistic statistic, long *out_value);
bool network_leaderboard_set(e_network_game_hopper hopper, long user_index, e_leaderboard_statistic statistic, long value);
bool network_leaderboard_clear(e_network_game_hopper hopper, long user_index);
void network_leaderboard_update_statistics();

#endif // __NETWORK_LEADERBOARD_H__
