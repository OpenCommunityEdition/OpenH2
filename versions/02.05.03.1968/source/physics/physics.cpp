/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/materials.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "objects/damage.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_features.h"
#include "physics/collision_models.h"
#include "physics/collisions.h"
#include "physics/physics.h"
#include "physics/physics_constants.h"
#include "physics/physics_definitions.h"
#include "render/old_render_debug.h"
#include "scenario/scenario.h"
#include "structures/structures.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/unit_definitions.h"
#include "units/vehicles.h"

#include <float.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\physics\\physics.cpp"

/* ---------- macros */

#define DEGREES_TO_RADIANS(angle) ((angle) * 0.017453292f)

/* ---------- prototypes */

static void compute_ground_plane(long object_index, mass_point_datum *mass_point, mass_point_definition const *mass_point_definition);
static void friction_evaluate(short type, real parallel_scale, real perpendicular_scale, friction_datum *friction, real_vector3d *forward, real_vector3d *up);
static void physics_compute_unit_collisions(long vehicle_index);
static bool physics_compute_biped_collision(collision_model_instance *instance, long biped_index);
static bool physics_compute_vehicle_collision(physics_instance const *instance0, physics_instance const *instance1);
static void rotate_vectors3d_by_angular_velocity(real_vector3d const *forward, real_vector3d const *up, real_vector3d const *angular_velocity, real_vector3d *rotated_forward, real_vector3d *rotated_up);
static void physics_update_old(long object_index, powered_mass_point_datum *powered_mass_points, mass_point_datum *mass_points, real_vector3d const *magic_force, real_vector3d const *magic_torque);

/* ---------- globals */

real global_gravity = DEFAULT_GRAVITY;
real global_water_density = 1.0f;
real global_air_density = 0.0011f;
real global_physics_collision_depth = 0.2f;
real_plane3d depths_of_hell = { { 0.0f, 0.0f, 1.0f }, -256.0f };
bool debug_physics_disable_penetration_freeze;

/* ---------- public code */

void physics_set_gravity_absolute(real gravity)
{
	global_gravity = SECONDS_PER_TICK * (gravity * SECONDS_PER_TICK);
}

void physics_set_gravity_earth_relative(real gravity)
{
	global_gravity = DEFAULT_GRAVITY * gravity;
}

inline s_material_physics_definition *material_physics_get(long material_physics_definition_index)
{
	s_material_physics_definition *definition = (s_material_physics_definition *)tag_get(MATERIAL_PHYSICS_DEFINITION_TAG, material_physics_definition_index);

	return definition;
}

inline real pin_fraction(real value, real value0, real value1)
{
	if (value0 < value1)
	{
		if (value <= value0)
		{
			return 0.0f;
		}
		else if (value >= value1)
		{
			return 1.0f;
		}
		else
		{
			return (value - value0) / (value1 - value0);
		}
	}
	else
	{
		if (value <= value1)
		{
			return 1.0f;
		}
		else if (value >= value0)
		{
			return 0.0f;
		}
		else
		{
			return (value0 - value) / (value0 - value1);
		}
	}
}

bool physics_instance_new(physics_instance *instance, long object_index)
{
	object_datum *object = object_get(object_index);
	object_definition *definition = object_definition_get(object->definition_index);
	bool success = false;

	if (definition->object.model.index != NONE)
	{
		s_model_definition *model = model_definition_get(definition->object.model.index);

		if (model->physics.index != NONE)
		{
			real_point3d negative_center_of_mass;

			instance->object_index = object_index;
			instance->physics = physics_definition_get(model->physics.index);
			instance->world_matrix.scale = 1.0f;
			object_get_origin(object_index, &instance->world_matrix.position);
			object_get_orientation(object_index, &instance->world_matrix.forward, &instance->world_matrix.up);
			cross_product3d(&instance->world_matrix.up, &instance->world_matrix.forward, &instance->world_matrix.left);
			set_real_point3d(&negative_center_of_mass, -instance->physics->center_of_mass.x, -instance->physics->center_of_mass.y, -instance->physics->center_of_mass.z);
			matrix4x3_transform_point(&instance->world_matrix, &negative_center_of_mass, &negative_center_of_mass);
			instance->world_matrix.position = negative_center_of_mass;
			success = true;
		}
	}

	return success;
}

bool physics_test_point(physics_instance const *instance, real_point3d const *point)
{
	real_point3d transformed_point;
	short mass_point_index;

	matrix4x3_inverse_transform_point(&instance->world_matrix, point, &transformed_point);
	for (mass_point_index = 0; mass_point_index < instance->physics->mass_points.count; mass_point_index++)
	{
		mass_point_definition const *mass_point = TAG_BLOCK_GET_ELEMENT(&instance->physics->mass_points, mass_point_index, ::mass_point_definition);

		if (point_in_sphere(&transformed_point, &mass_point->position, mass_point->radius))
		{
			return true;
		}
	}

	return false;
}

bool physics_test_vector(physics_instance const *instance, real_point3d const *point, real_vector3d const *vector, physics_test_vector_result *result)
{
	bool hit = false;
	real_point3d transformed_point;
	real_vector3d transformed_vector;
	short mass_point_index;

	result->t = FLT_MAX;

	matrix4x3_inverse_transform_point(&instance->world_matrix, point, &transformed_point);
	matrix4x3_inverse_transform_vector(&instance->world_matrix, vector, &transformed_vector);
	for (mass_point_index = 0; mass_point_index < instance->physics->mass_points.count; mass_point_index++)
	{
		mass_point_definition const *mass_point = TAG_BLOCK_GET_ELEMENT(&instance->physics->mass_points, mass_point_index, ::mass_point_definition);
		real t;
		real_vector3d normal;

		if (sphere_test_vector3d(&mass_point->position, mass_point->radius, &transformed_point, &transformed_vector, &t, &normal) && result->t > t)
		{
			real_point3d intersection;

			point_from_line3d(&transformed_point, &transformed_vector, t, &intersection);
			result->t = t;
			plane3d_from_point_and_normal(&result->plane, &intersection, &normal);
			hit = true;
		}
	}

	if (hit)
	{
		matrix4x3_transform_plane(&instance->world_matrix, &result->plane, &result->plane);
	}

	return hit;
}

bool physics_get_features_in_sphere(physics_instance const *instance, real_point3d const *center, real radius, real height, real width, collision_feature_list *features)
{
	short mass_point_index;

	for (mass_point_index = 0; mass_point_index < instance->physics->mass_points.count; mass_point_index++)
	{
		mass_point_definition const *mass_point = TAG_BLOCK_GET_ELEMENT(&instance->physics->mass_points, mass_point_index, ::mass_point_definition);
		real_point3d mass_point_center;
		real scaled_radius;

		matrix4x3_transform_point(&instance->world_matrix, &mass_point->position, &mass_point_center);
		scaled_radius = instance->world_matrix.scale * mass_point->radius;
		collision_features_from_point(&mass_point_center, height, width + scaled_radius, instance->object_index, NONE, NONE, 0, UNSIGNED_CHAR_MAX, NONE, features);
	}

	return features->count[_collision_feature_sphere] || features->count[_collision_feature_cylinder] || features->count[_collision_feature_prism];
}

