#ifndef __SIMULATION_GAME_ENGINE_PLAYER_H__
#define __SIMULATION_GAME_ENGINE_PLAYER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_engine.h"
#include "math/real_math.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "simulation/simulation_entity_definition.h"

/* ---------- constants */

/* Which parts of a player simulation_action_game_engine_player_update sends. */
enum e_simulation_game_engine_player_update_flag
{
	_simulation_game_engine_player_update_respawn_timer_and_dead_location_bit = 0,
	_simulation_game_engine_player_update_speed_multiplier_bit,
	_simulation_game_engine_player_update_waypoint_action_bit,
	_simulation_game_engine_player_update_blocking_teleporter_bit,
	_simulation_game_engine_player_update_network_debug_bit,
	_simulation_game_engine_player_update_lives_remaining_bit,
	_simulation_game_engine_player_update_last_betrayer_bit,
	_simulation_game_engine_player_update_respawn_timer_bit,
	_simulation_game_engine_player_update_vehicle_entrance_ban_bit,
	_simulation_game_engine_player_update_active_in_game_bit,
	_simulation_game_engine_player_update_sitting_out_bit,
	k_simulation_game_engine_player_update_flag_count
};

/* ---------- types */

struct s_simulation_game_engine_player_creation_data
{
	short absolute_player_index;
};

struct s_simulation_game_engine_player_state_data
{
	char waypoint_action;
	long respawn_timer;
	real_point3d last_living_location;
	real speed_multiplier;
	bool blocking_teleporter;
	short lives_remaining;
	long last_betrayer_absolute_index;
	word respawn_timer_seconds;
	bool vehicle_entrance_ban;
	bool active_in_game;
	bool sitting_out;
	s_simulation_player_netdebug_data netdebug_data;
};

class c_simulation_game_engine_player_entity_definition :
	public c_simulation_entity_definition
{
public:
	~c_simulation_game_engine_player_entity_definition()
	{
	}

	virtual long entity_type()
	{
		return _simulation_entity_type_game_engine_player;
	}

	virtual char const *entity_type_name()
	{
		return "game-engine-player";
	}

	virtual long state_data_size()
	{
		return sizeof(s_simulation_game_engine_player_state_data);
	}

	virtual long creation_data_size()
	{
		return sizeof(s_simulation_game_engine_player_creation_data);
	}

	virtual long update_flag_count()
	{
		return k_simulation_game_engine_player_update_flag_count;
	}

	virtual unsigned long initial_update_mask();
	virtual bool entity_replication_required_for_view_activation(s_simulation_entity const *entity);
	virtual bool entity_attached_to_object(s_simulation_entity const *entity);
	virtual bool entity_can_be_created(s_simulation_entity const *entity, s_simulation_view_telemetry_data const *telemetry_data);
	virtual void creation_minimum_required_bits(s_simulation_entity const *entity, s_simulation_view_telemetry_data const *telemetry_data, long *minimum_required_bits);
	virtual void write_creation_description_to_string(s_simulation_entity const *entity, s_simulation_view_telemetry_data const *telemetry_data, long buffer_length, char *buffer);
	virtual void update_minimum_required_bits(s_simulation_entity const *entity, s_entity_update_data const *update_data, long *out_minimum_required_bits);
	virtual void write_update_description_to_string(s_simulation_entity const *entity, s_entity_update_data const *update_data, long buffer_length, char *buffer);
	virtual void entity_creation_encode(long creation_data_size, void const *creation_data, s_simulation_view_telemetry_data const *telemetry_data, c_bitstream *packet);
	virtual bool entity_creation_decode(long creation_data_size, void *creation_data, c_bitstream *packet);
	virtual bool entity_update_encode(bool initial_update, unsigned long update_mask, unsigned long *update_mask_written, long state_data_size, void const *state_data, s_simulation_view_telemetry_data const *telemetry_data, c_bitstream *packet, long must_leave_space_bits);
	virtual bool entity_update_decode(bool initial_update, unsigned long *update_mask, long state_data_size, void *state_data, c_bitstream *packet);
	virtual bool entity_state_lossy_compare(void *state_data_a, void *state_data_b, long state_data_size);
	virtual bool entity_creation_lossy_compare(void *creation_data_a, void *creation_data_b, long creation_data_size);
	virtual void build_creation_data(s_simulation_entity const *entity, long creation_data_size, void *creation_data);
	virtual bool build_baseline_state_data(long creation_data_size, void const *creation_data, long baseline_state_data_size, void *baseline_state_data);
	virtual bool build_updated_state_data(s_simulation_entity const *entity, unsigned long *update_mask, long update_state_data_size, void *update_state_data);
	virtual void rotate_entity_indices(s_simulation_entity const *entity);
	virtual bool create_game_entity(s_simulation_entity *entity, long creation_data_size, void const *creation_data, unsigned long initial_update_mask, long initial_state_data_size, void const *initial_state_data);
	virtual bool update_game_entity(s_simulation_entity *entity, unsigned long update_mask, long update_state_data_size, void const *update_state_data);
	virtual bool delete_game_entity(s_simulation_entity *entity);
	virtual bool promote_entity_to_authority(s_simulation_entity *entity);
};

/* ---------- globals */

extern c_simulation_game_engine_player_entity_definition g_simulation_game_engine_player_entity_definition;

#endif // __SIMULATION_GAME_ENGINE_PLAYER_H__
