#ifndef __SIMULATION_H__
#define __SIMULATION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum e_simulation_status
{
	_simulation_state_unknown = 0,
	_simulation_state_local_connection,
	_simulation_state_loading_map,
	_simulation_state_running,
	_simulation_state_host_waiting_for_peers,
	_simulation_state_host_handoff,
	_simulation_state_host_leaving,
	_simulation_state_host_reestablish,
	_simulation_state_peer_electing_new_host,
	_simulation_state_peer_connecting,
	_simulation_state_peer_simulation_joining,
	_simulation_state_peer_session_joining,
	_simulation_state_peer_join_abort,
	_simulation_state_peer_leaving,
	k_simulation_state_count
};

/* ---------- forward declarations */

struct s_machine_identifier;
struct player_action;
class c_simulation_type_collection;
class c_simulation_view;
class c_simulation_world;
struct s_simulation_player_netdebug_data;
struct simulation_machine_update;
struct simulation_player_update;
struct simulation_update;
struct unit_control_data;

/* ---------- prototypes */

void simulation_notify_gamestate_flush(long game_state_proc_flags);
void simulation_prepare_to_load_saved_game(long game_state_proc_flags);
void simulation_initialize_for_saved_game(long game_state_proc_flags);
void simulation_stop();
void simulation_update();
void simulation_update_pregame();
bool simulation_in_progress();
bool simulation_starting_up();
void simulation_debug_render();
void simulation_player_left_game(long player_index);
bool simulation_get_machine_active_in_game(s_machine_identifier const *machine_identifier);
bool simulation_get_machine_bandwidth_event_counters(s_machine_identifier const *machine_identifier, long bandwidth_event_type_count, long *bandwidth_event_counters);
void simulation_process_input(unsigned long user_action_mask, player_action const *user_actions);
void simulation_player_joined_game(long player_index);
bool simulation_reset_in_progress();
void simulation_process_actor_control(long simulation_actor_index, unit_control_data const *actor_control);
void simulation_initialize();
void simulation_dispose();
void simulation_initialize_for_new_map();
void simulation_dispose_from_old_map();
void simulation_notify_players_created();
void simulation_build_update(struct simulation_update *update);
void simulation_apply_before_game(struct simulation_update const *update);
void simulation_apply_after_game(struct simulation_update const *update);
void simulation_record_update(struct simulation_update const *update);
void simulation_start();
bool simulation_format_player_netdebug_data(long player_index, s_simulation_player_netdebug_data const *netdebug_data, long *filled_bar_count);
bool simulation_boot_machine(s_machine_identifier const *machine_identifier, bool notify = true);
bool simulation_update_player_netdebug_data(long player_index, s_simulation_player_netdebug_data *netdebug_data);
bool simulation_get_machine_is_host(s_machine_identifier const *machine_identifier);
bool simulation_get_machine_connectivity(s_machine_identifier const *machine_identifier);
long simulation_time_get_maximum_available(bool *match_remote_time);
void simulation_fatal_error();
bool simulation_aborted();
void simulation_end();
e_simulation_status simulation_get_status();
c_simulation_view *simulation_get_remote_view_by_channel(long channel_index);
void simulation_prepare_to_send();
c_simulation_world *simulation_get_world();
c_simulation_type_collection *simulation_get_type_collection();
void simulation_reset();
void simulation_invalidate();
void simulation_abort_reset();
void simulation_build_machine_update(bool *machine_update_valid, simulation_machine_update *machine_update);
void simulation_build_player_updates(long *player_update_count, long maximum_player_update_count, simulation_player_update *player_updates);
void simulation_notify_channel_closure(void *simulation_context);
void simulation_add_view_to_world(long view_type, s_machine_identifier const *remote_machine_identifier, long remote_machine_index, char const *remote_machine_name);
void simulation_remove_view_from_world(c_simulation_view *view);
bool simulation_update_write_to_buffer(struct simulation_update const *update, long buffer_size, byte *buffer, long *out_update_length);
bool simulation_update_read_from_buffer(struct simulation_update *update, long buffer_size, byte const *buffer);

/* ---------- globals */

extern long g_simulation_bandwidth_eater;
extern bool g_simulation_disable_replicated_aim_assist;
extern bool g_simulation_entity_validate;
extern bool g_simulation_status_views;
extern bool g_simulation_status_world;

#endif // __SIMULATION_H__