void physics_update(long object_index, powered_mass_point_datum *powered_mass_points, mass_point_datum *mass_points, real_vector3d const *magic_force, real_vector3d const *magic_torque)
{
	object_datum *object = object_get(object_index);
	object_definition *definition = object_definition_get(object->definition_index);
	s_model_definition *model_definition = model_definition_get(definition->object.model.index);
	physics_definition *physics = physics_definition_get(model_definition->physics.index);

	if (physics->radius > 0.0f)
	{
		physics_update_old(object_index, powered_mass_points, mass_points, magic_force, magic_torque);
	}
	else
	{
		physics_instance instance;
		real_vector3d total_force, total_torque;

		physics_instance_new(&instance, object_index);
		if (powered_mass_points)
		{
			short powered_mass_point_index;

			for (powered_mass_point_index = 0; powered_mass_point_index < physics->powered_mass_points.count; powered_mass_point_index++)
			{
				powered_mass_point_datum *powered_mass_point = &powered_mass_points[powered_mass_point_index];

				matrix4x3_rotation_from_quaternion(&powered_mass_point->rotation_matrix, &powered_mass_point->rotation);
			}
		}
		physics_compute_new(&instance, powered_mass_points, mass_points, &total_force, &total_torque);

		{
			vehicle_datum *vehicle = vehicle_get(object_index);

			add_vectors3d(&total_force, &vehicle->vehicle.collision_force, &total_force);
			add_vectors3d(&total_torque, &vehicle->vehicle.collision_torque, &total_torque);
			set_real_vector3d(&vehicle->vehicle.collision_force, 0.0f, 0.0f, 0.0f);
			set_real_vector3d(&vehicle->vehicle.collision_torque, 0.0f, 0.0f, 0.0f);
		}

		if (magic_force)
		{
			match_assert_valid_real_vector3d(THIS_FILE, 297, magic_force);
			add_vectors3d(&total_force, magic_force, &total_force);
		}
		if (magic_torque)
		{
			match_assert_valid_real_vector3d(THIS_FILE, 303, magic_torque);
			add_vectors3d(&total_torque, magic_torque, &total_torque);
		}
		physics_update_new(&instance, powered_mass_points, mass_points, &total_force, &total_torque);
		physics_compute_unit_collisions(object_index);
	}
}

/* ---------- private code */

static void compute_ground_plane(long object_index, mass_point_datum *mass_point, mass_point_definition const *mass_point_definition)
{
	collision_feature_list features;
	collision_plane collision;

	mass_point->ground_plane = depths_of_hell;
	mass_point->ground_global_material_index = k_global_material_index_none;
	mass_point->ground_depth = mass_point_definition->radius - plane3d_distance_to_point(&mass_point->ground_plane, &mass_point->position);

	if (collision_get_features_in_sphere(_collision_test_for_vehicles_flags, &mass_point->position, mass_point_definition->radius, 0.0f, mass_point_definition->radius, object_index, &features) &&
		collision_features_test_point(&features, &mass_point->position, &collision))
	{
		mass_point->ground_plane = collision.plane;
		mass_point->ground_depth = collision.t;
		mass_point->ground_global_material_index = k_global_material_index_none;
		object_get_material(collision.object_index, collision.material_index, NULL, &mass_point->ground_global_material_index);
		SET_FLAG(mass_point->flags, _point_on_volatile_surface_bit, TEST_FLAG(collision.flags, _collision_surface_breakable_bit) ||
			(collision.object_index != NONE && !TEST_FLAG(_object_mask_scenery, object_get_type(collision.object_index))));

		if (collision.object_index != NONE)
		{
			object_deplete_shield(collision.object_index);
		}
	}
}

static void friction_evaluate(short type, real parallel_scale, real perpendicular_scale, friction_datum *friction, real_vector3d *forward, real_vector3d *up)
{
	if (type == _friction_type_point)
	{
		friction->parallel = friction->friction;
		set_real_vector3d(&friction->perpendicular, 0.0f, 0.0f, 0.0f);
	}
	else
	{
		switch (type)
		{
		case _friction_type_forward:
			component_vectors_from_normal3d(&friction->friction, forward, &friction->parallel, &friction->perpendicular);
			break;
		case _friction_type_left:
			{
				real_vector3d left;

				cross_product3d(up, forward, &left);
				component_vectors_from_normal3d(&friction->friction, &left, &friction->parallel, &friction->perpendicular);
			}
			break;
		case _friction_type_up:
			component_vectors_from_normal3d(&friction->friction, up, &friction->parallel, &friction->perpendicular);
			break;
		default:
			match_vassert(THIS_FILE, 388, false, NULL);
			break;
		}

		scale_vector3d(&friction->parallel, parallel_scale, &friction->parallel);
		scale_vector3d(&friction->perpendicular, perpendicular_scale, &friction->perpendicular);
		add_vectors3d(&friction->parallel, &friction->perpendicular, &friction->friction);
	}
}

