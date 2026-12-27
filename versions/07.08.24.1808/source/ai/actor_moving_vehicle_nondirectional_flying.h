#ifndef __ACTOR_MOVING_VEHICLE_NONDIRECTIONAL_FLYING_H__
#define __ACTOR_MOVING_VEHICLE_NONDIRECTIONAL_FLYING_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum e_nondirectional_flying_movement_mode
{
	_movement_mode_none = 0,
	_movement_mode_stop_and_turn,
	_movement_mode_move_and_turn,
	_movement_mode_move_and_turn_independant,
	k_nondirectional_flying_mode_count
};

/* ---------- forward declarations */

union real_vector3d;

/* ---------- prototypes */

void steering_control(long actor_index, long unit_index, real_vector3d *desired_facing, real urgency, real_vector3d *current_facing, real_vector3d *output_facing);
void stationary_steering_control(long actor_index, long unit_index, real_vector3d *current_facing, real_vector3d *desired_facing, real_vector3d *output_facing);
void actor_move_calculate_nondirectional_flying_movement(long actor_index, long unit_index, real_vector3d const *desired_movement_vector, real_vector3d *desired_facing_vector, short *desired_facing_direction, real_vector3d *desired_throttle, bool *movement_thwarted, bool *at_destination, short iteration_index);
void debug_nondirectional_flying_turn_info(long actor_index);

#endif // __ACTOR_MOVING_VEHICLE_NONDIRECTIONAL_FLYING_H__
