#ifndef __ACTOR_MOVING_VEHICLE_DIRECTIONAL_GROUND_H__
#define __ACTOR_MOVING_VEHICLE_DIRECTIONAL_GROUND_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"

/* ---------- forward declarations */

union real_vector3d;

/* ---------- prototypes */

void actor_move_calculate_directional_ground_movement(long actor_index, real_vector3d const *desired_movement_vector, real_vector3d *desired_facing_vector, short *desired_facing_direction, real_vector3d *desired_throttle, bool *movement_thwarted, bool *movement_complete);
void debug_warthog_turn_info(long actor_index);

/* ---------- globals */

extern real_point3d ideal_round_aim_point;
extern real_point3d round_aim_point;
extern real_point3d round_turn_center;
extern real_point3d round_turn_collision_point;
extern bool round_turn_collision_valid;
extern real round_turn_radius;
extern bool valid_ideal_round_turn;
extern bool valid_round_turn;
extern real debug_throttle_desired_speed;
extern real debug_throttle_direction_attenuation;
extern real debug_throttle_goal_attenuation;
extern real debug_throttle_turn_attenuation;

#endif // __ACTOR_MOVING_VEHICLE_DIRECTIONAL_GROUND_H__
