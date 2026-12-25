#ifndef __ACTOR_MOVING_VEHICLE_DIRECTIONAL_GROUND_H__
#define __ACTOR_MOVING_VEHICLE_DIRECTIONAL_GROUND_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"

/* ---------- forward declarations */

struct character_vehicle_properties;
struct obstacles;
struct turn_info;
struct unit_datum;

/* ---------- prototypes */

bool test_turn(long actor_index, turn_info *turn, unit_datum *unit, character_vehicle_properties *vehicle_properties, real_point3d *position, real_vector3d *facing, real_vector3d *left_vector, real turning_radius, obstacles *obstacles);
void actor_move_calculate_directional_ground_movement(long actor_index, long unit_index, real_vector3d const *desired_movement_vector, real_vector3d *desired_facing_vector, short *desired_facing_direction, real_vector3d *desired_throttle, bool *movement_thwarted, bool *at_destination, short iteration_index);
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
