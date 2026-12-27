#ifndef __PROJECTILES_H__
#define __PROJECTILES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/materials.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "objects/objects.h"

/* ---------- constants */

enum e_projectile_flags
{
	_projectile_has_nonzero_angular_velocity_bit = 0,
	_projectile_tracer_bit,
	_projectile_collided_once_on_floor_bit,
	_projectile_attached_bit,
	_projectile_stopped_after_collision_bit,
	_projectile_counting_down_bit,
	_projectile_already_super_exploded_bit,
	_projectile_will_super_explode_bit,
	_projectile_disable_deceleration_bit,
	_projectile_has_created_material_detonation_effect_bit,
	_projectile_boarding_bit,
	_projectile_collided_once_anywhere_bit,
	_projectile_detonated_bit,
	_projectile_collided_with_simulation_object_bit,
	_projectile_at_rest_on_early_mover_object_bit,
	_projectile_has_local_space_velocity_bit,
	k_projectile_flags_count
};

enum e_projectile_action
{
	_projectile_action_none = 0,
	_projectile_action_detonate,
	_projectile_action_disappear,
	NUMBER_OF_PROJECTILE_ACTIONS
};

/* ---------- forward declarations */

enum string_id;
struct s_damage_owner;

/* ---------- macros */

#define projectile_get(index) ((projectile_datum *)object_get_and_verify_type(index, _object_mask_projectile))
#define projectile_try_and_get(index) ((projectile_datum *)object_try_and_get_and_verify_type(index, _object_mask_projectile))

/* ---------- types */

struct s_projectile_targeting_data
{
	long object_index;
	short model_target_index;
};

struct _projectile_datum
{
	c_flags_no_init<e_projectile_flags, unsigned long, k_projectile_flags_count> flags;
	short action;
	c_global_material_type hit_global_material;
	real_vector3d hit_normal;
	long ignore_object_index;
	s_projectile_targeting_data targeting_data;
	long tracer_attachment_index_index;
	long simulation_collision_object_index;
	short simulation_collision_object_node_index;
	real detonation_timer;
	real detonation_timer_delta;
	real arming_time;
	real arming_time_delta;
	real odometer;
	real velocity_scale;
	real maximum_damage_distance;
	real_vector3d rotation_axis;
	real rotation_sine;
	real rotation_cosine;
	real damage_scale;
	real guided_angular_velocity;
	real last_thrust_speed;
	real thrust_odometer;
	real_point3d start_point;
	long weapon_definition_index;
	short shot_id;
	short time_of_flight_ticks;
};

struct projectile_datum
{
	long definition_index;
	_object_datum object;
	_projectile_datum projectile;
};

/* ---------- prototypes */

void projectiles_initialize(void);
void projectiles_initialize_for_new_map(void);
void projectiles_dispose_from_old_map(void);
void projectiles_dispose(void);
void projectile_kill_tracer(long projectile_index);
bool projectile_new(long projectile_index, object_placement_data *data, bool *out_of_memory);
void projectile_targeting_data_new(s_projectile_targeting_data *targeting_data);
bool projectile_targeting_data_valid(s_projectile_targeting_data const *targeting_data);
void projectile_targeting_data_get_ideal_point(s_projectile_targeting_data const *targeting_data, real_point3d *ideal_point);
void projectile_targeting_data_get_target_velocity(s_projectile_targeting_data const *targeting_data, real_vector3d *velocity);
void projectile_get_target_point(long projectile_index, real_point3d *target_point);
void projectile_set_targeting_data(long projectile_object_index, s_projectile_targeting_data *targeting_data);
void projectile_set_as_boarding(long projectile_index);
void projectile_make_tracer(long projectile_index);
bool projectile_update(long projectile_index);
void projectile_initial_update(long projectile_index);
real projectile_get_ballistic_acceleration(long projectile_definition_index);
real projectile_definition_get_gravity(long projectile_definition_index);
bool projectile_aim_ballistic(real base_velocity, real gravity_scale, real_point3d const *origin, real_point3d const *target_point, real *result_velocity_min, real *target_ballistic_fraction_min, real *forced_velocity, bool lob, real_vector3d *result_aim_vector, real *result_velocity, real *result_time, real *result_distance, real *result_vertical_velocity, real *result_horizontal_velocity);
bool projectile_aim_linear(real base_velocity, real_point3d const *origin, real_point3d const *target_point, real_vector3d *result_aim_vector, real *result_velocity, real *result_time, real *result_distance);
bool projectile_aim(long projectile_definition_index, real_point3d const *origin, real_point3d const *target_point, real *override_velocity_max, real *target_velocity_min, real *target_ballistic_fraction_min, real *forced_velocity, bool lob, real_vector3d *result_aim_vector, real *result_velocity, real *result_time, real *result_distance, bool *result_linear);
real projectile_estimate_time_to_target(long projectile_definition_index, real target_distance);
void projectile_accelerate(long projectile_index, real_vector3d const *acceleration);
bool dangerous_projectiles_near_player(long *dangerous_object_index);
void projectile_handle_deleted_object(long projectile_index, long deleted_object_index);
void projectile_hide(long projectile_index);
bool projectile_compute_function_value(long projectile_index, string_id function, real *value, bool *active);
void projectile_detonate_external(long projectile_index);
void projectile_detonation_effect(long projectile_definition_index, real_point3d const *projectile_origin, real_vector3d const *projectile_forward, s_damage_owner const *damage_owner, bool super_detonation, bool airborne);
void projectile_sound_detonation_effect(long projectile_definition_index, real_point3d const *projectile_origin, real_vector3d const *projectile_forward);
void projectile_material_detonation_effect(long projectile_definition_index, real_point3d const *projectile_origin, real_vector3d const *projectile_forward, s_damage_owner const *damage_owner, c_global_material_type hit_global_material, real_vector3d const *hit_normal);
void projectile_impact_detonation_effect(long projectile_definition_index, real material_effect_scale, real material_effect_error, real_vector3d const *impact_direction_normal, real_point3d const *collision_point, real_vector3d const *collision_plane_normal, c_global_material_type material_type, bool collision_type_is_object, long collision_object_index, long collision_node_index, bool detonation_timer_started);
bool projectile_handle_parent_destroyed(long projectile_index);
void projectile_attach(long projectile_index, long parent_index, short parent_node_index, real_point3d const *position, location const *location);
void projectiles_delete_all(void);

#endif // __PROJECTILES_H__
