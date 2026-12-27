#ifndef __NETWORK_MESSAGES_H__
#define __NETWORK_MESSAGES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "game/game_options.h"
#include "game/game_results.h"
#include "game/multiplayer_game_hopper.h"
#include "input/controllers.h"
#include "main/levels.h"
#include "networking/logic/network_logic.h"
#include "networking/network_external.h"
#include "networking/network_game_definitions.h"
#include "networking/session/network_session.h"
#include "networking/session/network_session_helpers.h"
#include "networking/session/network_session_membership.h"
#include "networking/session/network_session_parameters_session.h"
#include "networking/session/network_session_parameters_ui.h"
#include "networking/session/network_session_virtual_couch.h"
#include "networking/session/network_session_vote_state.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_security.h"
#include "saved_games/game_variant.h"

/* ---------- constants */

enum
{
	k_network_protocol_version = 2,

	k_network_message_scenario_path_length = 128,
	k_network_text_chat_maximum_length = 121
};

enum e_network_message_type
{
	_network_message_ping = 0,
	_network_message_pong,
	_network_message_broadcast_search,
	_network_message_broadcast_reply,
	_network_message_connect_request,
	_network_message_connect_refuse,
	_network_message_connect_establish,
	_network_message_connect_closed,
	_network_message_join_request,
	_network_message_join_abort,
	_network_message_join_refuse,
	_network_message_leave_session,
	_network_message_leave_acknowledge,
	_network_message_session_disband,
	_network_message_session_boot,
	_network_message_host_handoff,
	_network_message_peer_handoff,
	_network_message_host_transition,
	_network_message_host_reestablish,
	_network_message_host_decline,
	_network_message_peer_reestablish,
	_network_message_peer_establish,
	_network_message_election,
	_network_message_election_refuse,
	_network_message_time_synchronize,
	_network_message_membership_update,
	_network_message_peer_properties,
	_network_message_delegate_leadership,
	_network_message_boot_machine,
	_network_message_player_add,
	_network_message_player_refuse,
	_network_message_player_remove,
	_network_message_player_properties,
	_network_message_parameters_update,
	_network_message_parameters_request,
	_network_message_countdown_timer,
	_network_message_mode_acknowledge,
	_network_message_virtual_couch_update,
	_network_message_virtual_couch_request,
	_network_message_vote_update,
	_network_message_view_establishment,
	_network_message_player_acknowledge,
	_network_message_synchronous_update,
	_network_message_synchronous_actions,
	_network_message_synchronous_join,
	_network_message_synchronous_gamestate,
	_network_message_distributed_game_results,
	_network_message_text_chat,
	_network_message_test,

	k_network_message_type_count
};

enum e_network_qos_response
{
	_network_qos_response_deny = 0,
	_network_qos_response_delay,
	_network_qos_response_accept,
	k_network_qos_response_count
};

enum e_network_connect_refuse_reason
{
	_network_connect_refuse_reason_none = 0,
	_network_connect_refuse_reason_invalid_channel_flags,
	_network_connect_refuse_reason_old_identifier,
	_network_connect_refuse_reason_unknown_stranger,
	_network_connect_refuse_reason_security_failed,
	_network_connect_refuse_reason_too_many_channels,
	_network_connect_refuse_reason_session_failed_to_add,
	_network_connect_refuse_reason_invalid_topology,
	k_network_connect_refuse_reason_count
};

enum e_network_election_refuse_reason
{
	_network_election_refuse_reason_none = 0,
	_network_election_refuse_reason_no_session,
	_network_election_refuse_reason_not_established,
	_network_election_refuse_reason_leaving,
	_network_election_refuse_reason_still_connected,
	_network_election_refuse_reason_local_host,
	_network_election_refuse_reason_alternate_host,
	_network_election_refuse_reason_decision_corrupt,
	_network_election_refuse_reason_waiting_for_update,
	_network_election_refuse_reason_unknown_stranger,
	_network_election_refuse_reason_give_up,
	k_network_election_refuse_reason_count
};

enum e_network_time_synchronize_stage
{
	_network_time_synchronize_stage_initiate = 0,
	_network_time_synchronize_stage_reply,
	k_network_time_synchronize_stage_count
};

