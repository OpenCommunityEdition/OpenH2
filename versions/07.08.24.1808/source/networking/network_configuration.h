#ifndef __NETWORK_CONFIGURATION_H__
#define __NETWORK_CONFIGURATION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "input/controllers.h"
#include "networking/logic/storage/network_storage_item.h"
#include "networking/logic/storage/network_storage_queue.h"
#include "networking/network_constants.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "simulation/game_interface/simulation_game_events.h"

/* ---------- constants */

enum
{
	k_ping_interval_count = 9,
	k_ping_interval_size = 100,

	k_network_observer_maximum_connect_attempts = 8,
	k_network_observer_maximum_packet_rate_multipliers = 16,

	/* the names of these are ours */
	k_network_adapter_name_length = 64,
	k_network_maximum_adapters = 16,
	k_transport_qos_probe_type_count = 2
};

enum e_simulation_netdebug_axis
{
	_simulation_netdebug_axis_round_trip_time = 0,
	_simulation_netdebug_axis_packet_rate,
	_simulation_netdebug_axis_bandwidth_bps,
	_simulation_netdebug_axis_packet_loss,
	k_simulation_netdebug_axis_count
};

/* ---------- forward declarations */

enum e_network_storage_item_simulation_type;

/* ---------- types */

struct s_bandwidth_configuration
{
	real bandwidth_outlier_discard_fraction;
	long bandwidth_minimum_measurement_count;
	long bandwidth_safety_margin_bps;
	long bandwidth_minimum_known_good_bps;
	long bandwidth_tracking_minimum_duration_msec;
	real bandwidth_tracking_maximum_satiation;
	long bandwidth_dispute_minimum_count;
	long bandwidth_dispute_threshold_bps;
	long bandwidth_dispute_increase_bps;
	real handoff_bandwidth_weight;
	real handoff_latency_weight;
	real handoff_latency_exponent;
	long upstream_bandwidth_requirement_bps[k_network_maximum_machines_per_session + 1];
	long upstream_bandwidth_desired_bps[k_network_maximum_machines_per_session + 1];
	long minimum_player_restricted_count;
	long minimum_host_upstream_bandwidth_bps;
	long minimum_host_downstream_bandwidth_bps;
	long minimum_host_delegation_advantage_bps;
	long good_host_upstream_bandwidth_bps;
	long good_host_downstream_bandwidth_bps;
	long minimum_voice_repeater_upstream_bandwidth_bps;
	long minimum_voice_repeater_downstream_bandwidth_bps;
	long out_of_game_voice_minimum_bandwidth_bps;
	long out_of_game_voice_channel_bandwidth_bps[k_network_maximum_machines_per_session + 1];
	long in_game_voice_minimum_bandwidth_bps;
	long in_game_voice_channel_bandwidth_bps[k_network_maximum_machines_per_session + 1];
};

struct s_life_cycle_handler_joining_configuration
{
	long network_session_migration_wait_timeout_msec;
	long network_session_migration_disband_timeout_msec;
	long join_remote_squad_player_reservation_timeout_msec;
	long request_migration_start_retry_interval_msec;
	long request_migration_abort_retry_interval_msec;
	long joining_search_qos_bps;
};

struct s_life_cycle_configuration
{
	s_life_cycle_handler_joining_configuration joining;
};

/* How c_matchmaker looks for a game and what the parts of a session's score are worth. Three names are from assertions, the others are ours. */
struct s_logic_matchmaker_configuration
{
	long sessions_requested_from_service;
	dword maximum_failed_search_count;
	long sufficient_qos_result_count;
	long past_game_types_to_consider;
	long past_maps_to_consider;
	dword minimum_past_game_count;
	long map_bonus_multiplier;
	long maximum_map_bonus;
	long game_type_bonus_multiplier;
	long maximum_game_type_bonus;
	long friend_bonus;
	long maximum_friend_bonus;
	long dedicated_server_bonus;
	long favorite_server_bonus;
	long language_bonus[k_language_count][k_language_count];
	long player_count_bonus[k_network_maximum_players_per_session + 1];
	/* a step of 50 msec each */
	long ping_bonus[k_ping_interval_count + 1];
	long search_timeout_msec;
	long qos_timeout_msec;
	long join_timeout_msec;
};

