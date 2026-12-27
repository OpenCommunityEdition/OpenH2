#ifndef __POINT_PHYSICS_H__
#define __POINT_PHYSICS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"
#include "scenario/scenario.h"
#include "tag_files/tag_group_tags.h"

/* ---------- constants */

enum
{
	_point_physics_ignore_position_bit = 0,
	_point_physics_ignore_position_under_water_bit,
	_point_physics_force_no_collisions_bit,
	NUMBER_OF_POINT_PHYSICS_FLAGS
};

/* What point_physics_update returns. */
enum
{
	_point_physics_in_air_bit = 0,
	_point_physics_in_water_bit,
	_point_physics_collided_with_structure_bit,
	_point_physics_collided_with_water_bit,
	NUMBER_OF_POINT_PHYSICS_RESULT_FLAGS
};

/* ---------- macros */

#define point_physics_definition_get(index) ((point_physics_definition *)tag_get(POINT_PHYSICS_DEFINITION_TAG, index))

/* ---------- forward declarations */

struct s_global_material_index;

/* ---------- types */

struct point_physics_definition
{
	unsigned long flags;
	real runtime_mass_over_radius_cubed;
	real runtime_water_buoyancy_scale;
	real runtime_air_buoyancy_scale;
	long unused1[4];
	real density;
	real air_friction;
	real water_friction;
	real contact_friction;
	real elasticity;
	long unused2[3];
};

/* ---------- prototypes */

unsigned long point_physics_update(long flags, point_physics_definition const *definition, location *location, short force_weather_palette_index, real_point3d *position, real_vector3d *translational_velocity, real_vector3d const *translational_force, real_vector3d *collision_normal, s_global_material_index *collision_global_material_index, real radius, real dt);
void point_physics_initialize(void);
void point_physics_dispose(void);
void point_physics_initialize_for_new_map(void);
void point_physics_dispose_from_old_map(void);
real point_physics_definition_get_mass(point_physics_definition *physics, real radius);
point_physics_definition *point_physics_definition_interpolate(point_physics_definition const *physics1, point_physics_definition const *physics2, real t, point_physics_definition *result);

/* ---------- globals */

extern bool debug_point_physics;

#ifdef TAG_BUILD
struct tag_reference_definition;

extern tag_reference_definition global_point_physics_reference;
#endif

#endif // __POINT_PHYSICS_H__
