#ifndef __PHYSICS_H__
#define __PHYSICS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/materials.h"
#include "math/real_math.h"
#include "physics/physics_definitions.h"
#include "scenario/scenario.h"

/* ---------- constants */

/* mass_point_datum.flags */
enum
{
	_point_at_rest_bit = 0,
	_point_on_ground_bit,
	_point_on_volatile_surface_bit,
	_point_in_water_bit,
	_point_antigraving_bit,
	NUMBER_OF_POINT_FLAGS
};

/* ---------- forward declarations */

struct collision_feature_list;

/* ---------- types */

struct friction_datum
{
	real_vector3d friction;
	real_vector3d parallel;
	real_vector3d perpendicular;
};

struct powered_mass_point_datum
{
	real ground_friction_velocity;
	real water_friction_velocity;
	real air_friction_velocity;
	real water_lift_ratio;
	real air_lift_ratio;
	real thrust_fraction;
	real antigrav_fraction;
	real_quaternion rotation;
	real_matrix4x3 rotation_matrix;
};

struct mass_point_datum
{
	unsigned long flags;
	real_point3d position;
	real_vector3d forward;
	real_vector3d left;
	real_vector3d up;
	location location;
	real_vector3d radius;
	real_vector3d velocity;
	real_vector3d velocity_relative_to_ground;
	real_plane3d ground_plane;
	s_global_material_index ground_global_material_index;
	real ground_depth;
	short water_material_type;
	short pad;
	real water_depth;
	real normal_force_magnitude;
	real_vector3d normal_force;
	friction_datum ground_friction;
	real water_pressure_magnitude;
	real_vector3d water_pressure;
	friction_datum water_friction;
	friction_datum air_friction;
	real_vector3d powered_force;
	real_vector3d force;
	real_vector3d torque;
};

struct physics_instance
{
	long object_index;
	physics_definition const *physics;
	real_matrix4x3 world_matrix;
};

struct physics_test_vector_result
{
	real t;
	real_plane3d plane;
};

/* ---------- prototypes/PHYSICS.CPP */

void physics_set_gravity_absolute(real gravity);
void physics_set_gravity_earth_relative(real gravity);
bool physics_instance_new(physics_instance *instance, long object_index);
bool physics_test_point(physics_instance const *instance, real_point3d const *point);
bool physics_test_vector(physics_instance const *instance, real_point3d const *point, real_vector3d const *vector, physics_test_vector_result *result);
bool physics_get_features_in_sphere(physics_instance const *instance, real_point3d const *center, real radius, real height, real width, collision_feature_list *features);
void physics_update(long object_index, powered_mass_point_datum *powered_mass_points, mass_point_datum *mass_points, real_vector3d const *magic_force, real_vector3d const *magic_torque);
void physics_compute_new(physics_instance const *instance, powered_mass_point_datum const *powered_mass_points, mass_point_datum *mass_points, real_vector3d *total_force, real_vector3d *total_torque);
s_material_physics_definition *material_physics_get(long material_physics_definition_index);
real pin_fraction(real value, real value0, real value1);
void physics_update_new(physics_instance const *instance, powered_mass_point_datum const *powered_mass_points, mass_point_datum const *mass_points, real_vector3d const *total_force, real_vector3d const *total_torque);
void render_debug_physics(physics_instance const *instance);

/* ---------- globals */

extern real global_physics_collision_depth;
extern real_plane3d depths_of_hell;
extern bool debug_physics_disable_penetration_freeze;

#endif // __PHYSICS_H__