struct s_logic_group_session_configuration
{
	long reservation_timeout_msec;
	long wait_time_suitability_maximum;
	long wait_time_suitability_scale;
	long preferred_squad_size_suitability_bonus;
	long skill_difference_suitability_penalty;
};

struct s_logic_leaderboard_configuration
{
	long arbitration_duration_seconds;
	short win_experience_delta[2 * k_maximum_player_skill_level + 1];
	short loss_experience_delta[2 * k_maximum_player_skill_level + 1];
	long experience_threshold[k_maximum_player_skill_level + 1];
	byte loss_multiplier_percentage[k_maximum_player_skill_level + 1];
	byte win_multiplier_percentage[k_maximum_player_skill_level + 1];
	short loss_experience_bonus[k_maximum_player_skill_level + 1];
	short win_experience_bonus[k_maximum_player_skill_level + 1];
	long stats_refresh_interval_msec;
	long maximum_experience_delta;
	long minimum_experience_delta;
};

struct s_logic_configuration
{
	s_logic_matchmaker_configuration matchmaker;
	s_logic_group_session_configuration group_session;
	s_logic_leaderboard_configuration leaderboard;
};

struct s_session_interface_configuration
{
	long peer_properties_interval_msec;
	long user_addition_interval_msec;
	long user_removal_interval_msec;
	long user_properties_interval_msec;
};

struct s_matchmaking_advertisement_configuration
{
	long advertisement_creation_retry_interval_msec;
	long matchmaking_advertisement_update_interval_msec;
	long qos_listener_update_interval_msec;
	long matchmaking_qos_reply_bandwidth_bps;
	long gateway_out_of_game_qos_reply_bandwidth_bps;
	long gateway_in_game_qos_reply_bandwidth_bps;
	long unknown18; /* 0x018, nothing reads it */
};

struct s_simulation_zoom_relevance
{
	real zoom_0_tolerance;
	real zoom_1_tolerance;
	real zoom_0_relevance_bonus;
	real zoom_1_relevance_bonus;
};

struct s_simulation_control_relevance
{
	real zero_relevance_distance;
	real max_relevance;
	real min_relevance;
	long min_period;
	long max_period;
};

struct s_simulation_position_relevance
{
	real distance_to_player_threshold;
	real aiming_vector_high_tolerance;
	real aiming_vector_medium_tolerance;
	real distance_to_player_medium_tolerance;
};

struct s_simulation_netdebug_configuration
{
	long bar_maximum_count;
	long axis_bounds[k_simulation_netdebug_axis_count][2];
};

struct s_simulation_view_configuration
{
	long game_results_update_interval_msec;
};

struct s_simulation_shared_configuration
{
	real action_persist_time;
};

struct s_simulation_world_configuration
{
	long maximum_catchup_views;
	long join_timeout;
	long maximum_total_join_time;
	real blocking_client_fraction_to_pause;
	long maximum_catchup_attempts;
	long catchup_failure_timeout;
	long client_join_failure_count;
	long client_activation_failure_timeout;
};

struct s_simulation_event_configuration
{
	real constant_priority;
	long cancel_timer_milliseconds;
	real zero_relevance_distance;
	real minimum_priority;
	real maximum_priority;
};

struct s_simulation_entity_creation_configuration
{
	real constant_priority;
	real creation_zero_relevance_distance;
	real creation_minimum_priority;
	real creation_maximum_priority;
};

struct s_simulation_entity_update_configuration
{
	real constant_priority;
	real zero_relevance_distance;
	real minimum_relevance;
	real maximum_relevance;
	long minimum_period;
	long maximum_period;
	real normal_minimum_priority;
	real normal_maximum_priority;
	long delayed_time_threshold;
	real delayed_minimum_priority;
	real delayed_maximum_priority;
	real maximum_priority;
	real player_priority;
	real dead_priority;
	real in_motion_by_unit;
};

