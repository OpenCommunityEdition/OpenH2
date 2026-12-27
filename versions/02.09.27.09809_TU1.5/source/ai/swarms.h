#ifndef __SWARMS_H__
#define __SWARMS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/ai_flocks.h"
#include "math/real_math.h"
#include "memory/data.h"

/* ---------- constants */

enum
{
	k_maximum_swarms_per_map = 32
};

enum
{
	_swarm_creature_attached_to_object_bit = 0,
	k_swarm_creature_flag_count
};

/* actor_swarm_orders.action */
enum
{
	_swarm_action_none = 0,
	_swarm_action_attack_target,
	_swarm_action_swarm_target,
	_swarm_action_hound,
	_swarm_action_attached_to_enemy,
	_swarm_action_infect,
	_swarm_action_scatter,
	_swarm_action_obey,
	k_swarm_action_count
};

/* actor_swarm_orders.target_type */
enum
{
	_swarm_target_none = 0,
	_swarm_target_object,
	_swarm_target_prop,
	_swarm_target_actor,
	k_swarm_target_count
};

/* ---------- macros */

#define swarm_get(index) (DATUM_GET(swarm_data, index, swarm_datum))

/* ---------- forward declarations */

struct actor_starting_location_definition;
struct creature_datum;

/* ---------- types */

struct swarm_creature_state
{
	short flags;
	long actor_index;
	long swarm_index;
	long next_swarm_creature_index;
	long combat_target_prop_index;
	real_point3d position;
	long surface_index;
	short last_action;
	short action_ticks;
	obey_individual_simple_control obey;
	short attack_delay_ticks;
	long infection_target_pref_index;
	short infection_target_type;
	bool centering;
	bool jump_targeted;
	real_vector3d jump_velocity;
	s_perlin_state perlin;
	real_vector3d desired_forward;
	real_vector3d desired_up;
	real_vector3d throttle;
	bool animation_request;
	string_id animation_state_name;
	string_id animation_mode_name;
};

struct swarm_datum
{
	short identifier;
	long actor_index;
	real_point3d swarm_center;
	short member_count;
	short original_member_count;
	long first_swarm_creature_index;
	short num_killed;
	long last_kill_time;
	real_point3d anchor;
	bool anchor_valid;
	bool connected_to_spawner;
};

struct swarm_iterator
{
	c_data_iterator<swarm_datum> iterator;
	long index;
};

struct swarm_creature_iterator
{
	long next_creature_index;
	long creature_index;
};

/* ---------- prototypes */

long swarm_perception_creature_from_swarm(long swarm_index, actor_position_data *sense_position, long existing_creature_index);
bool swarm_perception_find_sense_position(long swarm_index, real_point3d const *position, actor_position_data *sense_position);
void swarm_iterator_new(swarm_iterator *iterator);
swarm_datum *swarm_iterator_next(swarm_iterator *iterator);
long swarm_create_creature(long swarm_index, long character_definition_index, long creature_definition_index, actor_starting_location_definition *starting_location, bool place_exactly);
void actor_attach_swarm(long actor_index, long swarm_index);
void actor_detach_swarm(long actor_index);
long swarm_place(long character_definition_index, actor_starting_location_definition *starting_location);
void swarm_input_update(long swarm_index);
void swarm_update(long actor_index);
void swarm_freeze(long swarm_index);
void swarm_kill(long swarm_index, bool silent);
void swarm_flush_prop(long swarm_index, long pref_index);
void swarm_flush_structure_indices(long swarm_index);
void swarm_creature_iterator_new(long swarm_index, swarm_creature_iterator *iterator);
creature_datum *swarm_creature_iterator_next(swarm_creature_iterator *iterator);
void swarm_delete(long swarm_index);
void swarm_accelerate(long swarm_index, real_vector3d const *acceleration);
void swarm_set_team(long swarm_index, short team_index);
void swarms_initialize(void);
void swarms_initialize_for_new_map(void);
void swarms_dispose_from_old_map(void);
void swarm_spawner_new(long character_definition_index, short count, long object_index, short node_index, real velocity_min, real velocity_max, real_matrix4x3 *local_transform);
void swarm_spawners_handle_deleted_object(long deleted_object_index);
void swarm_handle_creature_death(long creature_index, long damage_owner_object_index, short damage_category);
void swarm_creature_handle_action_finished(long creature_index, string_id mode_name, string_id state_name);
void swarm_handle_delete_object(long object_index);
bool swarm_creature_aim_jump(long creature_index, real_vector3d *jump_velocity);
void swarm_render_debug(long actor_index);

/* ---------- globals */

extern s_data_array *swarm_data;

#endif // __SWARMS_H__
