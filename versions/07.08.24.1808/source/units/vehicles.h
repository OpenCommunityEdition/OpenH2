#ifndef __VEHICLES_H__
#define __VEHICLES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_id.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "objects/object_scenario_definitions.h"
#include "objects/objects.h"
#include "units/units.h"

/* ---------- constants */

enum
{
	MAXIMUM_NUMBER_OF_SUSPENSION_ANIMATIONS = 8,
	k_vehicle_acceleration_axis_count = 3
};

enum e_vehicle_flags
{
	_vehicle_blurred_bit = 0,
	_vehicle_e_brake_blurred_bit,
	_vehicle_hovering_bit,
	_vehicle_control_jump_bit,
	_vehicle_control_trick_bit,
	_vehicle_control_brake_bit,
	_vehicle_control_boost_bit,
	_vehicle_control_e_brake_bit,
	_vehicle_upending_bit,
	_vehicle_engine_hack_bit,                        /* the function values come from the hack_ members */
	_vehicle_suspension_uninitialized_bit,
	_vehicle_control_turning_around_bit,             /* a tank whose throttle points backward */
	k_vehicle_flags_count
};

/* _vehicle_datum.upending_type */
enum
{
	_vehicle_not_upending = 0,
	_vehicle_upending_along_back,
	_vehicle_upending_along_forward,
	_vehicle_upending_along_left,
	_vehicle_upending_along_right,
	NUMBER_OF_VEHICLE_UPENDING_TYPES
};

enum e_vehicle_trick_type
{
	_vehicle_trick_type_none = 0,
	_vehicle_trick_type_left_barrel_roll,
	_vehicle_trick_type_right_barrel_roll,
	_vehicle_trick_type_back_loop,
	k_vehicle_trick_type_count
};

/* _vehicle_datum.damage_flags */
enum
{
	_vehicle_light_damage_left_turn_bit = 0,
	_vehicle_major_damage_left_turn_bit,
	_vehicle_light_damage_right_turn_bit,
	_vehicle_major_damage_right_turn_bit,
	_vehicle_light_damage_engine_bit,
	_vehicle_major_damage_engine_bit
};

/* ---------- forward declarations */

enum string_id;
struct object_placement_data;
struct real_orientation;
union real_point3d;
union real_rectangle3d;
union real_vector3d;

/* ---------- types */

struct s_scenario_vehicle
{
	s_scenario_object_header header;
	s_scenario_object_datum object;
	s_scenario_object_permutation permutation;
	s_scenario_unit_datum unit;
};

/* What follows the unit in the datum of a vehicle. */
struct _vehicle_datum
{
	c_flags_no_init<e_vehicle_flags, unsigned short, k_vehicle_flags_count> flags;
	char stopped_ticks;
	unsigned char upside_down_on_ground_ticks;
	unsigned char airborne_ticks;
	unsigned char upending_type;
	unsigned char upending_ticks;
	unsigned char on_ground_ticks;
	unsigned char trick_type;                        /* e_vehicle_trick_type */
	unsigned char trick_ticks;
	word damage_flags;
	real speed;
	real slide;
	real turn;
	real wheel;
	real rear_wheel;
	real left_tread;
	real right_tread;
	real hover;
	real thrust;
	real engine_angular_velocity;
	real torque_from_wheels;
	real cruising_to_loaded_transition;
	unsigned char braking_ticks;
	unsigned char clutch_in_ticks;
	unsigned char ticks_in_gear;
	unsigned char ticks_above_shift_threshold;
	unsigned char ticks_below_shift_threshold;
	byte unknown375[2];
	char gear;                                       /* e_vehicle_gear */
	char desired_gear;
	short slipping_wheels_bit_vector;
	unsigned char suspension_last_measurement[MAXIMUM_NUMBER_OF_SUSPENSION_ANIMATIONS];
	unsigned char suspension[MAXIMUM_NUMBER_OF_SUSPENSION_ANIMATIONS];
	long squad_index;
	long next_vehicle_index;
	long starting_location_name;
	long bipeds_killed;
	unsigned long disallowed_seats;
	unsigned long reserved_seats;
	long last_pathfinding_attempt_time;
	long pathfinding_surface_index;
	long pathfinding_sector_index;
	long pathfinding_instanced_geometry_index;
	long pathfinding_object_index;
	unsigned long pathfinding_bsp_reference;
	real_point3d pathfinding_point;
	real hack_speed;
	real hack_throttle;
	real_point3d hack_last_position;
	real_vector3d hack_translation;
	real mean_antigrav_fraction;
	long last_known_animation_graph_index;
	c_animation_id steering_animation_id;
	c_animation_id roll_animation_id;
	c_animation_id throttle_animation_id;
	c_animation_id velocity_animation_id;
	c_animation_id wheel_animation_id;
	c_animation_id rear_wheel_animation_id;
	c_animation_id acceleration_animation_id[k_vehicle_acceleration_axis_count];
};

