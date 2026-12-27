#ifndef __BIPEDS_H__
#define __BIPEDS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "objects/object_scenario_definitions.h"
#include "memory/static_arrays.h"
#include "objects/objects.h"
#include "physics/character_physics.h"
#include "units/units.h"

/* ---------- constants */

enum e_biped_flag
{
	_biped_airborne_bit = 0,
	_biped_slipping_bit,
	_biped_absolute_movement_bit,
	_biped_movement_passes_through_bipeds_bit,
	_biped_sprinting_bit,
	_biped_player_accept_melee_aiming_from_unit_bit,
	_biped_ejected_from_seat_bit,
	_biped_effected_by_phantom_this_tick_bit,
	_biped_relaxation_failed_bit,
	_biped_waiting_for_relaxation_bit,
	_biped_created_dead_bit,
	_biped_crouch_velocity_delta_applied_bit,
	_biped_pathfinding_ground_collision_valid_bit,
	_biped_invisible_crouched_uber_melee_bit,
	_biped_invisible_crouched_uber_melee_offset_bit,
	_biped_falling_to_his_death_bit,
	k_biped_flag_count
};

enum e_biped_state
{
	_biped_state_idle = 0,
	_biped_state_moving,
	_biped_state_unknown,
	k_biped_state_count
};

/* The way a biped moves, relative to its facing. */
enum e_biped_facing_directions
{
	_biped_facing_forward = 0,
	_biped_facing_backward,
	_biped_facing_left,
	_biped_facing_right,
	NUMBER_OF_BIPED_FACINGS
};

/* _biped_datum.landing */
enum
{
	_biped_landing_soft = 0,
	_biped_landing_hard,
	NUMBER_OF_BIPED_LANDING_TYPES
};

enum e_biped_relaxation_state
{
	_biped_relaxation_state_none = 0,
	_biped_relaxation_state_in_progress,
	_biped_relaxation_state_finished
};

enum e_contact_point
{
	_contact_point_left_foot = 0,
	_contact_point_right_foot,
	_contact_point_both_feet,
	k_contact_point_count
};

enum e_biped_seat_impulse_type
{
	_biped_seat_impulse_exit = 0,
	_biped_seat_impulse_enter
};

/* ---------- forward declarations */

enum string_id;
struct object_placement_data;
union real_point3d;
union real_vector3d;
struct s_animation_key_event;

/* ---------- types */

/* What follows the unit in every biped. */
struct _biped_datum
{
	c_flags_no_init<e_biped_flag, word, k_biped_flag_count> flags;
	char state;
	char relaxation_state;
	short landing;
	char landing_recovery_counter;
	char landing_recovery_time;
	long last_pathfinding_attempt_time;
	long pathfinding_surface_index;
	long pathfinding_sector_index;
	long pathfinding_instanced_geometry_index;
	long pathfinding_object_index;
	unsigned long pathfinding_bsp_reference;
	real_point3d pathfinding_point;
	real_vector3d pathfinding_ground_collision_normal;
	real_point3d pathfinding_ground_collision_point;
	long last_falling_communication_time;
	long melee_target_unit_index;
	long bump_object_index;
	char bump_ticks;
	char airborne_ticks;
	char slipping_ticks;
	char stop_ticks;
	char jump_recovery_timer;
	byte stun_ticks;
	char jump_control_ticks;
	char footstep_scale;
	real bank;
	real lean;
	byte desired_idle_ticks;
	byte last_desired_state;
	char uber_melee_offset_ticks;
	byte falling_danger_ticks;
	byte unknown398[28];
	bool first_person_camera_offset_valid;
	real_vector3d first_person_camera_offset;
	long character_definition_index;
	c_character_physics_component physics;
};

struct biped_datum
{
	long definition_index;
	_object_datum object;
	_unit_datum unit;
	_biped_datum biped;
};

struct s_scenario_biped
{
	s_scenario_object_header header;
	s_scenario_object_datum object;
	s_scenario_object_permutation permutation;
	s_scenario_unit_datum unit;
};

/* ---------- macros */

#define biped_get(index) ((biped_datum *)object_get_and_verify_type(index, _object_mask_biped))
#define biped_try_and_get(index) ((biped_datum *)object_try_and_get_and_verify_type(index, _object_mask_biped))

/* ---------- prototypes */