enum e_network_player_update_type
{
	_network_player_update_type_clear = 0,
	_network_player_update_type_set,
	_network_player_update_type_update,
	k_network_player_update_type_count
};

/* ---------- types */

struct s_network_message_ping
{
	word unique_identifier;
	dword origin_timestamp;
	bool request_qos;
};

struct s_network_message_pong
{
	word unique_identifier;
	dword origin_timestamp;
	e_network_qos_response qos_response;
};

struct s_network_message_broadcast_search
{
	word protocol_version;
	word pad;
	s_transport_secure_nonce search_nonce;
};

struct s_network_message_broadcast_reply
{
	word protocol_version;
	word pad;
	s_transport_secure_nonce search_nonce;
	s_network_squad_status_data status_data;
};

struct s_network_message_connect_request
{
	dword channel_identifier;
	dword requested_channel_flags;
};

struct s_network_message_connect_refuse
{
	dword remote_channel_identifier;
	e_network_connect_refuse_reason connect_refuse_reason;
};

struct s_network_message_connect_establish
{
	dword remote_channel_identifier;
	dword channel_identifier;
};

struct s_network_message_connect_closed
{
	dword remote_channel_identifier;
	dword channel_identifier;
	e_network_channel_closure_reason closure_reason;
};

struct s_network_message_join_request
{
	word protocol_version;
	word pad;
	s_transport_secure_identifier session_id;
	s_network_session_join_request join_request;
};

struct s_network_message_join_abort
{
	s_transport_secure_identifier session_id;
	s_transport_secure_nonce join_nonce;
};

struct s_network_message_join_refuse
{
	s_transport_secure_identifier session_id;
	long join_refuse_reason;
};

struct s_network_message_leave_session
{
	s_transport_secure_identifier session_id;
};

struct s_network_message_leave_acknowledge
{
	s_transport_secure_identifier session_id;
};

struct s_network_message_session_disband
{
	s_transport_secure_identifier session_id;
};

struct s_network_message_session_boot
{
	s_transport_secure_identifier session_id;
};

struct s_network_message_host_handoff
{
	s_transport_secure_identifier session_id;
	s_transport_secure_address new_host_address;
	short new_host_peer_index;
};

struct s_network_message_peer_handoff
{
	s_transport_secure_identifier session_id;
	s_transport_secure_address new_host_address;
	short new_host_peer_index;
};

struct s_network_message_host_transition
{
	s_transport_secure_identifier session_id;
};

struct s_network_message_host_reestablish
{
	s_transport_secure_identifier session_id;
};

struct s_network_message_host_decline
{
	s_transport_secure_identifier session_id;
	bool session_exists;
	bool peer_exists;
	bool host_exists;
	byte pad;
	s_transport_secure_address host_secure_address;
};

struct s_network_message_peer_reestablish
{
	s_transport_secure_identifier session_id;
};

struct s_network_message_peer_establish
{
	s_transport_secure_identifier session_id;
};

struct s_network_message_election
{
	s_transport_secure_identifier session_id;
	s_network_election_decision decision;
};

struct s_network_message_election_refuse
{
	s_transport_secure_identifier session_id;
	e_network_election_refuse_reason refuse_reason;
	bool alternate_host_valid;
	s_transport_secure_address alternate_host_address;
};

struct s_network_message_time_synchronize
{
	s_transport_secure_identifier session_id;
	dword client_timestamps[2];
	dword authority_timestamps[2];
	word synchronization_stage;
};

struct s_network_message_membership_update_peer_properties
{
	bool peer_name_updated;
	wchar_t peer_name[k_network_session_peer_name_length];
	wchar_t peer_session_name[k_network_session_peer_session_name_length];
	bool peer_map_updated;
	e_network_session_map_status peer_map_status;
	long peer_map_progress_percentage;
	bool peer_connection_updated;
	long estimated_downstream_bandwidth_bps;
	long estimated_upstream_bandwidth_bps;
	e_online_nat_type nat_type;
	s_network_session_peer_connectivity connectivity;
};

struct s_network_message_membership_update_peer
{
	short old_peer_index;
	short new_peer_index;
	s_transport_secure_address peer_address;
	bool peer_properties_updated;
	bool peer_in_session;
	s_network_message_membership_update_peer_properties properties_update;
};

