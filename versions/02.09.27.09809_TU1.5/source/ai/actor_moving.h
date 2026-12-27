#ifndef __ACTOR_MOVING_H__
#define __ACTOR_MOVING_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/firing_positions.h"
#include "math/real_math.h"

/* ---------- constants */

enum
{
	_actor_moving_round_turn_in = 0,
	_actor_moving_round_turn_average,
	_actor_moving_round_turn_out
};

/* ---------- forward declarations */

struct ai_point3d;
struct object_marker;
struct obstacles;
struct path_collision_result;
struct path_input;
struct path_result;
struct path_state;
struct special_movement;

/* ---------- prototypes */

bool actor_advance_path(long actor_index);
void actor_destination_update(long actor_index);
bool actor_test_destination(long actor_index);
bool actor_set_persistent_movement_override(long actor_index, real_point3d *position, real_vector3d *direction, real distance, short ticks);
bool actor_move_freeze(long actor_index, short ticks);
void actor_move_update(long actor_index);
void actor_moving_fix_throttle(long object_index, real_vector3d *desired_facing_vector, real_vector3d *throttle);
void actor_get_stopping_distances(long actor_index, real *current_stopping_distance_reference, real *maximum_stopping_distance_reference);
bool actor_move_halt(long actor_index);
bool actor_move_to_point(long actor_index, real_point3d *destination, long sector_index, long ignore_target_object_index, bool keep_moving);
bool actor_move_to_point(long actor_index, ai_point3d *destination, long sector_index, long ignore_target_object_index, bool keep_moving);
bool actor_fly_to_point(long actor_index, ai_point3d *destination, long ignore_target_object_index, bool keep_moving);
bool actor_move_to_perch(long actor_index, firing_position_ref fp_ref, path_state *cached_path_state);
bool actor_move_to_air_position(long actor_index, firing_position_ref fp_ref, path_state *cached_path_state, bool keep_moving);
bool actor_move_to_firing_position(long actor_index, firing_position_ref fp_ref, path_state *cached_path_state, bool keep_moving);
bool actor_move_to_prop(long actor_index, long prop_ref_index, real distance, bool keep_moving);
bool actor_move_to_cover_point(long actor_index, firing_position_ref new_firing_position_index, firing_position *runtime_firing_position, object_marker *markers, bool aiming_at_target, ai_point3d *marker_point_ref, real_vector3d *marker_alignment_ref, char *corner_type_ref, bool *found_ref);
bool actor_moving_attempt_wall_open_attach(long actor_index, short corner_type, ai_point3d *marker_point, real_vector3d *marker_alignment, bool aiming_at_target);
bool actor_move_animation_busy(long actor_index);
bool actor_move_try_evasion_vector(long actor_index, real_vector2d *evasion_vector, real evade_distance, real maximum_ledge_height, bool *evasion_is_ledge_reference, path_collision_result *result);
bool actor_move_try_evasion_direction(long actor_index, real_vector2d *alignment_vector, real evade_distance, short *evade_direction_reference, real maximum_ledge_height, bool *evasion_is_ledge_reference, path_collision_result *result);
bool actor_aim_jump(long actor_index, long unit_index, bool leap, real jump_magnitude, real_vector3d *jump_velocity);
bool actor_get_movement_ground_direction(long actor_index, real_point3d *position, real_vector3d *direction);
bool actor_impulse_available(long actor_index, long animation);
bool actor_impulse_submit(long actor_index, long animation, real_vector2d const *alignment);
void actor_move_calculate_climbing_movement(long actor_index, real_vector3d const *desired_movement_vector, real_vector3d *desired_facing_vector, short *desired_facing_direction, real_vector3d *desired_throttle, bool *movement_thwarted, bool *at_destination, short iteration_index);
bool actor_test_movement_type(long actor_index, long movement_type);
long actor_get_movement_type(long actor_index);
void actor_move_calculate_ground_movement(long actor_index, real_vector3d const *desired_movement_vector, real_vector3d *desired_facing_vector, short *desired_facing_direction, real_vector3d *desired_throttle, bool *movement_thwarted, bool *at_destination, short iteration_index);
bool actor_test_jump(long actor_index, real_point3d *departure_point, real_point3d *target_point);
bool actor_test_jump(long actor_index, real_point3d *target_point);
bool actor_moving_jump(long actor_index, char *jump_flags, real_point3d *target_point, bool force_any_velocity);
void actor_move_calculate_free(long actor_index, bool move_in_3d, real_vector3d const *movement_direction, real_vector3d const *facing_direction, real_vector3d *throttle);
bool actor_path_has_path(long actor_index);
bool actor_path_executing(long actor_index);
void actor_path_clear(long actor_index);
bool actor_path_finished(long actor_index);
bool actor_path_failed(long actor_index);
real actor_path_distance_remaining(long actor_index);
bool actor_path_refresh(long actor_index, bool new_destination, path_state *cached_path_state);
void actor_path_input_new(long actor_index, path_input *input);
bool actor_special_movement_new(long actor_index, special_movement *special_movement);
void ignored_obstacle_register(long actor_index, long object_index, short hint_type);
bool actor_perch_jump_build_path(long actor_index, firing_position_ref fp_ref, path_result *result);
bool actor_perch_jump_available(long actor_index, firing_position_ref fp_ref);
bool actor_moving_vehicle_test_destination(long actor_index, long unit_index, real_point3d *position, real distance, bool *last_step_ref, bool *next_step_valid_ref, real_vector3d *next_step_direction_ref);
real actor_moving_vehicle_round_turn(long actor_index, long unit_index, short type, real_point2d *position, real_point2d *target_point, real_vector2d *next_step_direction, obstacles *obstacles);
real actor_moving_vehicle_desired_speed(long actor_index, long unit_index, real_point2d const *position, real_vector2d const *desired_movement_direction, real_vector2d const *desired_facing_vector, real_vector2d const *current_facing_vector, real_vector2d const *next_step_direction, real distance, bool nondirectional);

/* ---------- globals */

extern obstacles g_obstacles_cache;

#endif // __ACTOR_MOVING_H__