void physics_compute_new(physics_instance const *instance, powered_mass_point_datum const *powered_mass_points, mass_point_datum *mass_points, real_vector3d *total_force, real_vector3d *total_torque)
{
	object_datum *object = object_get(instance->object_index);
	physics_definition const *physics = instance->physics;
	real gravity = global_gravity * physics->gravity_scale;

	set_real_vector3d(total_force, 0.0f, 0.0f, -physics->mass * gravity);
	set_real_vector3d(total_torque, 0.0f, 0.0f, 0.0f);
	csmemset(mass_points, 0, sizeof(mass_point_datum) * physics->mass_points.count);

	for (short mass_point_index = 0; mass_point_index < physics->mass_points.count; mass_point_index++)
	{
		mass_point_definition const *mass_point_definition = TAG_BLOCK_GET_ELEMENT(&physics->mass_points, mass_point_index, ::mass_point_definition);
		mass_point_datum *mass_point = &mass_points[mass_point_index];
		powered_mass_point_definition const *powered_mass_point_definition = mass_point_definition->powered_mass_point_index != NONE && powered_mass_points ? TAG_BLOCK_GET_ELEMENT(&physics->powered_mass_points, mass_point_definition->powered_mass_point_index, ::powered_mass_point_definition) : NULL;
		powered_mass_point_datum const *powered_mass_point = powered_mass_point_definition ? &powered_mass_points[mass_point_definition->powered_mass_point_index] : NULL;

		mass_point->flags = 0;
		matrix4x3_transform_point(&instance->world_matrix, &mass_point_definition->position, &mass_point->position);
		if (powered_mass_point)
		{
			real_matrix4x3 powered_world_matrix;

			matrix4x3_multiply(&instance->world_matrix, &powered_mass_point->rotation_matrix, &powered_world_matrix);
			matrix4x3_transform_normal(&powered_world_matrix, &mass_point_definition->forward, &mass_point->forward);
			matrix4x3_transform_normal(&powered_world_matrix, &mass_point_definition->up, &mass_point->up);
		}
		else
		{
			matrix4x3_transform_normal(&instance->world_matrix, &mass_point_definition->forward, &mass_point->forward);
			matrix4x3_transform_normal(&instance->world_matrix, &mass_point_definition->up, &mass_point->up);
		}
		scenario_location_from_point(&mass_point->location, &mass_point->position);
		vector_from_points3d(&object->object.position, &mass_point->position, &mass_point->radius);
		cross_product3d(&object->object.angular_velocity, &mass_point->radius, &mass_point->velocity);
		add_vectors3d(&mass_point->velocity, &object->object.translational_velocity, &mass_point->velocity);
		compute_ground_plane(instance->object_index, mass_point, mass_point_definition);
		mass_point->water_depth = scenario_location_water_depth(&mass_point->location, &mass_point->position);

		if (mass_point->ground_depth > 0.0f)
		{
			s_material_physics_definition default_material_physics = { 0 };
			s_global_material_definition *material = global_get_material(mass_point->ground_global_material_index);
			s_material_physics_definition *material_physics = &default_material_physics;

			if (material && material->material_physics.index != NONE)
			{
				material_physics = material_physics_get(material->material_physics.index);
			}

			real ground_friction = material_physics->ground_friction_scale > 0.0f && physics->mass <= 7500.0f ? material_physics->ground_friction_scale * physics->ground_friction : physics->ground_friction;
			real ground_friction_normal_k1 = material_physics->ground_friction_normal_k1_scale > 0.0f ? material_physics->ground_friction_normal_k1_scale * physics->ground_normal_k1 : physics->ground_normal_k1;
			real ground_friction_normal_k0 = material_physics->ground_friction_normal_k0_scale > 0.0f ? material_physics->ground_friction_normal_k0_scale * physics->ground_normal_k0 : physics->ground_normal_k0;
			real ground_depth = material_physics->ground_depth_scale > 0.0f ? material_physics->ground_depth_scale * physics->ground_depth : physics->ground_depth;
			real ground_damp_fraction = material_physics->ground_damp_fraction_scale > 0.0f ? material_physics->ground_damp_fraction_scale * physics->ground_damp_fraction : physics->ground_damp_fraction;
			real normal_speed = dot_product3d(&mass_point->velocity, &mass_point->ground_plane.n);
			real ground_friction_magnitude;

			mass_point->normal_force_magnitude = (global_gravity * mass_point->ground_depth / ground_depth - ground_damp_fraction * normal_speed) * physics->mass;
			scale_vector3d(&mass_point->ground_plane.n, mass_point->normal_force_magnitude, &mass_point->normal_force);
			ground_friction_magnitude = -ground_friction * mass_point_definition->mass;
			point_from_line3d((real_point3d *)&mass_point->velocity, &mass_point->ground_plane.n, -normal_speed, (real_point3d *)&mass_point->velocity_relative_to_ground);
			scale_vector3d(&mass_point->velocity_relative_to_ground, ground_friction_magnitude, &mass_point->ground_friction.friction);

			if (powered_mass_point_definition && TEST_FLAG(powered_mass_point_definition->flags, _powered_mass_point_ground_friction_bit) && powered_mass_point->ground_friction_velocity != 0.0f)
			{
				real ground_normal_fraction = pin_fraction(mass_point->ground_plane.n.k, ground_friction_normal_k0, ground_friction_normal_k1);
				real up_projection = dot_product3d(&mass_point->up, &mass_point->ground_plane.n);
				real pinned_up_fraction = PIN(up_projection, 0.0f, 1.0f);
				real powered_friction_scale = ground_normal_fraction * ground_normal_fraction * pinned_up_fraction * pinned_up_fraction * ground_friction_magnitude;
				real_vector3d desired_velocity, velocity_parallel;
				real desired_normal_component;

				scale_vector3d(&mass_point->forward, -powered_mass_point->ground_friction_velocity, &desired_velocity);
				desired_normal_component = dot_product3d(&desired_velocity, &mass_point->ground_plane.n);
				point_from_line3d((real_point3d *)&desired_velocity, &mass_point->ground_plane.n, -desired_normal_component, (real_point3d *)&velocity_parallel);
				add_vectors3d(&mass_point->velocity_relative_to_ground, &velocity_parallel, &mass_point->velocity_relative_to_ground);
				point_from_line3d((real_point3d *)&mass_point->ground_friction.friction, &velocity_parallel, powered_friction_scale, (real_point3d *)&mass_point->ground_friction.friction);
			}
			friction_evaluate(mass_point_definition->friction_type, mass_point_definition->friction_parallel_scale, mass_point_definition->friction_perpendicular_scale, &mass_point->ground_friction, &mass_point->forward, &mass_point->up);
		}

		if (mass_point->water_depth > 0.0f)
		{
			real water_fraction = mass_point->water_depth < physics->water_depth ? mass_point->water_depth / physics->water_depth : 1.0f;

			if (mass_point_definition->density > 0.0f && physics->water_depth > 0.0f)
			{
				mass_point->water_pressure_magnitude = water_fraction * physics->water_density / mass_point_definition->density * mass_point_definition->mass * gravity;
				set_real_vector3d(&mass_point->water_pressure, 0.0f, 0.0f, mass_point->water_pressure_magnitude);
			}
			if (powered_mass_point_definition && TEST_FLAG(powered_mass_point_definition->flags, _powered_mass_point_water_friction_bit) && powered_mass_point->water_friction_velocity != 0.0f)
			{
				real_vector3d velocity;

				point_from_line3d((real_point3d *)&mass_point->velocity, &mass_point->forward, (-powered_mass_point->water_friction_velocity), (real_point3d *)&velocity);
				scale_vector3d(&velocity, (-physics->water_friction * mass_point_definition->mass), &mass_point->water_friction.friction);
			}
			else
			{
				scale_vector3d(&mass_point->velocity, (-physics->water_friction * mass_point_definition->mass), &mass_point->water_friction.friction);
			}
			friction_evaluate(mass_point_definition->friction_type, mass_point_definition->friction_parallel_scale, mass_point_definition->friction_perpendicular_scale, &mass_point->water_friction, &mass_point->forward, &mass_point->up);

			if (powered_mass_point_definition && TEST_FLAG(powered_mass_point_definition->flags, _powered_mass_point_water_lift_bit) && powered_mass_point->water_lift_ratio != 0.0f)
			{
				real speed = fabs(dot_product3d(&mass_point->velocity, &mass_point->forward));
				real lift = water_fraction * powered_mass_point->water_lift_ratio * physics->mass * speed;

				point_from_line3d((real_point3d *)&mass_point->powered_force, &mass_point->up, lift, (real_point3d *)&mass_point->powered_force);
			}
		}

		if (powered_mass_point_definition && TEST_FLAG(powered_mass_point_definition->flags, _powered_mass_point_air_friction_bit) && powered_mass_point->air_friction_velocity != 0.0f)
		{
			real_vector3d velocity;

			point_from_line3d((real_point3d *)&mass_point->velocity, &mass_point->forward, (-powered_mass_point->air_friction_velocity), (real_point3d *)&velocity);
			scale_vector3d(&velocity, (-physics->air_friction * mass_point_definition->mass), &mass_point->air_friction.friction);
		}
		else
		{
			scale_vector3d(&mass_point->velocity, (-physics->air_friction * mass_point_definition->mass), &mass_point->air_friction.friction);
		}
		friction_evaluate(mass_point_definition->friction_type, mass_point_definition->friction_parallel_scale, mass_point_definition->friction_perpendicular_scale, &mass_point->air_friction, &mass_point->forward, &mass_point->up);
		if (powered_mass_point_definition && TEST_FLAG(powered_mass_point_definition->flags, _powered_mass_point_air_lift_bit) && powered_mass_point->air_lift_ratio != 0.0f)
		{
			real speed = fabs(dot_product3d(&mass_point->velocity, &mass_point->forward));
			real lift = powered_mass_point->air_lift_ratio * physics->mass * speed;

			point_from_line3d((real_point3d *)&mass_point->powered_force, &mass_point->up, lift, (real_point3d *)&mass_point->powered_force);
		}

		SET_FLAG(mass_point->flags, _point_at_rest_bit, magnitude_squared3d(&mass_point->velocity) < SECONDS_PER_TICK * SECONDS_PER_TICK);
		SET_FLAG(mass_point->flags, _point_on_ground_bit, mass_point->ground_depth > 0.0f);
		SET_FLAG(mass_point->flags, _point_in_water_bit, mass_point->water_depth > 0.0f);
		if (powered_mass_point_definition)
		{
			if (TEST_FLAG(powered_mass_point_definition->flags, _powered_mass_point_thrust_bit))
			{
				real thrust = powered_mass_point->thrust_fraction * physics->mass;

				point_from_line3d((real_point3d *)&mass_point->powered_force, &mass_point->forward, thrust, (real_point3d *)&mass_point->powered_force);
			}
			if (TEST_FLAG(powered_mass_point_definition->flags, _powered_mass_point_antigrav_bit))
			{
				real_point3d point = mass_point->position;
				real_vector3d vector;
				collision_result collision;

				scale_vector3d(global_down3d, mass_point_definition->radius + powered_mass_point_definition->antigrav_height, &vector);
				if (collision_test_vector(_collision_test_for_vehicles_flags, &point, &vector, instance->object_index, &collision))
				{
					real ground_distance = (mass_point_definition->radius + powered_mass_point_definition->antigrav_height) * collision.t - mass_point_definition->radius;
					real orientation_fraction = pin_fraction(mass_point->up.k, powered_mass_point_definition->antigrav_normal_k0, powered_mass_point_definition->antigrav_normal_k1);
					real height_fraction = ground_distance > 0.0f ? 1.0f - ground_distance / powered_mass_point_definition->antigrav_height : 1.0f;
					real normal_component = dot_product3d(&mass_point->velocity, &collision.plane.n);
					real magnitude = powered_mass_point->antigrav_fraction * powered_mass_point_definition->antigrav_strength * orientation_fraction * physics->mass * (global_gravity * height_fraction * height_fraction - powered_mass_point_definition->antigrav_damp_fraction * normal_component);

					point_from_line3d((real_point3d *)&mass_point->powered_force, &collision.plane.n, magnitude, (real_point3d *)&mass_point->powered_force);
					SET_FLAG(mass_point->flags, _point_antigraving_bit, true);
				}
			}
		}

		add_vectors3d(&mass_point->force, &mass_point->normal_force, &mass_point->force);
		add_vectors3d(&mass_point->force, &mass_point->ground_friction.friction, &mass_point->force);
		add_vectors3d(&mass_point->force, &mass_point->water_pressure, &mass_point->force);
		add_vectors3d(&mass_point->force, &mass_point->water_friction.friction, &mass_point->force);
		add_vectors3d(&mass_point->force, &mass_point->air_friction.friction, &mass_point->force);
		add_vectors3d(&mass_point->force, &mass_point->powered_force, &mass_point->force);
		cross_product3d(&mass_point->radius, &mass_point->force, &mass_point->torque);
		add_vectors3d(total_force, &mass_point->force, total_force);
		add_vectors3d(total_torque, &mass_point->torque, total_torque);
	}
}