struct s_network_message_membership_update_player
{
	short player_index;
	short player_update_type;
	s_player_identifier player_identifier;
	short peer_index;
	short peer_user_index;
	word player_flags;
	bool player_properties_updated;
	e_controller_index controller_index;
	s_player_configuration desired_player_data;
	s_player_configuration current_player_data;
	dword player_voice_settings;
	dword player_text_chat;
};

struct s_network_message_membership_update
{
	s_transport_secure_identifier session_id;
	long update_number;
	long incremental_update_number;
	bool server_xuid_valid;
	unsigned __int64 server_xuid;
	short peer_update_count;
	short player_update_count;
	s_network_message_membership_update_peer peer_updates[2 * k_network_maximum_machines_per_session];
	s_network_message_membership_update_player player_updates[2 * k_network_maximum_players_per_session];
	bool leader_updated;
	long leader_peer_index;
	bool virtual_couch_host_updated;
	long virtual_couch_host_peer_index;
};

struct s_network_message_peer_properties
{
	s_transport_secure_identifier session_id;
	s_network_session_peer_properties properties;
};

struct s_network_message_delegate_leadership
{
	s_transport_secure_identifier session_id;
	s_transport_secure_address desired_leader_address;
};

struct s_network_message_boot_machine
{
	s_transport_secure_identifier session_id;
	s_transport_secure_address boot_peer_address;
};

struct s_network_message_player_add
{
	s_transport_secure_identifier session_id;
	long user_index;
	s_player_identifier player_identifier;
	word player_flags;
	e_controller_index controller_index;
	s_player_configuration player_data;
	dword player_voice_settings;
	dword player_text_chat;
};

struct s_network_message_player_refuse
{
	s_transport_secure_identifier session_id;
	long user_index;
	s_player_identifier player_identifier;
};

struct s_network_message_player_remove
{
	s_transport_secure_identifier session_id;
	long user_index;
};

struct s_network_message_player_properties
{
	s_transport_secure_identifier session_id;
	long user_index;
	e_controller_index controller_index;
	s_player_configuration player_data;
	dword player_voice_settings;
	dword player_text_chat;
};

struct s_network_message_parameters_update
{
	s_transport_secure_identifier session_id;
	long update_number;
	long incremental_update_number;
	bool server_hosted;
	bool session_mode_valid;
	bool session_mode_request_acknowledgement;
	long session_mode;
	long session_mode_sequence_number;
	bool language_valid;
	e_language language;
	bool privacy_mode_valid;
	long privacy_mode;
	bool maximum_counts_valid;
	long maximum_peer_count;
	long maximum_player_count;
	bool gateway_session_valid;
	bool gateway_session_exists;
	s_transport_secure_identifier gateway_session_id;
	bool start_mode_valid;
	e_network_game_start_mode start_mode;
	bool end_game_valid;
	bool end_game;
	bool map_valid;
	e_campaign_id campaign_id;
	wchar_t scenario_path[k_network_message_scenario_path_length];
	char map_count;
	e_map_id map_ids[k_network_maximum_games_described];
	s_map_id secure_map_ids[k_network_maximum_games_described];
	bool game_instance_valid;
	unsigned __int64 game_instance;
	bool random_seed_valid;
	dword random_seed;
	bool simulation_protocol_valid;
	long simulation_protocol;
	bool variant_valid;
	char variant_count;
	s_game_variant variants[k_network_maximum_games_described];
	bool initial_participants_valid;
	bool initial_participants_exist;
	game_machine_options initial_machines;
	game_player_options initial_players[k_network_maximum_players_per_session];
	bool ui_state_valid;
	s_network_ui_state ui_state;
	bool campaign_difficulty_valid;
	short campaign_difficulty;
	bool countdown_valid;
	bool countdown_running;
	long countdown_timer;
	e_network_game_countdown_delayed_reason countdown_delayed_reason;
	long countdown_delayed_timer;
	s_player_identifier countdown_delayed_culprit;
	bool remote_join_data_valid;
	bool remote_join_data_exists;
	s_network_session_remote_session_join_data remote_join_data;
	bool voice_repeater_peer_index_valid;
	long voice_repeater_peer_index;
	bool text_chat_repeater_peer_index_valid;
	long text_chat_repeater_peer_index;
};

