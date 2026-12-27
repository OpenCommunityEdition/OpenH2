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

#define THIS_FILE "..\\physics\\point_physics.cpp"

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

#ifdef TAG_BUILD
static bool point_physics_postprocess(long tag_index, point_physics_definition *definition, bool for_editing);
#endif
static void render_debug_point_physics(point_physics_definition const *definition, real_point3d const *position, real radius);

/* ---------- definitions */

#ifdef TAG_BUILD
TAG_REFERENCE_DEFINITION(global_point_physics_reference, POINT_PHYSICS_DEFINITION_TAG);

TAG_FLAGS(point_physics_flags, NUMBER_OF_POINT_PHYSICS_DEFINITION_FLAGS)
{
	"UNUSED",
	"collides with structures",
	"collides with water surface",
	"uses simple wind#the wind on this point won't have high-frequency variations",
	"uses damped wind#the wind on this point will be artificially slow",
	"no gravity#the point is not affected by gravity"
};

TAG_GROUP_FULL(point_physics, POINT_PHYSICS_DEFINITION_TAG, 1, sizeof(struct point_physics_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL, point_physics_postprocess, NULL, NULL, handle_missing_point_physics)
{
	{ _field_long_flags, "flags", &point_physics_flags },
	FIELD_PAD(7 * sizeof(long)),
	{ _field_real, "density:g/mL" },
	{ _field_real, "air friction" },
	{ _field_real, "water friction" },
	{ _field_real, "surface friction#when hitting the ground or interior, percentage of velocity lost in one collision" },
	{ _field_real, "elasticity#0.0 is inelastic collisions (no bounce) 1.0 is perfectly elastic (reflected velocity equals incoming velocity)" },
	FIELD_PAD(3 * sizeof(long)),
	FIELD_EXPLANATION("Densities (g/mL)",
		"air        0.0011 (g/mL)\n"
		"snow       0.128\n"
		"cork       0.24\n"
		"cedar      0.43\n"
		"oak        0.866\n"
		"ice        0.897\n"
		"water      1.0\n"
		"soil       1.1\n"
		"cotton     1.491\n"
		"dry earth  1.52\n"
		"sand       1.7\n"
		"granite    2.4\n"
		"glass      2.5\n"
		"iron       7.65\n"
		"steel      7.77\n"
		"lead       11.37\n"
		"uranium    18.74\n"
		"gold       19.3\n"),
	FIELD_TERMINATOR
};
#endif

/* ---------- globals */

bool debug_point_physics;

static real global_air_mass_over_radius_cubed;
static real global_water_mass_over_radius_cubed;

/* ---------- public code */

void point_physics_initialize(void)
{
}

void point_physics_dispose(void)
{
}

void point_physics_initialize_for_new_map(void)
{
	global_air_mass_over_radius_cubed = global_air_density_get() * KILOGRAMS_PER_GRAM * SPHERE_VOLUME_OVER_RADIUS_CUBED * CUBIC_CENTIMETERS_PER_WORLD_UNIT_CUBED;
	global_water_mass_over_radius_cubed = global_water_density_get() * KILOGRAMS_PER_GRAM * SPHERE_VOLUME_OVER_RADIUS_CUBED * CUBIC_CENTIMETERS_PER_WORLD_UNIT_CUBED;
}

void point_physics_dispose_from_old_map(void)
{
}

#ifdef TAG_BUILD
static bool point_physics_postprocess(
	long tag_index,
	point_physics_definition *definition,
	bool for_editing)
{
	bool result = true;

	if (!for_editing)
	{
		definition->air_friction *= SQUARE_CENTIMETERS_PER_SQUARE_METER;
		definition->water_friction *= SQUARE_CENTIMETERS_PER_SQUARE_METER;
		definition->runtime_water_buoyancy_scale = 1.0f;
		definition->runtime_air_buoyancy_scale = 1.0f;
		definition->runtime_mass_over_radius_cubed = KILOGRAMS_PER_GRAM * definition->density * SPHERE_VOLUME_OVER_RADIUS_CUBED * CUBIC_CENTIMETERS_PER_WORLD_UNIT_CUBED;
	}

	return result;
}
#endif

real point_physics_definition_get_mass(
	point_physics_definition *physics,
	real radius)
{
	return physics->runtime_mass_over_radius_cubed * radius * radius * radius;
}

unsigned long point_physics_update(
	long flags,
	point_physics_definition const *definition,
	location *location,
	short force_weather_palette_index,
	real_point3d *position,
	real_vector3d *translational_velocity,
	real_vector3d const *translational_force,
	real_vector3d *collision_normal,
	c_global_material_type *collision_global_material_type,
	real radius,
	real dt)
{
	unsigned long result_flags = 0;

	match_assert_valid_real_point3d(THIS_FILE, 206, position);
	match_assert_valid_real_vector3d(THIS_FILE, 207, translational_velocity);
	match_assert(THIS_FILE, 208, !translational_force || valid_real_vector3d(translational_force));
	match_assert(THIS_FILE, 209, radius>=0.f);

	if (dt != 0.0f)
	{
		real buoyancy_scale;
		real_vector3d local_velocity;
		real velocity_fraction_lost;
		real friction;
		real radius2 = (radius * radius);
		real radius3 = (radius2 * radius);
		real mass = definition->runtime_mass_over_radius_cubed;
		real dt_over_mass;
		unsigned long wind_flags = 0;
		unsigned long collision_flags = 0;
		bool under_water;

		SET_FLAG(wind_flags, _scenario_current_simple_bit, TEST_FLAG(definition->flags, _point_physics_simple_wind_bit));
		SET_FLAG(wind_flags, _scenario_current_damped_bit, TEST_FLAG(definition->flags, _point_physics_damped_wind_bit));

		if (TEST_FLAG(flags, _point_physics_ignore_position_bit))
		{
			under_water = TEST_FLAG(flags, _point_physics_ignore_position_under_water_bit);
			scenario_get_current_from_weather_palette(position, &local_velocity, wind_flags, force_weather_palette_index);
		}
		else
		{
			under_water = scenario_get_current(location, position, &local_velocity, wind_flags);
		}

		if (under_water)
		{
			mass += global_water_mass_over_radius_cubed;
			buoyancy_scale = 1.0f - 2.0f * definition->density / (definition->density + global_water_density_get());
			friction = definition->water_friction * radius2;
			SET_FLAG(result_flags, _point_physics_in_water_bit, true);
		}
		else
		{
			mass += global_air_mass_over_radius_cubed;
			buoyancy_scale = 1.0f - 2.0f * definition->density / (definition->density + global_air_density_get());
			friction = definition->air_friction * radius2;
			SET_FLAG(result_flags, _point_physics_in_air_bit, true);
		}

		if (TEST_FLAG(definition->flags, _point_physics_no_gravity_bit))
		{
			buoyancy_scale = 0.0f;
		}

		mass *= radius3;

		if (mass != 0.0)
		{
			dt_over_mass = dt / mass;
			velocity_fraction_lost = friction * dt_over_mass;
			velocity_fraction_lost = PIN(velocity_fraction_lost, 0.0f, 1.0f);

			if (translational_force)
			{
				translational_velocity->i += translational_force->i * dt_over_mass;
				translational_velocity->j += translational_force->j * dt_over_mass;
				translational_velocity->k += translational_force->k * dt_over_mass;
			}
		}
		else
		{
			velocity_fraction_lost = friction != 0.0f ? 1.0f : 0.0f;
		}

		translational_velocity->k += buoyancy_scale * global_gravity_get() * dt;
		translational_velocity->i += velocity_fraction_lost * (local_velocity.i - translational_velocity->i);
		translational_velocity->j += velocity_fraction_lost * (local_velocity.j - translational_velocity->j);
		translational_velocity->k += velocity_fraction_lost * (local_velocity.k - translational_velocity->k);

		if (TEST_FLAG(definition->flags, _point_physics_structure_collisions_bit))
		{
			SET_FLAG(collision_flags, _collision_test_structure_bit, true);
			SET_FLAG(collision_flags, _collision_test_instanced_geometry_bit, true);
			SET_FLAG(collision_flags, _collision_test_front_facing_surfaces_bit, true);
		}

		if (TEST_FLAG(definition->flags, _point_physics_water_collisions_bit))
		{
			SET_FLAG(collision_flags, _collision_test_media_bit, true);
			SET_FLAG(collision_flags, _collision_test_front_facing_surfaces_bit, true);
		}

		if (collision_flags != 0 && !TEST_FLAG(flags, _point_physics_force_no_collisions_bit))
		{
			collision_log_begin_user(THIS_FILE, 302, _collision_user_point_physics);

			for (short collision_count = 0; dt != 0.0f && collision_count < MAXIMUM_POINT_PHYSICS_COLLISIONS; collision_count++)
			{
				collision_result collision;
				real_vector3d displacement;

				displacement.i = translational_velocity->i * dt;
				displacement.j = translational_velocity->j * dt;
				displacement.k = translational_velocity->k * dt;

				if (collision_test_vector(collision_flags, position, &displacement, NONE, NONE, &collision))
				{
					real_vector3d velocity_parallel;
					real_vector3d velocity_perpendicular;
					real push_out_distance = MIN(radius, 0.005f);

					if (collision.type == _collision_result_media)
					{
						SET_FLAG(result_flags, _point_physics_collided_with_water_bit, true);
					}
					else if (collision.type == _collision_result_structure)
					{
						SET_FLAG(result_flags, _point_physics_collided_with_structure_bit, true);
					}

					if (collision_normal)
					{
						*collision_normal = collision.plane.n;
					}

					if (collision_global_material_type)
					{
						*collision_global_material_type = collision.global_material_type;
					}

					component_vectors_from_normal3d(translational_velocity, &collision.plane.n, &velocity_parallel, &velocity_perpendicular);

					translational_velocity->i = (1.0f - definition->contact_friction) * velocity_perpendicular.i - definition->elasticity * velocity_parallel.i;
					translational_velocity->j = (1.0f - definition->contact_friction) * velocity_perpendicular.j - definition->elasticity * velocity_parallel.j;
					translational_velocity->k = (1.0f - definition->contact_friction) * velocity_perpendicular.k - definition->elasticity * velocity_parallel.k;

					if (collision.location.leaf_index != NONE)
					{
						*location = collision.location;
					}

					position->x = push_out_distance * collision.plane.n.i + collision.point.x;
					position->y = push_out_distance * collision.plane.n.j + collision.point.y;
					position->z = push_out_distance * collision.plane.n.k + collision.point.z;

					dt -= collision.t * dt;
				}
				else
				{
					if (collision.location.leaf_index != NONE)
					{
						*location = collision.location;
					}

					*position = collision.point;
					break;
				}
			}

			collision_log_end_user(THIS_FILE, 345);
		}
		else
		{
			::location new_location;

			point_from_line3d(position, translational_velocity, dt, position);
			scenario_location_from_point(&new_location, position);
			if (new_location.leaf_index != NONE)
			{
				*location = new_location;
			}
		}
	}

	if (debug_point_physics)
	{
		render_debug_point_physics(definition, position, radius);
	}

	return result_flags;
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

/* ---------- private code */

static void render_debug_point_physics(
	point_physics_definition const *definition,
	real_point3d const *position,
	real radius)
{
	render_debug_point(true, position, radius, TEST_FLAG(definition->flags, _point_physics_structure_collisions_bit) ? global_real_argb_red : global_real_argb_green);
}