static void physics_compute_unit_collisions(long vehicle_index)
{
	collision_model_instance model_instance;
	bool model_instance_valid = collision_model_instance_new(&model_instance, vehicle_index);
	physics_instance physics_instance;

	if (physics_instance_new(&physics_instance, vehicle_index))
	{
		vehicle_datum *vehicle = vehicle_get(vehicle_index);
		long unit_indices[k_maximum_objects_per_map];
		short unit_count = objects_in_sphere(FLAG(_object_class_collideable), model_instance_valid ? _object_mask_unit : _object_mask_vehicle, &vehicle->object.location, &vehicle->object.bounding_sphere_center, vehicle->object.bounding_sphere_radius, unit_indices, NUMBEROF(unit_indices));
		short unit_index;

		for (unit_index = 0; unit_index < unit_count; unit_index++)
		{
			long other_unit_index = unit_indices[unit_index];

			switch (object_get_type(other_unit_index))
			{
			case _object_type_biped:
				{
					biped_datum *biped = biped_get(other_unit_index);

					match_assert(THIS_FILE, 689, model_instance_valid);
					if (!TEST_FLAG(biped->object.damage_flags, _object_dead_bit))
					{
						physics_compute_biped_collision(&model_instance, other_unit_index);
					}
				}
				break;
			case _object_type_vehicle:
				if (other_unit_index != vehicle_index)
				{
					::physics_instance other_physics_instance;

					if (physics_instance_new(&other_physics_instance, other_unit_index))
					{
						vehicle_datum *other_vehicle = vehicle_get(other_unit_index);

						if (DATUM_INDEX_TO_ABSOLUTE_INDEX(other_unit_index) < DATUM_INDEX_TO_ABSOLUTE_INDEX(vehicle_index) || TEST_FLAG(other_vehicle->object.flags, _object_at_rest_bit) || other_physics_instance.physics->radius > 0.0f)
						{
							physics_compute_vehicle_collision(&physics_instance, &other_physics_instance);
						}
					}
				}
				break;
			}
		}
	}
}

static bool physics_compute_biped_collision(collision_model_instance *instance, long biped_index)
{
	real_point3d base;
	real height, width;
	bool hit = false;

	biped_get_physics_pill(biped_index, &base, &height, &width);
	if (collision_model_test_point(instance, &base))
	{
		hit = true;
	}
	else
	{
		collision_feature_list features;
		collision_plane collision;

		collision_features_new(&features);
		{
			real_point3d test_center;
			real test_radius;

			set_real_point3d(&test_center, base.x, base.y, 0.5f * height + base.z);
			test_radius = 0.5f * height + width;
			collision_model_get_features_in_sphere(instance, &test_center, test_radius, height, MAX(width - 0.015625f, 0.015625f), &features);
		}

		if (collision_features_test_point(&features, &base, &collision))
		{
			hit = true;
		}
	}

	if (hit)
	{
		vehicle_datum *vehicle = vehicle_get(instance->object_index);
		biped_datum *biped = biped_get(biped_index);
		real vehicle_velocity = magnitude3d(&vehicle->object.translational_velocity);
		real_vector3d acceleration_vector;
		bool cause_damage = false;

		vector_from_points3d(&vehicle->object.bounding_sphere_center, &biped->object.bounding_sphere_center, &acceleration_vector);
		normalize3d(&acceleration_vector);
		acceleration_vector.k += 0.8f;
		normalize3d(&acceleration_vector);
		scale_vector3d(&acceleration_vector, MAX(vehicle_velocity, 0.1f), &acceleration_vector);
		add_vectors3d(&acceleration_vector, &vehicle->object.translational_velocity, &acceleration_vector);
		scale_vector3d(&acceleration_vector, 0.5f, &acceleration_vector);
		biped_accelerate(biped_index, &acceleration_vector);
		point_from_line3d(&base, &acceleration_vector, 2.0f, &base);
		{
			real_point3d new_base;

			if (collision_fix_pill(_collision_test_for_bipeds_living_flags, &base, 2.0f * width, height, width, biped_index, &new_base))
			{
				new_base.z -= width;
				object_translate(biped_index, &new_base, NULL);
			}
			else
			{
				cause_damage = true;
			}
		}

		if (cause_damage || ((instance->object_index != biped->unit.last_vehicle_index || game_time_get() > biped->unit.game_time_at_last_vehicle_exit + 3 * TICKS_PER_SECOND) &&
			(vehicle_velocity > 2.0f * SECONDS_PER_TICK || distance_squared3d((real_point3d *)&vehicle->object.translational_velocity, (real_point3d *)&biped->object.translational_velocity) > SECONDS_PER_TICK * SECONDS_PER_TICK)))
		{
			s_game_globals_falling_damage *falling_damage = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->falling_damage, 0, s_game_globals_falling_damage);

			if (falling_damage->vehicle_collision_damage.index != NONE)
			{
				long owner_index = instance->object_index;
				object_datum *damage_owner = (object_datum *)vehicle;
				damage_data damage_data;

				if (vehicle->unit.driver_object_index != NONE)
				{
					owner_index = vehicle->unit.driver_object_index;
					damage_owner = object_get(vehicle->unit.driver_object_index);
				}
				damage_data_new(&damage_data, falling_damage->vehicle_collision_damage.index);
				damage_data.scale = 1.0f;
				damage_data.flags |= FLAG(_damage_area_of_effect_bit);
				damage_data.owner_player_index = damage_owner->object.owner_player_index;
				damage_data.owner_object_index = damage_owner->object.owner_object_index == NONE ? owner_index : damage_owner->object.owner_object_index;
				damage_data.owner_team_index = damage_owner->object.owner_team_index;
				damage_data.origin = biped->object.bounding_sphere_center;
				damage_data.epicenter = vehicle->object.bounding_sphere_center;
				damage_data.direction = acceleration_vector;
				normalize3d(&damage_data.direction);
				vehicle->vehicle.bipeds_killed++;
				object_cause_damage_simple(&damage_data, biped_index);
			}
			if (falling_damage->vehicle_killed_unit_damage_effect.index != NONE)
			{
				static real scales[] = { 0.5f, 0.25f, 1.0f };
				unit_definition *definition = unit_definition_get(biped->definition_index);
				damage_data damage_data;

				damage_data_new(&damage_data, falling_damage->vehicle_killed_unit_damage_effect.index);
				damage_data.scale = scales[PIN(definition->unit.blip_type, 0, NUMBEROF(scales) - 1)];
				damage_data.origin = biped->object.bounding_sphere_center;
				scale_vector3d(&acceleration_vector, -1.0f, &damage_data.direction);
				object_cause_damage_simple(&damage_data, instance->object_index);
			}
		}
	}

	return hit;
}

