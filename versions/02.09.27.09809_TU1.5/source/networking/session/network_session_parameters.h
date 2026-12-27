#ifndef __NETWORK_SESSION_PARAMETERS_H__
#define __NETWORK_SESSION_PARAMETERS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "game/game_options.h"
#include "game/multiplayer_game_hopper.h"
#include "main/levels.h"
#include "networking/logic/logic_matchmaking_composition.h"
#include "networking/logic/network_logic.h"
#include "networking/network_game_definitions.h"
#include "networking/online/online_statistics.h"
#include "networking/session/network_session_membership.h"
#include "networking/session/network_session_parameters_matchmaking.h"
#include "networking/session/network_session_parameters_session.h"
#include "networking/session/network_session_parameters_ui.h"
#include "networking/transport/transport_security.h"
#include "saved_games/game_variant.h"

/* ---------- constants */

enum
{
	k_network_session_scenario_path_length = 128,
	k_network_session_playlist_name_length = 32
};

/* ---------- types */

struct s_network_session_parameters
{
	long update_number;
	long session_mode_sequence_number;
	long session_mode;
	dword session_mode_timestamp;
	e_language language;
	long privacy_mode;
	long maximum_peer_count;
	long maximum_player_count;
	bool gateway_session_exists;
	s_transport_secure_identifier gateway_session_id;
	s_network_ui_state ui_state;
	e_network_game_start_mode start_mode;
	bool countdown_timer_active;
	long countdown_timer_msec;
	e_network_game_countdown_delayed_reason countdown_delayed_reason;
	long countdown_delayed_timer;
	s_player_identifier countdown_delayed_culprit;
	bool end_game;
	e_network_game_hopper hopper;
	c_network_matchmaking_state matchmaking_state;
	bool round_id_exists;
	s_online_arbitration_round_id round_id;
	e_life_cycle_matchmaking_result matchmaking_result;
	bool matchmaking_abort_requested;
	bool matchmaking_composition_exists;
	c_network_matchmaking_composition matchmaking_composition;
	e_campaign_id campaign_id;
	e_map_id map_id;
	char scenario_path[k_network_session_scenario_path_length];
	byte unknown418[0x10];
	unsigned __int64 game_instance;
	dword random_seed;
	long simulation_protocol;
	s_game_variant game_variant;
	wchar_t playlist_name[k_network_session_playlist_name_length];
	bool initial_participants_exist;
	game_machine_options initial_machines;
	game_player_options initial_players[k_network_maximum_players_per_session];
	short campaign_difficulty;
	byte unknown145A[0x6];
	bool remote_session_join_data_exists;
	s_network_session_remote_session_join_data remote_session_join_data;
	long voice_repeater_peer_index;
};

#endif // __NETWORK_SESSION_PARAMETERS_H__
