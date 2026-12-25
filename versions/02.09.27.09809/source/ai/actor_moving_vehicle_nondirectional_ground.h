#ifndef __ACTOR_MOVING_VEHICLE_NONDIRECTIONAL_GROUND_H__
#define __ACTOR_MOVING_VEHICLE_NONDIRECTIONAL_GROUND_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

union real_vector3d;

/* ---------- prototypes */

void actor_move_calculate_nondirectional_ground_movement(long actor_index, long unit_index, real_vector3d const *desired_movement_vector, real_vector3d *desired_facing_vector, short *desired_facing_direction, real_vector3d *desired_throttle, bool *movement_thwarted, bool *at_destination, short iteration_index);
void debug_nondirectional_ground_turn_info(long actor_index);

#endif // __ACTOR_MOVING_VEHICLE_NONDIRECTIONAL_GROUND_H__