static bool physics_compute_vehicle_collision(physics_instance const *instance0, physics_instance const *instance1)
{
	bool hit = false;
	vehicle_datum *vehicle0 = vehicle_get(instance0->object_index);
	vehicle_datum *vehicle1 = vehicle_get(instance1->object_index);
	real composite_mass = square_root(instance0->physics->mass * instance1->physics->mass);
	real_vector3d total_force0, total_force1, total_torque0, total_torque1;
	short mass_point0_index;

	set_real_vector3d(&total_force0, 0.0f, 0.0f, 0.0f);
	set_real_vector3d(&total_force1, 0.0f, 0.0f, 0.0f);
	set_real_vector3d(&total_torque0, 0.0f, 0.0f, 0.0f);
	set_real_vector3d(&total_torque1, 0.0f, 0.0f, 0.0f);

	for (mass_point0_index = 0; mass_point0_index < instance0->physics->mass_points.count; mass_point0_index++)
	{
		mass_point_definition const *mass_point0 = TAG_BLOCK_GET_ELEMENT(&instance0->physics->mass_points, mass_point0_index, ::mass_point_definition);
		real_point3d center0;
		short mass_point1_index;

		matrix4x3_transform_point(&instance0->world_matrix, &mass_point0->position, &center0);
		for (mass_point1_index = 0; mass_point1_index < instance1->physics->mass_points.count; mass_point1_index++)
		{
			mass_point_definition const *mass_point1 = TAG_BLOCK_GET_ELEMENT(&instance1->physics->mass_points, mass_point1_index, ::mass_point_definition);
			real total_radius = mass_point0->radius + mass_point1->radius;
			real_point3d center1;
			real_vector3d axis;
			real distance;

			matrix4x3_transform_point(&instance1->world_matrix, &mass_point1->position, &center1);
			vector_from_points3d(&center0, &center1, &axis);
			distance = normalize3d(&axis);
			if (distance < total_radius && distance > 0.0f)
			{
				real overlap = (total_radius - distance) * 0.5f;
				real force = 2.0f * composite_mass * global_gravity / global_physics_collision_depth * overlap;
				real_vector3d force0, force1, radius0, radius1, torque0, torque1;
				real_point3d point;

				scale_vector3d(&axis, -force, &force0);
				scale_vector3d(&axis, force, &force1);
				point_from_line3d(&center0, &axis, mass_point0->radius - overlap, &point);
				vector_from_points3d(&vehicle0->object.position, &point, &radius0);
				vector_from_points3d(&vehicle1->object.position, &point, &radius1);
				cross_product3d(&radius0, &force0, &torque0);
				cross_product3d(&radius1, &force1, &torque1);
				add_vectors3d(&total_force0, &force0, &total_force0);
				add_vectors3d(&total_force1, &force1, &total_force1);
				add_vectors3d(&total_torque0, &torque0, &total_torque0);
				add_vectors3d(&total_torque1, &torque1, &total_torque1);
				hit = true;
			}
		}
	}

	if (hit)
	{
		add_vectors3d(&vehicle0->vehicle.collision_force, &total_force0, &vehicle0->vehicle.collision_force);
		add_vectors3d(&vehicle0->vehicle.collision_torque, &total_torque0, &vehicle0->vehicle.collision_torque);
		SET_FLAG(vehicle0->object.flags, _object_at_rest_bit, false);
		if (!(instance1->physics->radius > 0.0f))
		{
			add_vectors3d(&vehicle1->vehicle.collision_force, &total_force1, &vehicle1->vehicle.collision_force);
			add_vectors3d(&vehicle1->vehicle.collision_torque, &total_torque1, &vehicle1->vehicle.collision_torque);
			SET_FLAG(vehicle1->object.flags, _object_at_rest_bit, false);
		}
	}

	return hit;
}

static void rotate_vectors3d_by_angular_velocity(real_vector3d const *forward, real_vector3d const *up, real_vector3d const *angular_velocity, real_vector3d *rotated_forward, real_vector3d *rotated_up)
{
	real_vector3d axis = *angular_velocity;
	real angle = normalize3d(&axis);

	match_assert(THIS_FILE, 963, forward!=rotated_forward);
	match_assert(THIS_FILE, 964, up!=rotated_up);

	if (angle != 0.0f)
	{
		real_matrix4x3 rotation;

		matrix4x3_rotation_from_axis_and_angle(&rotation, &axis, sine(angle), cosine(angle));
		matrix4x3_transform_vector(&rotation, forward, rotated_forward);
		matrix4x3_transform_vector(&rotation, up, rotated_up);
		normalize3d(rotated_forward);
		point_from_line3d((real_point3d *)rotated_up, rotated_forward, -dot_product3d(rotated_up, rotated_forward), (real_point3d *)rotated_up);
		normalize3d(rotated_up);
	}
	else
	{
		*rotated_forward = *forward;
		*rotated_up = *up;
	}

	match_assert_valid_real_vector3d_axes2(THIS_FILE, 984, rotated_forward, rotated_up);
}

