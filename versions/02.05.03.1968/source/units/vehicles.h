#ifndef __VEHICLES_H__
#define __VEHICLES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "objects/object_scenario_definitions.h"
#include "objects/objects.h"
#include "units/units.h"

/* ---------- constants */

enum
{
	MAXIMUM_NUMBER_OF_SUSPENSION_ANIMATIONS = 8
};

enum e_vehicle_flags
{
	_vehicle_blurred_bit = 0,
	_vehicle_hovering_bit,
	_vehicle_control_crouch_bit,
	_vehicle_control_jump_bit,
	_vehicle_upending_bit,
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

/* ---------- forward declarations */

struct real_orientation;
struct status_line;
union real_point3d;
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
	word flags;                                      /* e_vehicle_flags */
	short stop_time;
	unsigned char airborne_ticks;
	unsigned char upending_type;
	unsigned char upending_ticks;
	unsigned char on_ground_ticks;
	real speed;
	real slide;
	real turn;
	real wheel;
	real left_tread;
	real right_tread;
	real hover;
	real thrust;
	unsigned char suspension[MAXIMUM_NUMBER_OF_SUSPENSION_ANIMATIONS];
	real_point3d hover_position;
	real_vector3d collision_force;
	real_vector3d collision_torque;
	unsigned long stuck_mass_point_flags;
	long squad_index;
	long next_vehicle_index;
	long bipeds_killed;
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
bool vehicle_new(long vehicle_index);
void vehicle_delete(long vehicle_index);
void vehicle_update_control_classic(long vehicle_index, real *steering_reference);
void vehicle_update_control_direct_turn(long vehicle_index);
void vehicle_update_control_tank(long vehicle_index);
void vehicle_update_control(long vehicle_index, real *steering);
void vehicle_update_flipping(long vehicle_index);
bool vehicle_update(long vehicle_index);
void vehicle_preprocess_node_orientations(long vehicle_index, real_orientation *node_orientations);
bool vehicle_causes_collision_damage(long vehicle_index);
bool vehicle_build_update(long vehicle_index, void *buffer, short *offset, short size);
bool vehicle_parse_update(long vehicle_index, void *buffer, short *offset, short size);
void vehicle_accelerate(long vehicle_index, real_vector3d const *acceleration);
void vehicle_hover(long vehicle_index, bool hover_flag);
void vehicle_render_debug(long vehicle_index);
long vehicle_find_pathfinding_surface_index(long vehicle_index, real_point3d *pathfinding_point);
bool vehicle_is_flipped(long vehicle_index);
void vehicle_export_function_values(long vehicle_index);
bool vehicle_moving_near_any_player(void);
bool vehicle_stuck(long vehicle_index, real_vector3d *approximate_direction);
long vehicle_count_bipeds_killed(long vehicle_index);

/* ---------- globals */

extern bool debug_objects_vehicle_powered_mass_points;
extern bool vehicle_status_display;
extern status_line vehicle_status_meters[];
extern real non_linear_turning;

#endif // __VEHICLES_H__
