#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/materials.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "physics/physics_constants.h"
#include "physics/point_physics.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "scenario/wind.h"
#include "tag_files/tag_defaults.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\point_physics.cpp"

#define SQUARE_CENTIMETERS_PER_SQUARE_METER 10000.0f
#define KILOGRAMS_PER_GRAM 0.001f
#define SPHERE_VOLUME_OVER_RADIUS_CUBED 4.1887903f
#define CUBIC_CENTIMETERS_PER_WORLD_UNIT_CUBED 28316846.592f

enum
{
	MAXIMUM_POINT_PHYSICS_COLLISIONS = 3
};

enum
{
	_point_physics_flamethrower_collision_bit = 0,
	_point_physics_structure_collisions_bit,
	_point_physics_water_collisions_bit,
	_point_physics_simple_wind_bit,
	_point_physics_damped_wind_bit,
	_point_physics_no_gravity_bit,
	NUMBER_OF_POINT_PHYSICS_DEFINITION_FLAGS
};

enum
{
	_point_physics_in_air_bit = 0,
	_point_physics_in_water_bit,
	_point_physics_collided_with_structure_bit,
	_point_physics_collided_with_water_bit,
	NUMBER_OF_POINT_PHYSICS_RESULT_FLAGS
};

enum
{
	_point_physics_ignore_position_bit = 0,
	_point_physics_ignore_position_under_water_bit,
	_point_physics_force_no_collisions_bit,
	NUMBER_OF_POINT_PHYSICS_FLAGS
};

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

real point_physics_definition_get_mass(point_physics_definition *physics, real radius);
point_physics_definition *point_physics_definition_interpolate(point_physics_definition const *physics1, point_physics_definition const *physics2, real t, point_physics_definition *result);

/* ---------- globals */

bool debug_point_physics;

real global_air_mass_over_radius_cubed;
real global_water_mass_over_radius_cubed;

/* ---------- public code */

void point_physics_initialize_for_new_map(void)
{
	global_air_mass_over_radius_cubed = global_air_density_get() * KILOGRAMS_PER_GRAM * SPHERE_VOLUME_OVER_RADIUS_CUBED * CUBIC_CENTIMETERS_PER_WORLD_UNIT_CUBED;
	global_water_mass_over_radius_cubed = global_water_density_get() * KILOGRAMS_PER_GRAM * SPHERE_VOLUME_OVER_RADIUS_CUBED * CUBIC_CENTIMETERS_PER_WORLD_UNIT_CUBED;
}

real point_physics_definition_get_mass(
	point_physics_definition *physics,
	real radius)
{
	return physics->runtime_mass_over_radius_cubed * radius * radius * radius;
}

point_physics_definition *point_physics_definition_interpolate(
	point_physics_definition const *physics1,
	point_physics_definition const *physics2,
	real t,
	point_physics_definition *result)
{
	real om_t = 1.0f - t;

	match_assert(THIS_FILE, 374, physics1);
	match_assert(THIS_FILE, 375, physics2);
	match_assert(THIS_FILE, 376, t>=0.f && t<=1.f);
	match_assert(THIS_FILE, 377, result);

	result->flags = physics1->flags;
	result->density = physics1->density * om_t + physics2->density * t;
	result->runtime_water_buoyancy_scale = physics1->runtime_water_buoyancy_scale * om_t + physics2->runtime_water_buoyancy_scale * t;
	result->runtime_air_buoyancy_scale = physics1->runtime_air_buoyancy_scale * om_t + physics2->runtime_air_buoyancy_scale * t;
	result->runtime_mass_over_radius_cubed = physics1->runtime_mass_over_radius_cubed * om_t + physics2->runtime_mass_over_radius_cubed * t;
	result->air_friction = physics1->air_friction * om_t + physics2->air_friction * t;
	result->water_friction = physics1->water_friction * om_t + physics2->water_friction * t;
	result->contact_friction = physics1->contact_friction * om_t + physics2->contact_friction * t;
	result->elasticity = physics1->elasticity * om_t + physics2->elasticity * t;

	return result;
}

void point_physics_initialize(void)
{
}

void point_physics_dispose(void)
{
}

void point_physics_dispose_from_old_map(void)
{
}
