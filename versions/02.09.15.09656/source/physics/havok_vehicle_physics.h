#ifndef __HAVOK_VEHICLE_PHYSICS_H__
#define __HAVOK_VEHICLE_PHYSICS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/materials.h"
#include "math/real_math.h"
#include "physics/havok_vehicle_physics_definitions.h"

/* ---------- types */

struct s_friction_datum
{
	real_vector3d friction;
	real_vector3d parallel;
	real_vector3d perpendicular;
};

struct s_vehicle_physics_point_datum
{
	real_matrix4x3 rotation_matrix;
	real_point3d position;
	real_vector3d radius;
	real_vector3d velocity;
	real_vector3d force;
	real_vector3d torque;
	bool moving_surface;
	real_vector3d surface_velocity;
};

struct s_anti_gravity_vehicle_physics_point_datum : public s_vehicle_physics_point_datum
{
	bool anti_gravitating;
	bool valid;
	real_point3d local_offset;
	real_vector3d powered_force;
	real antigrav_fraction;
	real antigrav_error;
	real antigrav_height_fraction;
};

struct s_friction_vehicle_physics_point_datum : public s_vehicle_physics_point_datum
{
	bool on_ground;
	bool sliding;
	bool emergency_braking;
	bool braking;
	real ground_depth;
	real normal_force_magnitude;
	real ground_friction_velocity;
	real ground_tire_relative_velocity;
	real_vector3d normal_force;
	real_vector3d ground_plane;
	long plane_object_index;
	c_global_material_type ground_global_material_type;
	bool pad;
	bool disabled;
	s_friction_datum ground_friction;
};

struct s_havok_vehicle_physics_instance
{
	long vehicle_index;
	s_havok_vehicle_physics_definition const *physics;
	real_matrix4x3 world_matrix;
	real_matrix3x3 inertia_tensor;
	real_point3d world_center_of_mass;
	real mass;
	real wheel_total_frictional_torque;
	real_vector3d throttle;
	real_vector3d local_velocity_direction;
	real steering;
	s_anti_gravity_vehicle_physics_point_datum anti_gravity_points[k_maximum_anti_gravity_points_per_vehicle_physics_definition];
	s_friction_vehicle_physics_point_datum friction_points[k_maximum_friction_points_per_vehicle_physics_definition];
};

/* ---------- prototypes */

bool havok_vehicle_physics_instance_new(s_havok_vehicle_physics_instance *instance, long vehicle_index);
void havok_vehicle_physics_update(long vehicle_index, s_havok_vehicle_physics_instance *instance, real stopping_force_fraction, real_vector3d const *magic_force, real_vector3d const *magic_torque);
void havok_vehicle_physics_render_debug(s_havok_vehicle_physics_instance *instance);

#endif // __HAVOK_VEHICLE_PHYSICS_H__
