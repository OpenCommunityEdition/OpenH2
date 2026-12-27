#ifndef __ONLINE_STATISTICS_XBOX_H__
#define __ONLINE_STATISTICS_XBOX_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/online/online_statistics.h"

/* ---------- forward declarations */

struct _XONLINE_STAT_USER;
struct s_transport_secure_identifier;

/* ---------- prototypes */

bool online_arbitration_create_round_id(s_online_arbitration_round_id *id);
long online_arbitration_register(s_transport_secure_identifier const *session_id, s_online_arbitration_round_id const *round_id, long round_length_seconds, bool is_clan_based);
long online_arbitration_extend(s_transport_secure_identifier const *session_id, s_online_arbitration_round_id const *round_id, long round_extension_seconds);
bool online_arbitration_extend_is_failure_ignorable(long index);
long online_arbitration_report(s_transport_secure_identifier const *session_id, s_online_arbitration_round_id const *round_id, long procedure_count, s_online_stat_procedure *procedures, bool is_host, bool voluntarily_quitting);
bool online_player_stats_reset(s_player_identifier const *player_identifier, s_leaderboard_identifier const *leaderboard_identifier);
long online_statsblock_retrieve(s_online_stat_spec *const player_stats, word player_count);
bool online_statsblock_retrieved(long task_index, s_online_stat_spec *const player_stats, word player_count, byte *buffer, word buffer_size);
long online_statsblock_set(s_online_stat_spec *const player_stats, word player_count);
bool online_statsblock_set_complete(long task_index, s_online_stat_spec *const player_stats);
long online_begin_leaderboard_query_absolute_range(dword leaderboard_id, word player_count, word *const statids, word stat_count);
long online_begin_leaderboard_query_relative_range(dword leaderboard_id, _XONLINE_STAT_USER const *base_player, word player_count, word *const statids, word stat_count);
void online_leaderboard_query_get_results(long query_task_index, word maximum_player_count, _XONLINE_STAT_USER *const players, word stat_count, s_online_stat *const player_stats, word *number_of_returned_players, dword *total_players_in_leaderboard);

#endif // __ONLINE_STATISTICS_XBOX_H__
