#ifndef __SIMULATION_GAME_STATBORG_H__
#define __SIMULATION_GAME_STATBORG_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_engine.h"
#include "game/game_statborg.h"
#include "game/players.h"
#include "simulation/simulation_entity_definition.h"

/* ---------- constants */

enum e_simulation_game_statborg_update
{
	_simulation_game_statborg_update_first_player_bit = 0,
	_simulation_game_statborg_update_last_player_bit = _simulation_game_statborg_update_first_player_bit + k_maximum_players - 1,
	_simulation_game_statborg_update_first_team_bit,
	_simulation_game_statborg_update_last_team_bit = _simulation_game_statborg_update_first_team_bit + k_multiplayer_team_count - 1,
	k_simulation_game_statborg_update_flag_count
};

/* ---------- forward declarations */

class c_bitstream;
struct s_simulation_entity;
struct s_simulation_view_telemetry_data;

/* ---------- types */

struct s_simulation_game_statborg_data
{
	short stats[k_statborg_entry_total_stat_count];
};

struct s_simulation_game_statborg_state_data
{
	s_simulation_game_statborg_data player_data[k_maximum_players];
	s_simulation_game_statborg_data team_data[k_multiplayer_team_count];
};

class c_simulation_game_statborg_entity_definition :
	public c_simulation_entity_definition
{
public:
	~c_simulation_game_statborg_entity_definition()
	{
	}

	virtual long entity_type();
	virtual char const *entity_type_name();
	virtual long state_data_size();
	virtual long creation_data_size();
	virtual long update_flag_count();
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

extern c_simulation_game_statborg_entity_definition g_simulation_game_statborg_entity_definition;

#endif // __SIMULATION_GAME_STATBORG_H__