void bipeds_initialize(void);
void bipeds_dispose(void);
void bipeds_initialize_for_new_map(void);
void bipeds_dispose_from_old_map(void);
void biped_initialize_for_new_structure_bsp(long biped_index);
void biped_dispose_from_old_structure_bsp(long biped_index);
void biped_place(long biped_index, s_scenario_biped *scenario_biped);
void biped_adjust_placement(object_placement_data *data);
bool biped_new(long biped_index, object_placement_data *data, bool *out_of_memory);
void biped_delete(long biped_index);
void biped_handle_deleted_object(long biped_index, long deleted_object_index);
bool biped_update(long biped_index);
void biped_move(long biped_index);
bool biped_compute_function_value(long biped_index, string_id function, real *value, bool *active);
void biped_reset(long biped_index);
void biped_accelerate(long biped_index, real_vector3d const *acceleration);
void biped_dash(long biped_index, long target_unit_index, bool uber_dash);
long biped_dash_time_to_target(long biped_index);
void biped_effected_by_shape_phantom_this_tick(long biped_index);
void biped_get_sight_position(long biped_index, short estimate_mode, real_point3d const *estimated_body_position, real_vector3d const *desired_facing_vector, real_vector3d const *desired_gun_offset, real_point3d *sight_position);
void biped_get_physics_pill(long biped_index, real_point3d *base, real *height, real *width);
void biped_get_autoaim_pill(long biped_index, real_point3d *base, real_vector3d *height, real *width);
bool biped_fix_position(long biped_index, long line_of_site_object_index, real_point3d const *new_position, real_point3d *final_position, real minimum_xy_radius, real max_radius_fudge_factor, bool fix_below_new_position, bool use_radius_as_multiplier);
void biped_render_pathfinding_surface(long biped_index, long pathfinding_surface_index, long pathfinding_instanced_geometry_index, long pathfinding_object_index, unsigned long pathfinding_bsp_reference);
void biped_render_debug(long biped_index);
void biped_find_pathfinding_location(long biped_index, long *surface_index, long *sector_index, real_point3d *pathfinding_point, long *pathfinding_object_index_ref, unsigned long *pathfinding_bsp_reference);
void biped_fix_transform(long biped_index, real_point3d *position, real_vector3d *forward, real_vector3d *up);
void biped_exit_seat_end(long biped_index, long old_vehicle_index);
bool biped_calculate_invisible_crouched_uber_melee_z_offset(long biped_index, real *z_offset);
bool biped_is_running_invisible_crouched_uber_melee(long biped_index);
void biped_update_constraint_limits(long biped_index);
real biped_get_physics_model_node_matrix_z_offset(long biped_index);
void biped_notify_deactivated(long biped_index);
void biped_bring_ragdoll_inside_world(long biped_index);
void biped_stun(long biped_index);
bool biped_is_stunned(long biped_index);
bool biped_in_airborne_state(long biped_index);
void biped_stop_landing(long biped_index);
bool biped_jump(long biped_index);
void biped_died(long biped_index, long death_acceleration_node_index, real_vector3d const *death_acceleration, bool created_dead);
void biped_resurrect(long biped_index);
void biped_notify_early_mover_deleted(long biped_index);
void biped_handle_footfall_events(long biped_index, real event_scale, s_animation_key_event const *key_event);
bool biped_should_override_deactivation(long biped_index);
long biped_get_current_weapon(long biped_index);
void biped_impulse_vehicle_seat(long biped_index, e_biped_seat_impulse_type biped_seat_impulse_type);
bool biped_can_trade_weapon_with_player(long player_index, long biped_index);
bool biped_test_position(long biped_index, real_point3d const *position);
void biped_enter_posture_physics(long biped_index, real_point3d const *origin);
void biped_enter_climbing_physics(long biped_index, real_point3d const *origin);
void biped_enter_flying_physics(long biped_index);
void biped_enter_ground_physics(long biped_index);
void biped_sentinel_physics_translate_origin(long biped_index, real_vector3d const *translation, bool immediate);
void biped_enter_default_physics(long biped_index);
long biped_calculate_better_melee_target(long biped_index, long target_unit_index_a, long target_unit_index_b);
void biped_ragdoll(long biped_index);
void biped_spawn_death_children(long biped_index);
void biped_move_calculate_controlled_by_aiming(real_vector3d const *movement_vector, real_vector3d const *forced_aim_direction, real_vector3d const *current_facing_vector, short current_facing_direction, bool move_in_3d, real_vector3d *desired_facing_vector_ref, short *facing_direction_ref);
bool biped_physics_are_localized(long biped_index);
c_character_physics_component::e_mode biped_get_movement_type(long biped_index);

/* ---------- globals */

extern bool debug_objects_freeze_ragdolls;
extern bool debug_objects_disable_relaxation;
extern bool debug_biped_landing;
extern bool debug_biped_throttle;
extern bool biped_meter_display;
extern bool debug_objects_biped_autoaim_pills;
extern bool debug_objects_ground_plane;
extern bool debug_objects_movement_mode;
extern bool debug_objects_unit_pathfinding_surface;
extern bool debug_objects_physics_control_node;

#endif // __BIPEDS_H__