struct s_simulation_entity_configuration
{
	s_simulation_entity_creation_configuration creation_configuration;
	s_simulation_entity_update_configuration update_configuration;
};

/* how far an object may be from the position that the authority sends before it is moved there; the names are ours after those of 2004's constants */
struct s_simulation_position_update_configuration
{
	real object_corrective_accept_tolerance;
	real object_predicted_accept_tolerance;
	real vehicle_corrective_accept_tolerance;
	real vehicle_predicted_accept_tolerance;
};

struct s_simulation_configuration
{
	s_simulation_zoom_relevance zoom_relevance;
	s_simulation_control_relevance control_relevance;
	s_simulation_position_relevance position_relevance;
	s_simulation_netdebug_configuration netdebug;
	s_simulation_view_configuration view;
	s_simulation_shared_configuration shared;
	s_simulation_world_configuration world;
	s_simulation_event_configuration events[k_simulation_event_type_count];
	s_simulation_entity_configuration entities[k_simulation_entity_type_count];
	s_simulation_position_update_configuration position_update;
};

struct s_event_manager_view_configuration
{
	long replication_event_maximum_blocked_time;
};

struct s_replication_control_view
{
	real base_non_player_motion_priority;
	long max_priority_threshold;
	real max_priority;
	real medium_priority_base;
	real medium_priority_relevance_scale;
	real min_priority_base;
	real min_priority_relevance_scale;
};

struct s_replication_configuration
{
	s_event_manager_view_configuration event_manager_view;
	s_replication_control_view replication_control_view;
};

struct s_session_configuration
{
	long join_request_interval_msec;
	long join_secure_connection_timeout_msec;
	long join_initial_update_timeout_msec;
	long join_abort_interval_msec;
	long join_abort_timeout_msec;
	long host_rejoin_accept_timeout_msec;
	long leave_timeout_msec;
	long leave_request_interval_msec;
	long host_handoff_initiate_timeout_msec;
	/* the name is ours: how long the host waits for the eligible peers to be up to date */
	long host_handoff_eligible_timeout_msec;
	long host_handoff_selection_delay_msec;
	long host_handoff_selection_timeout_msec;
	long host_transition_timeout_msec;
	long host_reestablish_timeout_msec;
	long election_failsafe_timeout_msec;
	long election_peer_timeout_msec;
	long election_ignore_dissension_msec;
	long guaranteed_election_send_interval_msec;
	long time_synchronization_interval_msec;
	long time_synchronization_retry_msec;
};

