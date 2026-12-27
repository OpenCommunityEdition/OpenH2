#ifndef __SIMULATION_GAME_ENGINE_GLOBALS_H__
#define __SIMULATION_GAME_ENGINE_GLOBALS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_engine.h"
#include "simulation/simulation_entity_definition.h"
#include "simulation/simulation_event_definition.h"

/* ---------- constants */

enum
{
	_simulation_game_engine_update_team_mapping_bit = 0,
	_simulation_game_engine_update_current_state_bit,
	_simulation_game_engine_update_game_finished_bit,
	_simulation_game_engine_update_current_round_bit,
	_simulation_game_engine_update_round_timer_bit,
	k_simulation_game_engine_update_flag_count
};

/* ---------- types */

struct s_game_engine_state_data
{
	word initial_teams;
	word valid_team_designators;
	word valid_teams;
	word active_teams;
	word ever_active_teams;
	short initial_team_count;
	short team_designator_to_team_index[k_multiplayer_team_designator_count];
	byte current_state;
	bool game_finished;
	short round_index;
	short round_timer;
};

struct s_game_engine_request_boot_player_event_data
{
	long booted_player_index;
	long booting_player_index;
};

class c_simulation_game_engine_globals_definition :
	public c_simulation_entity_definition
{
public:
	virtual long creation_data_size();
	virtual bool entity_replication_required_for_view_activation(s_simulation_entity const *entity);
	virtual bool entity_attached_to_object(s_simulation_entity const *entity);
	virtual bool entity_can_be_created(s_simulation_entity const *entity, s_simulation_view_telemetry_data const *telemetry_data);
	virtual void creation_minimum_required_bits(s_simulation_entity const *entity, s_simulation_view_telemetry_data const *telemetry_data, long *minimum_required_bits);
	virtual void write_creation_description_to_string(s_simulation_entity const *entity, s_simulation_view_telemetry_data const *telemetry_data, long buffer_length, char *buffer);
	virtual void entity_creation_encode(long creation_data_size, void const *creation_data, s_simulation_view_telemetry_data const *telemetry_data, c_bitstream *packet);
	virtual bool entity_creation_decode(long creation_data_size, void *creation_data, c_bitstream *packet);
	virtual bool entity_creation_lossy_compare(void *creation_data_a, void *creation_data_b, long creation_data_size);
	virtual void build_creation_data(s_simulation_entity const *entity, long creation_data_size, void *creation_data);
	virtual bool build_baseline_state_data(long creation_data_size, void const *creation_data, long baseline_state_data_size, void *baseline_state_data);
	virtual bool build_updated_state_data(s_simulation_entity const *entity, unsigned long *update_mask, long update_state_data_size, void *update_state_data);
	virtual void rotate_entity_indices(s_simulation_entity const *entity);
	virtual bool create_game_entity(s_simulation_entity *entity, long creation_data_size, void const *creation_data, unsigned long initial_update_mask, long initial_state_data_size, void const *initial_state_data);
	virtual bool update_game_entity(s_simulation_entity *entity, unsigned long update_mask, long update_state_data_size, void const *update_state_data);
	virtual bool delete_game_entity(s_simulation_entity *entity);
	virtual bool promote_entity_to_authority(s_simulation_entity *entity);

	long global_update_minimum_required_bits(s_entity_update_data const *update_data);
	void global_update_write_description_to_string(s_entity_update_data const *update_data, long buffer_length, char *buffer);
	bool global_update_encode(unsigned long update_mask, unsigned long *update_mask_written, s_game_engine_state_data const *state_data, c_bitstream *packet, long must_leave_space_bits);
	bool global_update_decode(unsigned long *update_mask, s_game_engine_state_data *state_data, c_bitstream *packet);
	bool global_state_compare(s_game_engine_state_data *state_data_a, s_game_engine_state_data *state_data_b);
};

class c_simulation_game_engine_event_definition :
	public c_simulation_event_definition
{
public:
	virtual long event_type();
	virtual char const *event_type_name();
	virtual long payload_size();
	virtual long number_of_entity_references();
	virtual bool reference_delays_entity_deletion();
	virtual bool event_can_be_transmitted(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data);
	virtual void minimum_required_bits(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, long *minimum_required_bits);
	virtual real calculate_relevance(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance);
	virtual void write_description_to_string(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance, long buffer_length, char *buffer);
	virtual void event_payload_encode(long payload_size, void const *payload, c_bitstream *packet);
	virtual bool event_payload_decode(long payload_size, void *payload, c_bitstream *packet);
	virtual bool apply_game_event(long entity_reference_count, long const *entity_reference_indices, long payload_size, void const *payload);
};

class c_simulation_game_engine_request_boot_player_event_definition :
	public c_simulation_event_definition
{
public:
	virtual long event_type();
	virtual char const *event_type_name();
	virtual long payload_size();
	virtual long number_of_entity_references();
	virtual bool reference_delays_entity_deletion();
	virtual bool event_can_be_transmitted(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data);
	virtual void minimum_required_bits(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, long *out_minimum_required_bits);
	virtual real calculate_relevance(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance);
	virtual void write_description_to_string(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance, long buffer_length, char *buffer);
	virtual void event_payload_encode(long payload_size, void const *payload, c_bitstream *packet);
	virtual bool event_payload_decode(long payload_size, void *payload, c_bitstream *packet);
	virtual bool apply_game_event(long entity_reference_count, long const *entity_reference_indices, long payload_size, void const *payload);
};

/* ---------- globals */

extern c_simulation_game_engine_event_definition g_simulation_game_engine_event_definition;
extern c_simulation_game_engine_request_boot_player_event_definition g_simulation_game_engine_request_boot_player_event_definition;

#endif // __SIMULATION_GAME_ENGINE_GLOBALS_H__