struct vehicle_datum
{
	long definition_index;
	_object_datum object;
	_unit_datum unit;
	_vehicle_datum vehicle;
};

/* ---------- macros */

#define vehicle_get(index) ((vehicle_datum *)object_get_and_verify_type(index, _object_mask_vehicle))
#define vehicle_try_and_get(index) ((vehicle_datum *)object_try_and_get_and_verify_type(index, _object_mask_vehicle))

/* ---------- prototypes */

void vehicles_initialize(void);
void vehicles_initialize_for_new_map(void);
void vehicles_dispose_from_old_map(void);
void vehicles_dispose(void);
void vehicle_place(long vehicle_index, s_scenario_vehicle *scenario_vehicle);
void vehicle_reset(long vehicle_index);
bool vehicle_new(long vehicle_index, object_placement_data *data, bool *out_of_memory);
void vehicle_update_control_classic(long vehicle_index, real *steering_reference);
void vehicle_update_control_tank(long vehicle_index);
void vehicle_update_control(long vehicle_index, real *steering);
bool vehicle_should_override_deactivation(long vehicle_index);
bool vehicle_update(long vehicle_index);
bool vehicle_calculate_aabb_phantom_bounds(long vehicle_index, real_rectangle3d *aabb);
void vehicle_render_debug_animation_channels(long vehicle_index, char *string, long string_size);
bool vehicle_causes_collision_damage(long vehicle_index);
bool vehicle_build_update(long vehicle_index, void *buffer, short *offset, short size);
bool vehicle_parse_update(long vehicle_index, void *buffer, short *offset, short size);
void vehicle_render_debug(long vehicle_index);
void vehicle_find_pathfinding_location(long vehicle_index, long *surface_index_ref, long *sector_index_ref, real_point3d *pathfinding_point_ref, long *object_index_ref, unsigned long *bsp_reference_ref);
bool vehicle_can_be_teleported(long vehicle_index);
bool vehicle_physics_disabled(long vehicle_index);
void vehicle_enable_ghost_effects(bool enable);
bool vehicle_is_running_trick(long vehicle_index);
bool vehicle_start_trick(long vehicle_index, e_vehicle_trick_type vehicle_trick_type);
bool vehicle_ai_reserve_seat(long vehicle_index, long seat_index, bool reserve);
bool vehicle_is_flipped(long vehicle_index);
bool vehicle_is_stopped(long vehicle_index);
bool vehicle_compute_function_value(long vehicle_index, string_id function, real *value, bool *active);
bool vehicle_moving_near_any_player(long *dangerous_object_index);
bool vehicle_about_to_detonate_near_any_player(long *dangerous_object_index);
bool vehicle_stuck(long vehicle_index, real_vector3d *approximate_direction);
long vehicle_count_bipeds_killed(long vehicle_index);
void vehicle_engine_hack(long vehicle_index, bool enable, real throttle);
void vehicle_adjust_gravity(long vehicle_index, real_vector3d *gravity_acceleration);
void vehicle_hover(long vehicle_index, bool hover_flag);
void vehicle_preprocess_node_orientations(long vehicle_index, c_static_flags<255> const *node_mask, long node_orientation_count, real_orientation *node_orientations);

/* ---------- globals */

extern bool vehicle_status_display;
extern real k_TUNING_HACK_cruising_throttle;
extern real k_TUNING_HACK_finger_off_stick_deceleration_factor;
extern real k_TUNING_HACK_full_gravity_speed;
extern real k_TUNING_HACK_loop_trick_duration;
extern real k_TUNING_HACK_maximum_trick_frequency;
extern real k_TUNING_HACK_roll_trick_duration;
extern real k_TUNING_HACK_strafe_boost_scale_factor;
extern real k_TUNING_HACK_zero_gravity_speed;

#endif // __VEHICLES_H__