void physics_update_new(physics_instance const *instance, powered_mass_point_datum const *powered_mass_points, mass_point_datum const *mass_points, real_vector3d const *total_force, real_vector3d const *total_torque)
{
	vehicle_datum *object = vehicle_get(instance->object_index);
	real_vector3d linear_acceleration, linear_velocity, angular_acceleration, angular_velocity;
	real_vector3d forward, up;
	real_point3d position;

	match_assert(THIS_FILE, 1005, instance->physics->mass>0.0f);
	scale_vector3d(total_force, 1.0f / instance->physics->mass, &linear_acceleration);
	match_assert_valid_real_vector3d(THIS_FILE, 1009, &linear_acceleration);
	add_vectors3d(&object->object.translational_velocity, &linear_acceleration, &linear_velocity);
	match_assert_valid_real_vector3d(THIS_FILE, 1013, &linear_velocity);
	add_vectors3d((real_vector3d *)&object->object.position, &linear_velocity, (real_vector3d *)&position);

	{
		real_matrix3x3 rotation;
		real_matrix3x3 inertial_matrix_inverse;

		matrix3x3_from_forward_and_up(&rotation, &object->object.forward, &object->object.up);
		matrix3x3_multiply(&rotation, TAG_BLOCK_GET_ELEMENT(&instance->physics->inertial_matrix, _physics_inertial_matrix_inverse, real_matrix3x3), &inertial_matrix_inverse);
		matrix3x3_multiply(&inertial_matrix_inverse, matrix3x3_transpose(&rotation, &rotation), &inertial_matrix_inverse);
		matrix3x3_transform_vector(&inertial_matrix_inverse, total_torque, &angular_acceleration);
	}
	match_assert_valid_real_vector3d(THIS_FILE, 1027, &angular_acceleration);
	add_vectors3d(&object->object.angular_velocity, &angular_acceleration, &angular_velocity);
	match_assert_valid_real_vector3d(THIS_FILE, 1031, &angular_velocity);
	rotate_vectors3d_by_angular_velocity(&object->object.forward, &object->object.up, &angular_velocity, &forward, &up);
	object->object.translational_velocity = linear_velocity;
	object->object.angular_velocity = angular_velocity;

	if (debug_physics_disable_penetration_freeze)
	{
		object_set_position(instance->object_index, &position, &forward, &up);
	}
	else
	{
		short tries_left = 4;
		unsigned long stuck_mass_point_flags;

		while (tries_left-- > 0)
		{
			real_matrix4x3 world_matrix;
			real_point3d negative_center_of_mass;
			short mass_point_index;
			bool collision_valid = false;
			collision_result found_collision;
			real_vector3d found_collision_vector;

			stuck_mass_point_flags = 0;
			matrix4x3_from_point_and_vectors(&world_matrix, &position, &forward, &up);
			set_real_point3d(&negative_center_of_mass, -instance->physics->center_of_mass.x, -instance->physics->center_of_mass.y, -instance->physics->center_of_mass.z);
			matrix4x3_transform_point(&world_matrix, &negative_center_of_mass, &negative_center_of_mass);
			world_matrix.position = negative_center_of_mass;

			for (mass_point_index = 0; mass_point_index < instance->physics->mass_points.count; mass_point_index++)
			{
				mass_point_definition const *mass_point_definition = TAG_BLOCK_GET_ELEMENT(&instance->physics->mass_points, mass_point_index, ::mass_point_definition);
				mass_point_datum const *mass_point = &mass_points[mass_point_index];
				real_point3d new_position;
				real_vector3d vector;
				collision_result collision;

				matrix4x3_transform_point(&world_matrix, &mass_point_definition->position, &new_position);
				vector_from_points3d(&mass_point->position, &new_position, &vector);
				if (collision_test_vector(_collision_test_for_vehicles_flags | FLAG(_collision_test_front_facing_surfaces_bit), &mass_point->position, &vector, instance->object_index, &collision))
				{
					SET_FLAG(stuck_mass_point_flags, mass_point_index, true);
					if (!collision_valid || found_collision.t > collision.t)
					{
						collision_valid = true;
						found_collision_vector = vector;
						found_collision = collision;
					}
				}
			}

			if (collision_valid)
			{
				real const minimum_distance = 0.0078125f;
				real const default_t_adjustment = 0.03125f;
				real normal_distance = dot_product3d(&found_collision_vector, &found_collision.plane.n);
				real t_adjustment = normal_distance != 0.0f ? minimum_distance / fabs(normal_distance) : default_t_adjustment;
				real t = MAX(found_collision.t - t_adjustment, 0.0f);
				real normal_component = dot_product3d(&linear_velocity, &found_collision.plane.n);

				if (normal_component < 0.0f)
				{
					point_from_line3d((real_point3d *)&linear_velocity, &found_collision.plane.n, normal_component * (t - 1.0f), (real_point3d *)&linear_velocity);
					object->object.translational_velocity = linear_velocity;
					add_vectors3d((real_vector3d *)&object->object.position, &linear_velocity, (real_vector3d *)&position);
				}
				scale_vector3d(&angular_velocity, t, &angular_velocity);
				object->object.angular_velocity = angular_velocity;
				rotate_vectors3d_by_angular_velocity(&object->object.forward, &object->object.up, &angular_velocity, &forward, &up);
			}
			else
			{
				object_set_position(instance->object_index, &position, &forward, &up);
				break;
			}
		}

		object->vehicle.stuck_mass_point_flags = stuck_mass_point_flags;
	}

	{
		short mass_points_at_rest_count = 0;
		short mass_points_on_ground_count = 0;
		short mass_points_on_volatile_surface_count = 0;
		short mass_points_in_water_count = 0;
		short mass_point_index;

		for (mass_point_index = 0; mass_point_index < instance->physics->mass_points.count; mass_point_index++)
		{
			mass_point_datum const *mass_point = &mass_points[mass_point_index];

			mass_points_at_rest_count += TEST_FLAG(mass_point->flags, _point_at_rest_bit);
			mass_points_on_ground_count += TEST_FLAG(mass_point->flags, _point_on_ground_bit);
			mass_points_on_volatile_surface_count += TEST_FLAG(mass_point->flags, _point_on_volatile_surface_bit);
			mass_points_in_water_count += TEST_FLAG(mass_point->flags, _point_in_water_bit);
		}

		SET_FLAG(object->object.flags, _object_at_rest_bit, mass_points_at_rest_count == instance->physics->mass_points.count && mass_points_on_ground_count >= 3 && !mass_points_on_volatile_surface_count &&
			magnitude_squared3d(&linear_velocity) <= SECONDS_PER_TICK * SECONDS_PER_TICK &&
			magnitude_squared3d(&angular_velocity) <= (DEGREES_TO_RADIANS(90.0f) * SECONDS_PER_TICK) * (DEGREES_TO_RADIANS(90.0f) * SECONDS_PER_TICK) &&
			magnitude_squared3d(&linear_acceleration) <= (0.5f * SECONDS_PER_TICK * SECONDS_PER_TICK) * (0.5f * SECONDS_PER_TICK * SECONDS_PER_TICK) &&
			magnitude_squared3d(&angular_acceleration) <= (DEGREES_TO_RADIANS(90.0f) * SECONDS_PER_TICK * SECONDS_PER_TICK) * (DEGREES_TO_RADIANS(90.0f) * SECONDS_PER_TICK * SECONDS_PER_TICK));
		SET_FLAG(object->object.flags, _object_on_ground_bit, mass_points_on_ground_count > 0);
		SET_FLAG(object->object.flags, _object_on_media_bit, mass_points_in_water_count > 0);
		SET_FLAG(object->object.flags, _object_partially_under_media_bit, mass_points_in_water_count > 0);
		SET_FLAG(object->object.flags, _object_wholly_under_media_bit, mass_points_in_water_count == instance->physics->mass_points.count);
	}
}

