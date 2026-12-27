#ifndef __ACTOR_MOVING_FLYING_VEHICLE_OBSTACLE_AVOIDANCE_H__
#define __ACTOR_MOVING_FLYING_VEHICLE_OBSTACLE_AVOIDANCE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"

/* ---------- constants */

enum
{
	VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS = 8,
	VECTOR_AVOIDANCE_NUMBER_OF_SENSE_RAYS = 9,
	VECTOR_AVOIDANCE_NUMBER_OF_AVOID_RAYS = 2,
	MAXIMUM_NUMBER_OF_AVOIDANCE_OBJECTS = 1024,
};

enum
{
	_actor_vector_avoidance_clear = 0,
	_actor_vector_avoidance_obstructed_object,
	_actor_vector_avoidance_obstructed_structure,
};

/* ---------- forward declarations */

struct collision_bsp;
struct structure_bsp;

/* ---------- types */

struct vehicle_avoidance_cylinder
{
	long object_index;
	real_point3d base;
	real height;
	real width;
};

struct vector_avoidance_data
{
	structure_bsp const *structure;
	collision_bsp const *bsp;
	long object_index;
	real_point3d origin;
	real_vector3d forward;
	real_vector3d left;
	real_vector3d up;
	short avoidance_object_count;
	vehicle_avoidance_cylinder avoidance_objects[MAXIMUM_NUMBER_OF_AVOIDANCE_OBJECTS];
	real avoid_width;
	real avoid_distance;
};

/* ---------- prototypes */

void actor_move_initialize(void);
void actor_move_vector_avoidance(long actor_index, real width_scale, real length_scale, real_vector3d const *movement_direction, real_vector3d *avoidance_rotation, real *emergency_amount);
void actor_move_get_avoidance_direction(vector_avoidance_data *data, real direction, real_vector3d *out_vector);
void actor_move_transform_avoidance_vector(vector_avoidance_data *data, real_vector3d const *in_vector, real_vector3d *out_vector);

#endif // __ACTOR_MOVING_FLYING_VEHICLE_OBSTACLE_AVOIDANCE_H__