struct s_observer_configuration
{
	long secure_connect_attempts;
	long secure_connect_intervals[k_network_observer_maximum_connect_attempts];
	long connect_attempts;
	long connect_intervals[k_network_observer_maximum_connect_attempts];
	long non_simulation_reconnect_attempts;
	long non_simulation_reconnect_intervals[k_network_observer_maximum_connect_attempts];
	long death_recovery_time;
	long heartbeat_send_timeout;
	long connection_active_send_timeout;
	long connection_alive_send_timeout;
	long connection_alive_receive_timeout;
	long connection_drop_minimum_active_time;
	long connection_drop_receive_timeout;
	long minimum_undesired_connection_timeout_msec;
	long maximum_undesired_connection_timeout_msec;
	real safety_window_threshold;
	real safety_packet_interval;
	real safety_packet_maximum_interval;
	long packet_rate_multiplier_count;
	real packet_rate_multipliers[k_network_observer_maximum_packet_rate_multipliers];
	long packet_window_minimum_bytes;
	real voice_fraction_authority;
	real voice_fraction_client;
	real voice_fraction_non_simulation;
	real voice_maximum_packet_rate;
	long voice_receive_fast_acknowledge_time;
	long bandwidth_interval;
	long loss_detection_window_size;
	long flood_max_aperture_msec;
	real flood_packet_fraction;
	long desired_payload_bytes_out_of_game;
	long desired_payload_bytes_simulation;
	real desired_minimum_packet_rate_multiplier;
	long minimum_bandwidth_bps;
	long bandwidth_adjust_interval;
	real bandwidth_flood_channel_fraction;
	long bandwidth_flood_check_threshold;
	long bandwidth_flood_backoff_kbps;
	long bandwidth_flood_backoff_repeat_interval;
	long bandwidth_clear_check_threshold;
	long bandwidth_check_threshold_maximum;
	long bandwidth_initial_backoff_kbps;
	long bandwidth_known_good_minimum_kbps;
	long bandwidth_increment_known_bad_threshold_kbps;
	long bandwidth_increment_kbps;
	bool generate_stream_events;
	long observer_stream_expansion_interval_msec;
	long stream_minimum_bps;
	long stream_maximum_bps;
	long stream_initial_startup_msec;
	long stream_initial_bps;
	long stream_initial_total_bps_unreliable;
	long stream_initial_total_bps_reliable;
	long stream_initial_minimum_bps_per_stream;
	long stream_rtt_noise_msec;
	long stream_minimum_rtt_msec;
	long stream_rtt_average_gain_bits;
	long stream_loss_window_size;
	real stream_loss_throttle_fraction;
	long stream_throttle_rtt_multiplier;
	real stream_throttle_reduce_multiplier;
	long stream_throttle_cookie_event_count;
	long stream_throttle_cookie_backoff_threshold;
	long stream_bandwidth_step_bps;
	real stream_bandwidth_step_max_fraction;
	long stream_bandwidth_backoff_bps;
	real stream_bandwidth_backoff_max_fraction;
	long stream_period_maximum_msec;
	long stream_growth_period_minimum_msec;
	long stream_throughput_recording_period_minimum_msec;
	long stream_throughput_satiated_bandwidth_bps;
	real stream_throughput_satiated_stream_fraction;
	long stream_satiation_timeout_msec;
	long stream_congestion_bandwidth_average_gain_bits;
	long stream_congestion_offender_bandwidth_increment_bps;
	long stream_congestion_offender_timeout_msec;
	long stream_growth_maximum_count;
	real stream_growth_maximum_fraction;
	real stream_growth_desire_maximum;
	long stream_growth_desire_delay_multiplier;
	real stream_growth_desire_penalty_bandwidth_multiplier;
	long stream_growth_out_of_game_maximum_rtt_increase_msec;
	long stream_growth_simulation_maximum_rtt_increase_msec;
	long stream_non_growth_simulation_maximum_rtt_increase_msec;
	long stream_growth_backoff_rtt_event_threshold;
	long stream_growth_incremental_rtt_event_threshold;
	long stream_growth_incremental_rtt_increase_msec;
	long stream_cautious_expansion_limited_periods_count;
	long stream_cautious_expansion_instability_timeout_msec;
	long stream_bandwidth_event_sample_count;
	long stream_bandwidth_event_limitation_bps;
	real stream_bandwidth_event_constriction_fraction;
	long unknown200; /* 0x200, nothing reads it */
};

struct s_channel_configuration
{
	long connect_request_interval_msec;
	long connect_request_count;
	long connect_request_timeout_msec;
	long establish_timeout_msec;
	long packet_statistics_interval;
};

struct s_connection_configuration
{
	long sequence_advance_rate;
	long discard_ancient_reply_sequence_threshold;
	long packet_skipped_outoforder_threshold;
	long retain_lost_packets_msec;
	long latency_average_gain_bits;
	long latency_deviation_gain_bits;
	long timeout_deviations;
	long timeout_minimum_tolerance_msec;
	long timeout_minimum_msec;
	long initial_latency_minimum_msec;
	long initial_latency_average_msec;
	long initial_latency_deviation_msec;
	long initial_timeout_msec;
	long backoff_increment_msec;
	long backoff_max_msec;
	long backoff_decrement_msec;
	real bandwidth_warning_latency_multiplier;
	long bandwidth_warning_latency_minimum_increase;
};