static void physics_update_old(long object_index, powered_mass_point_datum *powered_mass_points, mass_point_datum *mass_points, real_vector3d const *magic_force, real_vector3d const *magic_torque)
{
	object_datum *object = object_get(object_index);
	object_definition *definition = object_definition_get(object->definition_index);
	s_model_definition *model_definition = model_definition_get(definition->object.model.index);
	physics_definition *physics = physics_definition_get(model_definition->physics.index);
	real gravity = global_gravity * physics->gravity_scale;
	short mass_points_at_rest_count = 0;
	short mass_points_on_ground_count = 0;
	short mass_points_on_volatile_surface_count = 0;
	short mass_points_in_water_count = 0;
	real_matrix4x3 world_matrix;
	real_vector3d total_force, total_torque, translational_acceleration, angular_acceleration;

	matrix4x3_from_point_and_vectors(&world_matrix, &object->object.position, &object->object.forward, &object->object.up);
	set_real_vector3d(&total_force, 0.0f, 0.0f, -physics->mass * gravity);
	set_real_vector3d(&total_torque, 0.0f, 0.0f, 0.0f);
	set_real_vector3d(&translational_acceleration, 0.0f, 0.0f, 0.0f);
	set_real_vector3d(&angular_acceleration, 0.0f, 0.0f, 0.0f);
	if (powered_mass_points)
	{
		short powered_mass_point_index;

		for (powered_mass_point_index = 0; powered_mass_point_index < physics->powered_mass_points.count; powered_mass_point_index++)
		{
			powered_mass_point_datum *powered_mass_point = &powered_mass_points[powered_mass_point_index];

			matrix4x3_rotation_from_quaternion(&powered_mass_point->rotation_matrix, &powered_mass_point->rotation);
		}
	}
	csmemset(mass_points, 0, sizeof(mass_point_datum) * physics->mass_points.count);
	if (magic_force)
	{
		match_assert_valid_real_vector3d(THIS_FILE, 1278, magic_force);
		add_vectors3d(&total_force, magic_force, &total_force);
	}
	if (magic_torque)
	{
		match_assert_valid_real_vector3d(THIS_FILE, 1284, magic_torque);
		add_vectors3d(&total_torque, magic_torque, &total_torque);
	}

	for (short mass_point_index = 0; mass_point_index < physics->mass_points.count; mass_point_index++)
	{
		mass_point_definition const *mass_point_definition = TAG_BLOCK_GET_ELEMENT(&physics->mass_points, mass_point_index, ::mass_point_definition);
		mass_point_datum *mass_point = &mass_points[mass_point_index];
		powered_mass_point_definition const *powered_mass_point_definition = mass_point_definition->powered_mass_point_index != NONE && powered_mass_points ? TAG_BLOCK_GET_ELEMENT(&physics->powered_mass_points, mass_point_definition->powered_mass_point_index, ::powered_mass_point_definition) : NULL;
		powered_mass_point_datum const *powered_mass_point = powered_mass_point_definition ? &powered_mass_points[mass_point_definition->powered_mass_point_index] : NULL;
		real_point3d offset_from_center_of_mass;

		mass_point->flags = 0;
		vector_from_points3d(&physics->center_of_mass, &mass_point_definition->position, (real_vector3d *)&offset_from_center_of_mass);
		matrix4x3_transform_point(&world_matrix, &offset_from_center_of_mass, &mass_point->position);
		if (powered_mass_point)
		{
			real_matrix4x3 powered_world_matrix;

			matrix4x3_multiply(&world_matrix, &powered_mass_point->rotation_matrix, &powered_world_matrix);
			matrix4x3_transform_normal(&powered_world_matrix, &mass_point_definition->forward, &mass_point->forward);
			matrix4x3_transform_normal(&powered_world_matrix, &mass_point_definition->up, &mass_point->up);
		}
		else
		{
			matrix4x3_transform_normal(&world_matrix, &mass_point_definition->forward, &mass_point->forward);
			matrix4x3_transform_normal(&world_matrix, &mass_point_definition->up, &mass_point->up);
		}
		scenario_location_from_point(&mass_point->location, &mass_point->position);
		vector_from_points3d(&object->object.position, &mass_point->position, &mass_point->radius);
		cross_product3d(&object->object.angular_velocity, &mass_point->radius, &mass_point->velocity);
		add_vectors3d(&mass_point->velocity, &object->object.translational_velocity, &mass_point->velocity);
		compute_ground_plane(object_index, mass_point, mass_point_definition);
		mass_point->water_depth = scenario_location_water_depth(&mass_point->location, &mass_point->position);

		if (mass_point->ground_depth > 0.0f && physics->ground_depth > 0.0f)
		{
			real normal_speed = dot_product3d(&mass_point->velocity, &mass_point->ground_plane.n);
			real ground_friction_magnitude;

			mass_point->normal_force_magnitude = (global_gravity * mass_point->ground_depth / physics->ground_depth - normal_speed * physics->ground_damp_fraction) * physics->mass;
			scale_vector3d(&mass_point->ground_plane.n, mass_point->normal_force_magnitude, &mass_point->normal_force);
			ground_friction_magnitude = -physics->ground_friction * mass_point_definition->mass;
			point_from_line3d((real_point3d *)&mass_point->velocity, &mass_point->ground_plane.n, -normal_speed, (real_point3d *)&mass_point->velocity_relative_to_ground);
			scale_vector3d(&mass_point->velocity_relative_to_ground, ground_friction_magnitude, &mass_point->ground_friction.friction);

			if (powered_mass_point_definition && TEST_FLAG(powered_mass_point_definition->flags, _powered_mass_point_ground_friction_bit) && powered_mass_point->ground_friction_velocity != 0.0f)
			{
				real ground_normal_fraction = pin_fraction(mass_point->ground_plane.n.k, physics->ground_normal_k0, physics->ground_normal_k1);
				real up_projection = dot_product3d(&mass_point->up, &mass_point->ground_plane.n);
				real pinned_up_fraction = PIN(up_projection, 0.0f, 1.0f);
				real powered_friction_scale = ground_normal_fraction * ground_normal_fraction * pinned_up_fraction * pinned_up_fraction * ground_friction_magnitude;
				real_vector3d desired_velocity, velocity_parallel;
				real desired_normal_component;

				scale_vector3d(&mass_point->forward, -powered_mass_point->ground_friction_velocity, &desired_velocity);
				desired_normal_component = dot_product3d(&desired_velocity, &mass_point->ground_plane.n);
				point_from_line3d((real_point3d *)&desired_velocity, &mass_point->ground_plane.n, -desired_normal_component, (real_point3d *)&velocity_parallel);
				add_vectors3d(&mass_point->velocity_relative_to_ground, &velocity_parallel, &mass_point->velocity_relative_to_ground);
				point_from_line3d((real_point3d *)&mass_point->ground_friction.friction, &velocity_parallel, powered_friction_scale, (real_point3d *)&mass_point->ground_friction.friction);
			}
			friction_evaluate(mass_point_definition->friction_type, mass_point_definition->friction_parallel_scale, mass_point_definition->friction_perpendicular_scale, &mass_point->ground_friction, &mass_point->forward, &mass_point->up);
		}

		if (mass_point->water_depth > 0.0f)
		{
			real water_fraction = mass_point->water_depth < physics->water_depth ? mass_point->water_depth / physics->water_depth : 1.0f;

			if (mass_point_definition->density > 0.0f && physics->water_depth > 0.0f)
			{
				mass_point->water_pressure_magnitude = water_fraction * physics->water_density / mass_point_definition->density * mass_point_definition->mass * gravity;
				set_real_vector3d(&mass_point->water_pressure, 0.0f, 0.0f, mass_point->water_pressure_magnitude);
			}
			if (powered_mass_point_definition && TEST_FLAG(powered_mass_point_definition->flags, _powered_mass_point_water_friction_bit) && powered_mass_point->water_friction_velocity != 0.0f)
			{
				real_vector3d velocity;

				point_from_line3d((real_point3d *)&mass_point->velocity, &mass_point->forward, -powered_mass_point->water_friction_velocity, (real_point3d *)&velocity);
				scale_vector3d(&velocity, -physics->water_friction * mass_point_definition->mass, &mass_point->water_friction.friction);
			}
			else
			{
				scale_vector3d(&mass_point->velocity, -physics->water_friction * mass_point_definition->mass, &mass_point->water_friction.friction);
			}
			friction_evaluate(mass_point_definition->friction_type, mass_point_definition->friction_parallel_scale, mass_point_definition->friction_perpendicular_scale, &mass_point->water_friction, &mass_point->forward, &mass_point->up);

			if (powered_mass_point_definition && TEST_FLAG(powered_mass_point_definition->flags, _powered_mass_point_water_lift_bit) && powered_mass_point->water_lift_ratio != 0.0f)
			{
				real speed = fabs(dot_product3d(&mass_point->velocity, &mass_point->forward));
				real lift = water_fraction * powered_mass_point->water_lift_ratio * physics->mass * speed;

				point_from_line3d((real_point3d *)&mass_point->powered_force, &mass_point->up, lift, (real_point3d *)&mass_point->powered_force);
			}
		}

		if (powered_mass_point_definition && TEST_FLAG(powered_mass_point_definition->flags, _powered_mass_point_air_friction_bit) && powered_mass_point->air_friction_velocity != 0.0f)
		{
			real_vector3d velocity;

			point_from_line3d((real_point3d *)&mass_point->velocity, &mass_point->forward, -powered_mass_point->air_friction_velocity, (real_point3d *)&velocity);
			scale_vector3d(&velocity, -physics->air_friction * mass_point_definition->mass, &mass_point->air_friction.friction);
		}
		else
		{
			scale_vector3d(&mass_point->velocity, -physics->air_friction * mass_point_definition->mass, &mass_point->air_friction.friction);
		}
		friction_evaluate(mass_point_definition->friction_type, mass_point_definition->friction_parallel_scale, mass_point_definition->friction_perpendicular_scale, &mass_point->air_friction, &mass_point->forward, &mass_point->up);
		if (powered_mass_point_definition && TEST_FLAG(powered_mass_point_definition->flags, _powered_mass_point_air_lift_bit) && powered_mass_point->air_lift_ratio != 0.0f)
		{
			real speed = fabs(dot_product3d(&mass_point->velocity, &mass_point->forward));
			real lift = powered_mass_point->air_lift_ratio * physics->mass * speed;

			point_from_line3d((real_point3d *)&mass_point->powered_force, &mass_point->up, lift, (real_point3d *)&mass_point->powered_force);
		}

		SET_FLAG(mass_point->flags, _point_at_rest_bit, dot_product3d(&mass_point->velocity, &mass_point->velocity) < SECONDS_PER_TICK * SECONDS_PER_TICK);
		SET_FLAG(mass_point->flags, _point_on_ground_bit, mass_point->ground_depth > 0.0f);
		SET_FLAG(mass_point->flags, _point_in_water_bit, mass_point->water_depth > 0.0f);
		mass_points_at_rest_count += TEST_FLAG(mass_point->flags, _point_at_rest_bit);
		mass_points_on_ground_count += TEST_FLAG(mass_point->flags, _point_on_ground_bit);
		mass_points_on_volatile_surface_count += TEST_FLAG(mass_point->flags, _point_on_volatile_surface_bit);
		mass_points_in_water_count += TEST_FLAG(mass_point->flags, _point_in_water_bit);
		if (powered_mass_point_definition)
		{
			if (TEST_FLAG(powered_mass_point_definition->flags, _powered_mass_point_thrust_bit))
			{
				real thrust = powered_mass_point->thrust_fraction * physics->mass;

				point_from_line3d((real_point3d *)&mass_point->powered_force, &mass_point->forward, thrust, (real_point3d *)&mass_point->powered_force);
			}
			if (TEST_FLAG(powered_mass_point_definition->flags, _powered_mass_point_antigrav_bit))
			{
				real_point3d point = mass_point->position;
				real_vector3d vector;
				collision_result collision;

				scale_vector3d(global_down3d, mass_point_definition->radius + powered_mass_point_definition->antigrav_height, &vector);
				if (collision_test_vector(_collision_test_for_vehicles_flags, &point, &vector, object_index, &collision))
				{
					real ground_distance = (mass_point_definition->radius + powered_mass_point_definition->antigrav_height) * collision.t - mass_point_definition->radius;
					real orientation_fraction = pin_fraction(mass_point->up.k, powered_mass_point_definition->antigrav_normal_k0, powered_mass_point_definition->antigrav_normal_k1);
					real height_fraction = ground_distance > 0.0f ? 1.0f - ground_distance / powered_mass_point_definition->antigrav_height : 1.0f;
					real normal_component = dot_product3d(&mass_point->velocity, &collision.plane.n);
					real magnitude = powered_mass_point->antigrav_fraction * powered_mass_point_definition->antigrav_strength * orientation_fraction * physics->mass * (global_gravity * height_fraction * height_fraction - powered_mass_point_definition->antigrav_damp_fraction * normal_component);

					point_from_line3d((real_point3d *)&mass_point->powered_force, &collision.plane.n, magnitude, (real_point3d *)&mass_point->powered_force);
				}
			}
		}

		add_vectors3d(&mass_point->force, &mass_point->normal_force, &mass_point->force);
		add_vectors3d(&mass_point->force, &mass_point->ground_friction.friction, &mass_point->force);
		add_vectors3d(&mass_point->force, &mass_point->water_pressure, &mass_point->force);
		add_vectors3d(&mass_point->force, &mass_point->water_friction.friction, &mass_point->force);
		add_vectors3d(&mass_point->force, &mass_point->air_friction.friction, &mass_point->force);
		add_vectors3d(&mass_point->force, &mass_point->powered_force, &mass_point->force);
		cross_product3d(&mass_point->radius, &mass_point->force, &mass_point->torque);
		add_vectors3d(&total_force, &mass_point->force, &total_force);
		add_vectors3d(&total_torque, &mass_point->torque, &total_torque);
	}

	if (physics->mass != 0.0f)
	{
		scale_vector3d(&total_force, 1.0f / physics->mass, &translational_acceleration);
	}
	{
		real_vector3d torque_axle = total_torque;

		if (normalize3d(&torque_axle) != 0.0f)
		{
			real moment = 0.0f;

			for (short mass_point_index = 0; mass_point_index < physics->mass_points.count; mass_point_index++)
			{
				mass_point_definition const *mass_point_definition = TAG_BLOCK_GET_ELEMENT(&physics->mass_points, mass_point_index, ::mass_point_definition);
				mass_point_datum *mass_point = &mass_points[mass_point_index];
				real_vector3d perpendicular;

				point_from_line3d((real_point3d *)&mass_point->radius, &torque_axle, -dot_product3d(&mass_point->radius, &torque_axle), (real_point3d *)&perpendicular);
				moment += physics->moment * mass_point_definition->mass * (0.4f * mass_point_definition->radius * mass_point_definition->radius + magnitude_squared3d(&perpendicular));
			}
			if (moment != 0.0f)
			{
				scale_vector3d(&total_torque, 1.0f / moment, &angular_acceleration);
			}
		}
	}

	match_assert_valid_real_vector3d(THIS_FILE, 1551, &translational_acceleration);
	add_vectors3d(&object->object.translational_velocity, &translational_acceleration, &object->object.translational_velocity);
	match_assert_valid_real_vector3d(THIS_FILE, 1555, &angular_acceleration);
	add_vectors3d(&object->object.angular_velocity, &angular_acceleration, &object->object.angular_velocity);
	{
		real_point3d new_position;
		location new_location;

		add_vectors3d((real_vector3d *)&object->object.position, &object->object.translational_velocity, (real_vector3d *)&new_position);
		scenario_location_from_line(&new_location, &object->object.location, &object->object.position, &new_position);
		object_translate(object_index, &new_position, &new_location);
	}
	{
		real_vector3d axis = object->object.angular_velocity;
		real angle = normalize3d(&axis);

		if (angle != 0.0f)
		{
			real sine_angle = sine(angle);
			real cosine_angle = cosine(angle);

			rotate_vector_about_axis(&object->object.forward, &axis, sine_angle, cosine_angle);
			rotate_vector_about_axis(&object->object.up, &axis, sine_angle, cosine_angle);
			normalize3d(&object->object.forward);
			point_from_line3d((real_point3d *)&object->object.up, &object->object.forward, -dot_product3d(&object->object.up, &object->object.forward), (real_point3d *)&object->object.up);
			normalize3d(&object->object.up);
		}
	}

	{
		real const translational_velocity_threshold_squared = SECONDS_PER_TICK * SECONDS_PER_TICK;
		real const angular_velocity_threshold = (DEGREES_TO_RADIANS(90.0f) * SECONDS_PER_TICK) * (DEGREES_TO_RADIANS(90.0f) * SECONDS_PER_TICK);
		real const translational_acceleration_threshold = (0.5f * SECONDS_PER_TICK * SECONDS_PER_TICK) * (0.5f * SECONDS_PER_TICK * SECONDS_PER_TICK);
		real const angular_acceleration_squared_threshold = (DEGREES_TO_RADIANS(90.0f) * SECONDS_PER_TICK * SECONDS_PER_TICK) * (DEGREES_TO_RADIANS(90.0f) * SECONDS_PER_TICK * SECONDS_PER_TICK);
		real translational_velocity_squared = magnitude_squared3d(&object->object.translational_velocity);
		real angular_velocity_squared = magnitude_squared3d(&object->object.angular_velocity);
		real translational_acceleration_squared = magnitude_squared3d(&translational_acceleration);
		real angular_acceleration_squared = magnitude_squared3d(&angular_acceleration);

		SET_FLAG(object->object.flags, _object_at_rest_bit, mass_points_at_rest_count == physics->mass_points.count && mass_points_on_ground_count >= 3 && !mass_points_on_volatile_surface_count &&
			translational_velocity_squared <= translational_velocity_threshold_squared && angular_velocity_squared <= angular_velocity_threshold &&
			translational_acceleration_squared <= translational_acceleration_threshold && angular_acceleration_squared <= angular_acceleration_squared_threshold);
	}
	SET_FLAG(object->object.flags, _object_on_ground_bit, mass_points_on_ground_count > 0);
	SET_FLAG(object->object.flags, _object_on_media_bit, mass_points_in_water_count > 0);
	SET_FLAG(object->object.flags, _object_partially_under_media_bit, mass_points_in_water_count > 0);
	SET_FLAG(object->object.flags, _object_wholly_under_media_bit, mass_points_in_water_count == physics->mass_points.count);
	match_assert_valid_real_vector3d_axes2(THIS_FILE, 1607, &object->object.forward, &object->object.up);
}