struct s_network_message_virtual_couch_update
{
	s_transport_secure_identifier session_id;
	long update_number;
	long incremental_update_number;
	bool exists;
	bool session_info_updated;
	s_xsession_info xsession_info;
	bool xuids_updated;
	short xuid_count;
	unsigned __int64 xuids[k_network_maximum_players_per_session];
};

struct s_network_message_virtual_couch_request
{
	s_transport_secure_identifier session_id;
	bool exists;
	bool session_info_valid;
	s_xsession_info xsession_info;
	bool xuids_valid;
	short xuid_count;
	unsigned __int64 xuids[k_network_maximum_players_per_session];
};

struct s_network_message_vote_update
{
	s_transport_secure_identifier session_id;
	long update_number;
	long incremental_update_number;
	bool ballot_type_valid;
	e_ballot_type ballot_type;
	bool kicked_player_valid;
	s_player_identifier kicked_player_identifier;
	bool match_valid;
	wchar_t match_variant[k_network_vote_match_name_length];
	wchar_t match_map[k_network_vote_match_name_length];
	bool decision_valid;
	long decision;
	bool sponsor_valid;
	s_player_identifier sponsor_identifier;
	bool vote_totals_valid;
	short votes_for;
	short votes_against;
	short votes_pending;
	bool time_remaining_valid;
	long time_remaining;
};

struct s_network_message_parameters_request
{
	s_transport_secure_identifier session_id;
	bool session_mode_valid;
	long session_mode;
	bool language_valid;
	e_language language;
	bool privacy_mode_valid;
	long privacy_mode;
	bool start_mode_valid;
	e_network_game_start_mode start_mode;
	bool end_game_valid;
	bool end_game;
	bool map_valid;
	e_campaign_id campaign_id;
	wchar_t scenario_path[k_network_message_scenario_path_length];
	char map_count;
	e_map_id map_ids[k_network_maximum_games_described];
	s_map_id secure_map_ids[k_network_maximum_games_described];
	bool simulation_protocol_valid;
	long simulation_protocol;
	bool variant_valid;
	char variant_count;
	s_game_variant variants[k_network_maximum_games_described];
	bool ui_state_valid;
	s_network_ui_state ui_state;
	bool campaign_difficulty_valid;
	short campaign_difficulty;
	bool remote_join_data_valid;
	bool remote_join_data_exists;
	s_network_session_remote_session_join_data remote_join_data;
};

struct s_network_message_countdown_timer
{
	s_transport_secure_identifier session_id;
	bool countdown_running;
	long countdown_timer;
	e_network_game_countdown_delayed_reason delayed_reason;
	s_player_identifier responsible_identifier;
};

struct s_network_message_mode_acknowledge
{
	s_transport_secure_identifier session_id;
	long session_mode;
	long session_mode_sequence_number;
};

struct s_network_message_view_establishment
{
	long establishment_mode;
	long establishment_identifier;
};

struct s_network_message_player_acknowledge
{
	dword player_valid_mask;
	dword player_in_game_mask;
	s_player_identifier player_identifiers[k_network_maximum_players_per_session];
};

/* the game state itself follows */
struct s_network_message_synchronous_gamestate
{
	long gamestate_offset;
	long gamestate_size;
};

struct s_network_message_distributed_game_results
{
	long establishment_identifier;
	long update_number;
	s_game_results_incremental_update incremental_update;
};

/* assertions show header.session_id and payload.metadata; the names of the two types are ours */
struct s_network_text_chat_header
{
	s_transport_secure_identifier session_id;
	unsigned long routed_players;
};

struct s_network_text_chat_payload
{
	unsigned long metadata;
	bool source_is_server;
	s_player_identifier source_player;
	s_player_identifier destination_players[k_network_maximum_players_per_session];
	unsigned long destination_player_count;
	wchar_t text[k_network_text_chat_maximum_length];
};

struct s_network_message_text_chat
{
	s_network_text_chat_header header;
	s_network_text_chat_payload payload;
};

struct s_network_message_test
{
	bool in_sequence;
	long identifier;
};

#endif // __NETWORK_MESSAGES_H__
