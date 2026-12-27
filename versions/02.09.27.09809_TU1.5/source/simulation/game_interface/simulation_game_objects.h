#ifndef __SIMULATION_GAME_OBJECTS_H__
#define __SIMULATION_GAME_OBJECTS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "models/render_model_definitions.h"
#include "saved_games/player_profile.h"
#include "simulation/game_interface/simulation_game_object_constants.h"
#include "simulation/simulation_entity_definition.h"

/* ---------- constants */

enum
{
	_simulation_object_interpolation_relative_position_valid_bit = 0,
	_simulation_object_interpolation_orientation_valid_bit,
	k_simulation_object_interpolation_count
};

/* ---------- forward declarations */

struct object_placement_data;

/* ---------- types */

struct s_simulation_object_interploation_data
{
	unsigned long flags;
	real_point3d relative_position;
	real_vector3d up;
	real_vector3d forward;
};

struct s_simulation_object_creation_data
{
	long scenario_datum_index;
	long object_definition_index;
	char multiplayer_spawn_monitor_index;
	byte unknown9[0x3];
	s_emblem_info emblem_info;
};

struct s_simulation_object_state_data
{
	real_point3d position;
	real_vector3d forward;
	real_vector3d up;
	real scale;
	real_vector3d translational_velocity;
	real_vector3d angular_velocity;
	real body_vitality;
	bool body_stun_ticks_is_zero;
	real shield_vitality;
	bool shield_stun_ticks_is_zero;
	bool dead;
	short owner_team_index;
	byte region_count;
	byte region_state[MAXIMUM_REGIONS_PER_MODEL];
	byte constraint_count;
	word destroyed_constraints;
	word loosened_constraints;
	s_simulation_object_interploation_data interpolation_data;
};

class c_simulation_object_entity_definition :
	public c_simulation_entity_definition
{
public:
	virtual bool entity_replication_required_for_view_activation(s_simulation_entity const *entity);
	virtual bool entity_attached_to_object(s_simulation_entity const *entity);
	virtual void build_creation_data(s_simulation_entity const *entity, long creation_data_size, void *creation_data);
	virtual bool build_updated_state_data(s_simulation_entity const *entity, unsigned long *update_mask, long update_state_data_size, void *update_state_data);
	virtual bool create_game_entity(s_simulation_entity *entity, long creation_data_size, void const *creation_data, unsigned long initial_update_mask, long initial_state_data_size, void const *initial_state_data);
	virtual bool update_game_entity(s_simulation_entity *entity, unsigned long update_mask, long update_state_data_size, void const *update_state_data);
	virtual bool delete_game_entity(s_simulation_entity *entity);
	virtual bool promote_entity_to_authority(s_simulation_entity *entity);
	virtual void build_object_creation_data(long object_index, long creation_data_size, void *creation_data) = 0;
	virtual unsigned long handle_object_update(long object_index, unsigned long update_mask, long state_data_size, void *state_data) = 0;
	virtual bool object_required_to_join_game(long object_index) = 0;
	virtual long create_object(long creation_data_size, void const *creation_data, unsigned long *initial_update_mask, long initial_state_data_size, void const *initial_state_data) = 0;
	virtual bool handle_delete_object(long object_index) = 0;
	virtual void apply_object_update(long object_index, unsigned long update_mask, long state_data_size, void const *state_data) = 0;
	virtual bool promote_object_to_authority(long object_index) = 0;
	virtual bool ensure_object_position_update_quantization_inside_bsp() = 0;
	virtual bool get_object_interpolation_data(long state_data_size, void const *state_data, s_simulation_object_interploation_data *object_interpolation_data_out) = 0;
	virtual void set_object_interpolation_data(long state_data_size, void *state_data, s_simulation_object_interploation_data const *object_interpolation_data) = 0;

protected:
	void object_rotate_entity_index(s_simulation_entity const *entity);
	long object_creation_required_bits();
	void object_calculate_update_requirements(s_simulation_entity const *entity, s_entity_update_data const *update_data, long *out_minimum_required_bits);
	void object_write_update_description_to_string(s_simulation_entity const *entity, s_entity_update_data const *update_data, long buffer_length, char *buffer);
	void object_build_creation_data(long object_index, s_simulation_object_creation_data *object_creation_data);
	bool object_build_baseline_state_data(s_simulation_object_creation_data const *object_creation_data, s_simulation_object_state_data *object_baseline_state_data);
	bool object_setup_placement_data(s_simulation_object_creation_data const *object_creation_data, s_simulation_object_state_data const *object_state_data, unsigned long *initial_update_mask, object_placement_data *placement_data);
	long object_create_object(s_simulation_object_creation_data const *object_creation_data, s_simulation_object_state_data const *object_state_data, unsigned long *initial_update_mask, object_placement_data *placement_data);
	unsigned long object_handle_update(long object_index, unsigned long update_mask, s_simulation_object_state_data *object_state_data);
	void object_apply_update(long object_index, unsigned long update_mask, s_simulation_object_state_data const *object_state_data);
	void object_creation_encode(s_simulation_object_creation_data const *object_creation_data, c_bitstream *packet);
	bool object_creation_decode(s_simulation_object_creation_data *object_creation_data, c_bitstream *packet);
	bool object_update_encode(bool initial_update, unsigned long update_mask, unsigned long *update_mask_written, s_simulation_object_state_data const *object_state_data, c_bitstream *packet, long must_leave_space_bits, bool ensure_position_update_quantization_inside_bsp);
	bool object_update_decode(bool initial_update, unsigned long *update_mask, s_simulation_object_state_data *object_state_data, c_bitstream *packet);
	bool object_state_compare(s_simulation_object_state_data *object_state_data_a, s_simulation_object_state_data *object_state_data_b);
	bool object_creation_compare(s_simulation_object_creation_data *object_creation_data_a, s_simulation_object_creation_data *object_creation_data_b);

private:
	long object_create_object_by_scenario_datum_index(s_simulation_object_creation_data const *object_creation_data);
};

/* ---------- prototypes */

long simulation_object_get_authoritative_entity(long object_index);
long simulation_object_get_predictive_entity(long object_index);
long simulation_object_get_replicated_object_from_entity(long entity_index);

#endif // __SIMULATION_GAME_OBJECTS_H__