void render_debug_physics(physics_instance const *instance)
{
	object_datum *object = object_get(instance->object_index);
	object_definition *definition = object_definition_get(object->definition_index);
	real_point3d center_of_mass;
	short mass_point_index;

	matrix4x3_transform_point(&instance->world_matrix, &instance->physics->center_of_mass, &center_of_mass);
	OLD_render_debug_vectors(true, &center_of_mass, &instance->world_matrix.forward, &instance->world_matrix.up, definition->object.bounding_radius);

	for (mass_point_index = 0; mass_point_index < instance->physics->mass_points.count; mass_point_index++)
	{
		mass_point_definition const *mass_point = TAG_BLOCK_GET_ELEMENT(&instance->physics->mass_points, mass_point_index, ::mass_point_definition);
		real_point3d position;
		real_vector3d forward, up;

		matrix4x3_transform_point(&instance->world_matrix, &mass_point->position, &position);
		matrix4x3_transform_normal(&instance->world_matrix, &mass_point->forward, &forward);
		matrix4x3_transform_normal(&instance->world_matrix, &mass_point->up, &up);
		OLD_render_debug_sphere(true, &position, mass_point->radius, global_real_argb_white);
		OLD_render_debug_vectors(true, &position, &forward, &up, 0.5f * mass_point->radius);
	}
}