struct s_delivery_configuration
{
	s_channel_configuration channel;
	s_connection_configuration connection;
};

struct s_transport_configuration
{
	bool change_online_port; /* the names of the ports are ours */
	word online_port;
	word system_link_port;
	long address_resolution_timeout_msec;
	/* by the kind of the lookup, the names are ours */
	long qos_probe_count[k_transport_qos_probe_type_count];
	long qos_probe_bps[k_transport_qos_probe_type_count];
};

struct s_voice_configuration
{
	real push_to_talk_inactivity_threshold_seconds;
	real maximum_push_to_talk_time_seconds;
	bool clients_can_be_preferred_consumers_of_voice_repeater;
};

struct s_data_mine_configuration
{
	long ui_upload_record_threshold;
	long ui_upload_time_threshold;
	bool record_uploads_prevent_game_from_starting;
};

struct s_griefer_configuration
{
	dword betrayal_decrement_time;
	dword eject_decrement_time;
	real betrayal_cutoff;
	long ejection_cutoff;
	real friendly_assist_amount;
};

struct s_network_memory_configuration
{
	long network_heap_large_size;
	long network_heap_small_size;
};

struct s_clan_configuration
{
	long clan_data_refresh_time_seconds;
	long clan_member_list_refresh_time_seconds;
};

struct s_network_adapter
{
	char name[k_network_adapter_name_length];
	wchar_t friendly_name[k_network_adapter_name_length];
	wchar_t description[k_network_adapter_name_length];
};

struct s_network_adapter_configuration
{
	long adapter_count;
	bool adapter_selected;
	long selected_adapter_index;
	s_network_adapter adapters[k_network_maximum_adapters];
};

struct s_network_configuration : s_network_storage_file_header
{
	s_bandwidth_configuration bandwidth;
	s_life_cycle_configuration life_cycle;
	s_logic_configuration logic;
	s_session_interface_configuration session_interface;
	s_matchmaking_advertisement_configuration matchmaking_advertisement;
	s_simulation_configuration simulation;
	s_replication_configuration replication;
	s_session_configuration session;
	s_observer_configuration observer;
	s_delivery_configuration delivery;
	s_transport_configuration transport;
	s_voice_configuration voice;
	s_data_mine_configuration data_mine;
	s_griefer_configuration griefer_config;
	s_network_memory_configuration memory;
	s_clan_configuration clan;
	s_network_adapter_configuration adapter;
};

/* ---------- prototypes */

void network_configuration_initialize(void);
void network_configuration_dispose(void);
bool network_configuration_ready(void);
void network_configuration_clear_ready_flag(void);
bool network_configuration_downloading(real *progress_ratio);
bool network_configuration_start_download(e_controller_index controller_index);
void network_configuration_set_simulation_type(e_network_storage_item_simulation_type simulation_type);
bool network_configuration_is_default(void);
void network_configuration_enumerate_adapters(void);
long network_configuration_get_adapter_count(void);
void network_configuration_select_adapter(long adapter_index);
bool network_configuration_get_adapter_display_name(long adapter_index, wchar_t *string, unsigned long string_count);
s_simulation_event_configuration const *network_configuration_get_event_configuration(long event_type);
real network_configuration_get_event_zero_relevance_distance(long event_type);
s_simulation_entity_configuration const *network_configuration_get_entity_configuration(long entity_type);
s_simulation_entity_creation_configuration const *network_configuration_get_entity_creation_configuration(long entity_type);
s_simulation_entity_update_configuration const *network_configuration_get_entity_update_configuration(long entity_type);
long network_configuration_get_adapter_index(void);
char const *network_configuration_get_adapter_name(long adapter_index);

/* ---------- globals */

extern s_network_configuration g_network_configuration;
extern bool disable_network_configuration_download;

#endif // __NETWORK_CONFIGURATION_H__
