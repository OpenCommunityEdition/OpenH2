#ifndef __NETWORK_LIFE_CYCLE_H__
#define __NETWORK_LIFE_CYCLE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/logic/network_logic.h"
#include "networking/network_game_definitions.h"

/* ---------- forward declarations */

class c_network_session;
class c_network_matchmaking_state;
class c_network_message_gateway;
class c_network_observer;
class c_network_session_manager;
struct _XONLINE_FRIEND;

/* ---------- prototypes */

void network_life_cycle_end(void);
bool network_life_cycle_in_squad_session(c_network_session **session);
bool network_life_cycle_in_target_squad_session(c_network_session **session);
bool network_life_cycle_game_is_in_progress(void);
void network_life_cycle_update(void);
void network_life_cycle_abort_matchmaking();
bool network_life_cycle_create_offline_squad();
bool network_life_cycle_create_system_link_squad();
bool network_life_cycle_create_xbox_live_squad(s_transport_secure_identifier const *session_id, s_transport_secure_key const *key);
bool network_life_cycle_create_system_link_server_squad();
bool network_life_cycle_create_xbox_live_server_squad(wchar_t const *session_name);
long network_life_cycle_get_matchmaking_status();
bool network_life_cycle_matchmaking_in_progress();
bool network_life_cycle_matchmaking_failed();
bool network_life_cycle_matchmaking_aborted();
bool network_life_cycle_matchmaking_succeeded();
bool network_life_cycle_squad_is_virtual_couch_host();
bool network_life_cycle_get_interactive_session(c_network_session **session);
e_life_cycle_state network_life_cycle_get_state();
bool network_life_cycle_in_session(c_network_session **session);
bool network_life_cycle_initiate_matchmaking();
bool network_life_cycle_is_join_in_progress();
e_life_cycle_join_result network_life_cycle_join_result();
void network_life_cycle_join_abort();
void network_life_cycle_join_game(s_network_squad_status_data const *squad_status, long local_player_count, s_player_identifier const *local_players, wchar_t const *const *local_player_names);
void network_life_cycle_join_invited_session(s_transport_secure_identifier const *session_id, s_transport_secure_key const *session_key, s_transport_secure_address const *host_address, long local_player_count, s_player_identifier const *local_players, wchar_t const *const *local_player_names, bool from_message);
void network_life_cycle_join_session(s_transport_secure_identifier const *session_id, s_transport_secure_key const *session_key, s_transport_secure_address const *host_address, s_network_squad_status_data const *squad_status, long local_player_count, s_player_identifier const *local_players, wchar_t const *const *local_player_names);
void network_life_cycle_leave_squad(bool immediate);
bool network_life_cycle_set_pre_game_state();
bool network_life_cycle_squad_exists();
bool network_life_cycle_squad_is_leader();
bool network_life_cycle_squad_is_offline();
bool network_life_cycle_get_observer(c_network_observer **observer);
bool network_life_cycle_in_live_advertisable_session(c_network_session **session);
bool network_life_cycle_in_system_link_advertisable_session(c_network_session **session);
bool network_life_cycle_initialize(c_network_message_gateway *message_gateway, c_network_observer *observer, c_network_session_manager *session_manager, c_network_session *squad_session_one, c_network_session *squad_session_two);
void network_life_cycle_dispose();
bool network_life_cycle_in_game_session(c_network_session **session);

/* These are gone in 2007: only code of 2004 that has not been brought to 2007 yet names them. */
bool network_life_cycle_in_group_session(c_network_session **session);
long network_life_cycle_get_matchmaking_countdown();
void network_life_cycle_clear_matchmaking_result();
bool network_life_cycle_get_matchmaking_gathering_player_info(long *player_count, long *maximum_player_count, long *minimum_player_count);
c_network_matchmaking_state const *network_life_cycle_get_matchmaking_state();
e_life_cycle_matchmaking_progress network_life_cycle_get_matchmaking_progress();
e_life_cycle_matchmaking_result network_life_cycle_get_matchmaking_result();
e_life_cycle_matchmaking_result network_life_cycle_get_matchmaking_result_for_display();
void network_life_cycle_join_online_friend(_XONLINE_FRIEND const *online_friend, long local_player_count, s_player_identifier const *local_players, bool joining_via_invite);
void network_life_cycle_leave_group(bool immediate);
long network_life_cycle_time_since_last_match_played();
void network_life_cycle_join_game(s_network_squad_status_data const *squad_status, long local_player_count, s_player_identifier const *local_players);
bool network_life_cycle_initialize(c_network_message_gateway *message_gateway, c_network_observer *observer, c_network_session_manager *session_manager, c_network_session *squad_session_one, c_network_session *squad_session_two, c_network_session *group_session);

#endif // __NETWORK_LIFE_CYCLE_H__
