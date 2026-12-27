/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "game/game_time.h"
#include "game/materials.h"
#include "math/color_math.h"
#include "math/periodic_functions.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/models.h"
#include "models/render_models.h"
#include "objects/objects.h"
#include "physics/collisions.h"
#include "physics/havok_component.h"
#include "physics/havok_utilities.h"
#include "physics/havok_vehicle_physics.h"
#include "physics/havok_vehicle_physics_definitions.h"
#include "physics/impacts.h"
#include "physics/physics_constants.h"
#include "physics/physics_model_definitions.h"
#include "render/render_debug.h"
#include "render/render_objects.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "..\\physics\\havok_vehicle_physics.cpp"

/* ---------- prototypes */

static bool havok_vehicle_physics_compute(s_havok_vehicle_physics_instance *instance, real_vector3d *total_force, real_vector3d *total_torque);
static long havok_vehicle_physics_update_contact_description(s_havok_vehicle_physics_instance *instance, c_impact::s_contact_description const *contact_description, real_vector3d const *effect_direction, real grinding_magnitude, bool breaking);
static void havok_vehicle_physics_remove_impacts_for_friction_point_index(s_havok_vehicle_physics_instance const *instance, long friction_point_index, bool sound_only_impacts);
static void compute_ground_plane(s_havok_vehicle_physics_instance *instance, s_havok_sphere_test *sphere, long friction_point_index);
static real pin_fraction(real value, real value0, real value1);

/* ---------- globals */

static real const k_magic_linear_stop_acceleration_limit = 270.0f;
static real const k_magic_angular_stop_acceleration_limit = 18.0f;
static real const k_seconds_per_tick = 1.0f / 30.0f; /* 2004 called game_tick_length(); the name is a guess */

/* ---------- code */

void havok_vehicle_physics_update(long vehicle_index, s_havok_vehicle_physics_instance *instance, real stopping_force_fraction, real_vector3d const *magic_force, real_vector3d const *magic_torque)
{
	real dt = game_tick_length();
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	c_havok_component *havok_component = havok_component_get(vehicle->object.havok_component_index);
	real_vector3d total_force;
	real_vector3d total_torque;

	if (!havok_vehicle_physics_compute(instance, &total_force, &total_torque))
	{
		stopping_force_fraction = 0.0f;
	}

	if (magic_force != NULL)
	{
		match_assert_valid_real_vector3d(THIS_FILE, 71, magic_force);
		add_vectors3d(&total_force, magic_force, &total_force);
	}

	if (magic_torque != NULL)
	{
		match_assert_valid_real_vector3d(THIS_FILE, 77, magic_torque);
		add_vectors3d(&total_torque, magic_torque, &total_torque);
	}

	{
		real_vector3d linear_acceleration;
		real_vector3d linear_velocity;
		real_vector3d angular_acceleration;
		real_vector3d angular_velocity;

		object_get_velocities(vehicle_index, &linear_velocity, &angular_velocity);

		match_assert(THIS_FILE, 92, instance->mass>0.0f);

		scale_vector3d(&total_force, 1.0f / instance->mass, &linear_acceleration);

		{
			real_matrix3x3 rotation;
			real_matrix3x3 inertial_matrix_inverse;

			havok_component->get_rigid_body_inverse_inertia_tensor(0, &inertial_matrix_inverse);
			rotation = instance->world_matrix.matrix3x3;
			matrix3x3_multiply(&rotation, &inertial_matrix_inverse, &inertial_matrix_inverse);
			matrix3x3_multiply(&inertial_matrix_inverse, matrix3x3_transpose(&rotation, &rotation), &inertial_matrix_inverse);
			matrix3x3_transform_vector(&inertial_matrix_inverse, &total_torque, &angular_acceleration);
		}

		match_assert_valid_real_vector3d(THIS_FILE, 109, &linear_acceleration);
		point_from_line3d((real_point3d *)&linear_velocity, &linear_acceleration, dt, (real_point3d *)&linear_velocity);

		match_assert_valid_real_vector3d(THIS_FILE, 113, &angular_acceleration);
		point_from_line3d((real_point3d *)&angular_velocity, &angular_acceleration, dt, (real_point3d *)&angular_velocity);

		if (stopping_force_fraction > 0.0f)
		{
			real_vector3d magic_linear_stop_acceleration;
			real_vector3d magic_angular_stop_acceleration;

			scale_vector3d(&linear_velocity, -stopping_force_fraction / dt, &magic_linear_stop_acceleration);
			magic_linear_stop_acceleration.k = 0.0f;
			limit3d(&magic_linear_stop_acceleration, k_magic_linear_stop_acceleration_limit);

			scale_vector3d(&angular_velocity, -stopping_force_fraction / dt, &magic_angular_stop_acceleration);
			limit3d(&magic_angular_stop_acceleration, k_magic_angular_stop_acceleration_limit);

			point_from_line3d((real_point3d *)&linear_velocity, &magic_linear_stop_acceleration, dt, (real_point3d *)&linear_velocity);
			point_from_line3d((real_point3d *)&angular_velocity, &magic_angular_stop_acceleration, dt, (real_point3d *)&angular_velocity);
		}

		object_set_velocities(vehicle_index, &linear_velocity, &angular_velocity);
	}

	vehicle->vehicle.slipping_wheels_bit_vector = 0;

	for (long friction_point_index = 0; friction_point_index < instance->physics->friction_points.count && friction_point_index < 0x10000; friction_point_index++)
	{
		s_friction_vehicle_physics_point_datum const *friction_point = &instance->friction_points[friction_point_index];

		SET_BIT(vehicle->vehicle.slipping_wheels_bit_vector, friction_point_index, friction_point->sliding || !friction_point->on_ground);
	}
}

bool havok_vehicle_physics_instance_new(s_havok_vehicle_physics_instance *instance, long vehicle_index)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	match_assert(THIS_FILE, 158, vehicle);
	vehicle_definition const *vehicle_definition = (::vehicle_definition const *)tag_get(VEHICLE_DEFINITION_TAG, vehicle->definition_index);
	match_assert(THIS_FILE, 160, vehicle_definition);
	s_havok_vehicle_physics_definition const *physics = &vehicle_definition->vehicle.physics;
	bool result = false;

	match_assert(THIS_FILE, 164, instance!=NULL);

	if (vehicle->object.havok_component_index != NONE)
	{
		match_assert(THIS_FILE, 168, physics);

		c_havok_component *havok_component = havok_component_get(vehicle->object.havok_component_index);
		long const rigid_body_index = 0;

		if (!TEST_BIT(physics->flags, _havok_vehicle_physics_definition_invalid_bit) && havok_component->get_rigid_body_count() > 0)
		{
			real_vector3d translational_velocity;
			real_rectangle3d aabb;

			object_get_velocities(vehicle_index, &translational_velocity, NULL);
			havok_component->get_rigid_body_inertia_tensor(rigid_body_index, &instance->inertia_tensor);
			havok_component->get_rigid_body_world_center_of_mass(rigid_body_index, &instance->world_center_of_mass);

			instance->vehicle_index = vehicle_index;
			instance->physics = physics;
			instance->mass = havok_component->get_rigid_body_mass(rigid_body_index);
			instance->wheel_total_frictional_torque = 0.0f;

			object_get_world_matrix(vehicle_index, &instance->world_matrix);
			matrix4x3_inverse_transform_vector(&instance->world_matrix, &translational_velocity, &instance->local_velocity_direction);
			normalize3d(&instance->local_velocity_direction);

			instance->steering = 0.0f;
			instance->throttle = vehicle->unit.throttle;

			csmemset(instance->anti_gravity_points, 0, sizeof(s_anti_gravity_vehicle_physics_point_datum) * physics->anti_gravity_points.count);
			csmemset(instance->friction_points, 0, sizeof(s_friction_vehicle_physics_point_datum) * physics->friction_points.count);

			{
				object_region_information *region_information;
				long region_count;

				object_get_region_information(vehicle_index, &region_count, NULL, NULL, &region_information);

				match_assert(THIS_FILE, 205, IN_RANGE(physics->friction_points.count, 0, k_maximum_anti_gravity_points_per_vehicle_physics_definition));

				for (long anti_gravity_point_index = 0; anti_gravity_point_index < physics->anti_gravity_points.count; anti_gravity_point_index++)
				{
					s_anti_gravity_point_definition const *anti_gravity_point_definition = TAG_BLOCK_GET_ELEMENT(&physics->anti_gravity_points, anti_gravity_point_index, s_anti_gravity_point_definition const);
					object_marker marker;
					short count = NONE;

					count = object_get_markers_by_string_id(vehicle_index, anti_gravity_point_definition->marker_name, &marker, 1);

					match_vassert(THIS_FILE, 216, count == 1, "if count were anything but one _havok_vehicle_physics_definition_invalid_bit would be true");

					instance->anti_gravity_points[anti_gravity_point_index].rotation_matrix = instance->world_matrix;
					instance->anti_gravity_points[anti_gravity_point_index].position = marker.matrix.position;
					instance->anti_gravity_points[anti_gravity_point_index].local_offset = marker.node_matrix.position;
					instance->anti_gravity_points[anti_gravity_point_index].valid = marker.node_index == 0;
				}

				match_assert(THIS_FILE, 224, IN_RANGE(physics->friction_points.count, 0, k_maximum_friction_points_per_vehicle_physics_definition));

				for (long friction_point_index = 0; friction_point_index < physics->friction_points.count; friction_point_index++)
				{
					s_friction_point_definition const *friction_point_definition = TAG_BLOCK_GET_ELEMENT(&physics->friction_points, friction_point_index, s_friction_point_definition const);
					object_marker marker;
					short count = object_get_markers_by_string_id(vehicle_index, friction_point_definition->marker_name, &marker, 1);

					count = object_get_markers_by_string_id(vehicle_index, friction_point_definition->marker_name, &marker, 1);

					match_vassert(THIS_FILE, 234, count == 1, "if count were anything but one _havok_vehicle_physics_definition_invalid_bit would be true");

					instance->friction_points[friction_point_index].rotation_matrix = instance->world_matrix;
					instance->friction_points[friction_point_index].position = marker.matrix.position;
					instance->friction_points[friction_point_index].emergency_braking = friction_point_definition->flags.test(_friction_point_attached_to_e_brake_bit) && vehicle->vehicle.flags.test(_vehicle_control_e_brake_bit);

					if (friction_point_definition->flags.test(_friction_point_can_be_destroyed_bit) && friction_point_definition->destroyed_runtime_region_index != NONE)
					{
						match_assert(THIS_FILE, 243, IN_RANGE(friction_point_definition->destroyed_runtime_region_index, 0, region_count-1));

						if (region_information[friction_point_definition->destroyed_runtime_region_index].region_state >= friction_point_definition->model_state_friction_point_destroyed)
						{
							instance->friction_points[friction_point_index].disabled = true;
						}
					}
				}
			}

			havok_component->move_simple_shape_phantom(&instance->world_matrix);

			if (havok_vehicle_physics_get_phantom_aabb(physics, &aabb))
			{
				havok_component->move_aabb_phantom(&instance->world_matrix, &aabb);
			}

			result = true;

			match_assert(THIS_FILE, 263, result == true);
		}
	}

	return result;
}

static bool havok_vehicle_physics_compute(s_havok_vehicle_physics_instance *instance, real_vector3d *total_force, real_vector3d *total_torque)
{
	object_datum *object = object_get(instance->vehicle_index);
	c_havok_component *havok_component = havok_component_get(object->object.havok_component_index);
	s_havok_vehicle_physics_definition const *physics = instance->physics;
	real_vector3d translational_velocity;
	real_vector3d angular_velocity;

	object_get_velocities(instance->vehicle_index, &translational_velocity, &angular_velocity);

	*total_force = *global_zero_vector3d;
	*total_torque = *global_zero_vector3d;

	for (long anti_gravity_point_index = 0; anti_gravity_point_index < physics->anti_gravity_points.count; anti_gravity_point_index++)
	{
		s_anti_gravity_vehicle_physics_point_datum *anti_gravity_point = &instance->anti_gravity_points[anti_gravity_point_index];
		s_anti_gravity_point_definition const *anti_gravity_point_definition = TAG_BLOCK_GET_ELEMENT(&physics->anti_gravity_points, anti_gravity_point_index, s_anti_gravity_point_definition const);

		vector_from_points3d(&instance->world_center_of_mass, &anti_gravity_point->position, &anti_gravity_point->radius);
		cross_product3d(&angular_velocity, &anti_gravity_point->radius, &anti_gravity_point->velocity);
		add_vectors3d(&anti_gravity_point->velocity, &translational_velocity, &anti_gravity_point->velocity);

		{
			s_havok_ray_test ray_test;
			real anti_gravity_radius = anti_gravity_point_definition->radius;
			real anti_gravity_height = anti_gravity_point_definition->antigrav_height;
			real const point_offset = anti_gravity_point->local_offset.y;
			real const steering_scale = PIN((physics->steering_bank_reaction_scale * instance->steering) / _pi, -1.0f, 1.0f) * (instance->throttle.i >= 0.0f ? -1.0f : 1.0f);
			real const strafe_bank_scale = -instance->throttle.j * point_offset;
			real const steering_bank_scale = SGN(steering_scale) * SQR(steering_scale) * point_offset;
			bool const use_strafe_bank = ABS(strafe_bank_scale) > ABS(steering_bank_scale);
			real const min_bank_scale = 0.1f;
			real bank_scale = use_strafe_bank ? strafe_bank_scale : steering_bank_scale;

			bank_scale = bank_scale > 0.0f ? PIN(bank_scale - min_bank_scale, 0.0f, 1.0f) : PIN(bank_scale + min_bank_scale, -1.0f, 0.0f);
			anti_gravity_radius *= 1.0f + bank_scale * physics->anti_gravity_bank_lift;
			anti_gravity_height *= 1.0f + bank_scale * physics->anti_gravity_bank_lift;

			scale_vector3d(global_down3d, anti_gravity_radius + anti_gravity_height, &ray_test.vector);
			ray_test.start_point = anti_gravity_point->position;

			if (anti_gravity_point->valid && havok_ray_cast_in_aabb_phantom(object->object.havok_component_index, &ray_test))
			{
				real fake_height = (anti_gravity_radius + anti_gravity_height) * ray_test.t - anti_gravity_radius;
				real normal_fraction = pin_fraction(anti_gravity_point->rotation_matrix.up.k, anti_gravity_point_definition->antigrav_normal_k0, anti_gravity_point_definition->antigrav_normal_k1);
				real height_factor = fake_height > 0.0f ? 1.0f - (fake_height / anti_gravity_height) : 1.0f;
				real velocity_dot_normal = dot_product3d(&anti_gravity_point->velocity, &ray_test.collision_normal);
				real antigrav = anti_gravity_point->antigrav_fraction * anti_gravity_point_definition->antigrav_strength * normal_fraction * instance->mass * (global_gravity_get() * height_factor * height_factor - anti_gravity_point_definition->antigrav_damp_fraction * velocity_dot_normal);

				if (anti_gravity_point->antigrav_error > 0.0f)
				{
					real const k_min_periodic_value = 0.45f;
					real anti_gravity_point_index_scale = (real)((anti_gravity_point_index + 1) / physics->anti_gravity_points.count) * (1.0f - 0.9f) + 0.9f;
					real noise_input = (real)anti_gravity_point_index * 42.0f + anti_gravity_point_index_scale * 0.3f * (real)game_time_get() * game_tick_length();
					real error_input = (k_min_periodic_value + (1.0f - k_min_periodic_value) * periodic_function_evaluate(_periodic_function_noise, noise_input)) * anti_gravity_point->antigrav_error;

					antigrav = antigrav * (1.0f - error_input);
				}

				point_from_line3d((real_point3d *)&anti_gravity_point->powered_force, &ray_test.collision_normal, antigrav, (real_point3d *)&anti_gravity_point->powered_force);

				anti_gravity_point->anti_gravitating = true;
				anti_gravity_point->antigrav_height_fraction = height_factor;
			}
		}

		add_vectors3d(&anti_gravity_point->force, &anti_gravity_point->powered_force, &anti_gravity_point->force);
		cross_product3d(&anti_gravity_point->radius, &anti_gravity_point->force, &anti_gravity_point->torque);
		add_vectors3d(total_force, &anti_gravity_point->force, total_force);
		add_vectors3d(total_torque, &anti_gravity_point->torque, total_torque);
	}

	long friction_points_with_traction = 0;
	long enabled_friction_points_count = 0;
	long sound_impact_indexes[32];
	long sound_impact_indexes_count = 0;
	bool has_moving_surface = false;
	s_havok_sphere_test spheres[k_maximum_friction_points_per_vehicle_physics_definition];

	match_assert(THIS_FILE, 359, physics->friction_points.count<=k_maximum_friction_points_per_vehicle_physics_definition);

	if (0 < physics->friction_points.count)
	{
		havok_calculate_features_in_simple_shape_phantom(object->object.havok_component_index, physics->ground_maximum_slope1, spheres, physics->friction_points.count);
	}

	for (long friction_point_index = 0; friction_point_index < physics->friction_points.count; friction_point_index++)
	{
		s_friction_vehicle_physics_point_datum *friction_point = &instance->friction_points[friction_point_index];

		if (!friction_point->disabled)
		{
			s_friction_point_definition const *friction_point_definition = TAG_BLOCK_GET_ELEMENT(&physics->friction_points, friction_point_index, s_friction_point_definition const);
			bool const powered = friction_point_definition->flags.test(_friction_point_powered_bit);
			real_vector3d friction_force = *global_zero_vector3d;
			s_havok_sphere_test *sphere = &spheres[friction_point_index];

			enabled_friction_points_count++;

			vector_from_points3d(&instance->world_center_of_mass, &friction_point->position, &friction_point->radius);
			cross_product3d(&angular_velocity, &friction_point->radius, &friction_point->velocity);
			add_vectors3d(&friction_point->velocity, &translational_velocity, &friction_point->velocity);

			compute_ground_plane(instance, sphere, friction_point_index);

			if (friction_point->moving_surface)
			{
				subtract_vectors3d(&friction_point->velocity, &friction_point->surface_velocity, &friction_point->velocity);
				has_moving_surface = true;
			}

			if (friction_point->ground_depth > _real_epsilon)
			{
				s_global_material_definition const *material = global_get_material(!friction_point->ground_global_material_type.valid() ? k_global_material_type_default : friction_point->ground_global_material_type);
				real_vector3d effect_direction = *global_up3d;

				match_assert(THIS_FILE, 405, material != NULL);

				{
					real const ground_depth = physics->ground_depth;
					real const ground_damp_fraction = physics->ground_damp_factor;
					real const velocity_dot_normal = dot_product3d(&friction_point->velocity, &friction_point->ground_plane);

					friction_point->normal_force_magnitude = (global_gravity_get() * friction_point->ground_depth / ground_depth - ground_damp_fraction * velocity_dot_normal) * instance->mass;
					scale_vector3d(&friction_point->ground_plane, friction_point->normal_force_magnitude, &friction_point->normal_force);

					if (sphere->havok_component_index != NONE && friction_point->normal_force_magnitude > 0.0f)
					{
						c_havok_component *contact_havok_component = havok_component_get(sphere->havok_component_index);
						long const contact_rigid_body_index = sphere->rigid_body_index;

						if (!contact_havok_component->get_rigid_body_is_fixed(contact_rigid_body_index) && !contact_havok_component->get_rigid_body_is_keyframed(contact_rigid_body_index))
						{
							real const k_minimum_maximum_acceleration = 8.0f;
							real const maximum_acceleration = (real)game_tick_rate() * velocity_dot_normal;
							real const contact_body_actual_mass = contact_havok_component->get_rigid_body_mass(contact_rigid_body_index);
							real const contact_body_minimum_mass = instance->mass / havok_masses_get_maximum_scale();
							real const contact_body_maximum_mass = havok_masses_get_maximum_scale() * instance->mass;
							real const contact_body_mass = PIN(contact_body_actual_mass, contact_body_minimum_mass, contact_body_maximum_mass);
							real const angled_acceleration_scale = (friction_point->ground_plane.k + 1.0f) / 2.0f;
							real counter_acceleration_magnitude = (angled_acceleration_scale * friction_point->normal_force_magnitude / contact_body_mass);
							real_vector3d counter_acceleration;

							counter_acceleration_magnitude = counter_acceleration_magnitude * counter_acceleration_magnitude;

							scale_vector3d(&friction_point->ground_plane, -1.0f * MIN(counter_acceleration_magnitude, FLOOR(maximum_acceleration, k_minimum_maximum_acceleration)) * k_seconds_per_tick, &counter_acceleration);
							contact_havok_component->rigid_body_apply_acceleration(contact_rigid_body_index, &counter_acceleration);
						}
					}
				}

				{
					real_vector3d tire_forward_vector;
					real_vector3d tire_normal_component;

					scale_vector3d(&friction_point->ground_plane, dot_product3d(&friction_point->rotation_matrix.forward, &friction_point->ground_plane), &tire_normal_component);
					subtract_vectors3d(&friction_point->rotation_matrix.forward, &tire_normal_component, &tire_forward_vector);

					real const length = normalize3d(&tire_forward_vector);

					if (length != 0.0f)
					{
						real_vector3d ground_velocity = friction_point->velocity;
						real_vector3d ground_velocity_normal_component = friction_point->ground_plane;
						real_vector3d spin_velocity;
						real_vector3d ground_velocity_with_spin;
						real const surface_friction = 0.9f;

						scale_vector3d(&ground_velocity_normal_component, dot_product3d(&friction_point->velocity, &friction_point->ground_plane), &ground_velocity_normal_component);
						subtract_vectors3d(&friction_point->velocity, &ground_velocity_normal_component, &ground_velocity);

						if (powered)
						{
							scale_vector3d(&tire_forward_vector, -friction_point->ground_friction_velocity, &spin_velocity);
							add_vectors3d(&ground_velocity, &spin_velocity, &ground_velocity_with_spin);
						}
						else
						{
							real_vector3d free_wheel_rolling_component;
							real const ground_velocity_along_tire_forward = dot_product3d(&ground_velocity, &tire_forward_vector);

							scale_vector3d(&tire_forward_vector, ground_velocity_along_tire_forward, &free_wheel_rolling_component);
							subtract_vectors3d(&ground_velocity, &free_wheel_rolling_component, &ground_velocity_with_spin);

							friction_point->ground_friction_velocity = magnitude3d(&free_wheel_rolling_component) * (dot_product3d(&free_wheel_rolling_component, &tire_forward_vector) > 0.0f ? 1.0f : -1.0f);
						}

						friction_point->ground_tire_relative_velocity = magnitude3d(&ground_velocity_with_spin);

						bool const braking = friction_point->emergency_braking || friction_point->braking;
						real const moving_friction = friction_point->emergency_braking ? friction_point_definition->emergency_brake_moving_friction : physics->ground_moving_friction;
						real const moving_friction_velocity_difference = friction_point->emergency_braking ? friction_point_definition->emergency_braking_moving_friction_velocity_difference : friction_point_definition->moving_friction_velocity_difference;
						real const ground_friction = friction_point->emergency_braking ? friction_point_definition->emergency_brake_friction : physics->ground_friction;
						real const ground_tire_relative_velocity = braking ? magnitude3d(&ground_velocity) : friction_point->ground_tire_relative_velocity;
						real_vector3d const *tire_velocity = braking ? &ground_velocity : &ground_velocity_with_spin;

						match_vassert(THIS_FILE, 497, physics->ground_maximum_slope0 - physics->ground_maximum_slope1 > _real_epsilon, "this should be true because it is enforced in the postprocess of vehicle physics definitions");

						real const slope_traction_fraction = 1.0f - PIN((physics->ground_maximum_slope0 - friction_point->ground_plane.k) / (physics->ground_maximum_slope0 - physics->ground_maximum_slope1), 0.0f, 1.0f);

						if (ground_tire_relative_velocity > moving_friction_velocity_difference)
						{
							real const combined_friction = square_root(surface_friction * moving_friction);
							real_vector3d friction_direction = *tire_velocity;

							normalize3d(&friction_direction);
							scale_vector3d(&friction_direction, -combined_friction * friction_point_definition->fraction_of_total_vehicle_mass * friction_point->normal_force_magnitude * slope_traction_fraction, &friction_force);

							friction_point->sliding = true;
						}
						else
						{
							real const combined_friction = square_root(surface_friction * ground_friction);

							scale_vector3d(tire_velocity, (-combined_friction * friction_point_definition->fraction_of_total_vehicle_mass * friction_point->normal_force_magnitude * slope_traction_fraction * k_seconds_per_tick), &friction_force);

							friction_points_with_traction++;
						}

						effect_direction = ground_velocity_with_spin;

						if (debug_objects && debug_objects_vehicle_physics)
						{
							char text_buffer[1024];

							render_debug_string_at_point(&friction_point->position, csnzprintf(text_buffer, sizeof(text_buffer), "%.3f", ground_tire_relative_velocity), global_real_argb_green);
						}
					}
				}

				friction_point->on_ground = true;

				if (friction_point_definition->radius > _real_epsilon && friction_point->ground_plane.k > physics->ground_maximum_slope1)
				{
					real const grinding_magnitude = FLOOR(friction_point->ground_tire_relative_velocity - friction_point_definition->moving_friction_velocity_difference, 0.0f);
					c_impact::s_contact_description contact_description;
					real_point3d contact_position;
					long current_sound_impact_index;

					if (normalize3d(&effect_direction) == 0.0f)
					{
						effect_direction = *global_up3d;
					}

					point_from_line3d(&friction_point->position, &friction_point->ground_plane, -(friction_point_definition->radius - friction_point->ground_depth - _real_epsilon), &contact_position);

					match_assert(THIS_FILE, 556, friction_point_definition->radius>_real_epsilon);

					c_impact::initialize_contact_description(&contact_description, false, object->object.havok_component_index, 0, friction_point_definition->collision_global_material_type, NONE, NONE, friction_point->ground_global_material_type, &contact_position, &friction_point->ground_plane, friction_point_index, NULL);

					havok_vehicle_physics_update_contact_description(instance, &contact_description, &effect_direction, grinding_magnitude, friction_point->emergency_braking || friction_point->braking);

					contact_description.vehicle_friction_point_sound_only = true;

					current_sound_impact_index = havok_vehicle_physics_update_contact_description(instance, &contact_description, &effect_direction, grinding_magnitude, friction_point->emergency_braking || friction_point->braking);

					if (current_sound_impact_index != NONE)
					{
						bool found = false;

						match_assert(THIS_FILE, 580, _tmpl_IN_RANGE<long>(sound_impact_indexes_count, 0, static_cast<long>(NUMBEROF(sound_impact_indexes))));

						for (long sound_iterator_index = 0; sound_iterator_index < sound_impact_indexes_count; sound_iterator_index++)
						{
							if (sound_impact_indexes[sound_iterator_index] == current_sound_impact_index)
							{
								found = true;
								break;
							}
						}

						if (!found && sound_impact_indexes_count < NUMBEROF(sound_impact_indexes))
						{
							sound_impact_indexes[sound_impact_indexes_count++] = current_sound_impact_index;
						}
					}
				}
			}
			else
			{
				havok_vehicle_physics_remove_impacts_for_friction_point_index(instance, friction_point_index, false);
				havok_vehicle_physics_remove_impacts_for_friction_point_index(instance, friction_point_index, true);
			}

			add_vectors3d(&friction_point->force, &friction_point->normal_force, &friction_point->force);
			add_vectors3d(&friction_point->force, &friction_force, &friction_point->force);
			cross_product3d(&friction_point->radius, &friction_point->force, &friction_point->torque);
			add_vectors3d(total_force, &friction_point->force, total_force);
			add_vectors3d(total_torque, &friction_point->torque, total_torque);

			if (powered && friction_point->on_ground)
			{
				real_vector3d parallel;
				real_vector3d perpendicular;

				component_vectors_from_normal3d(&friction_force, &friction_point->rotation_matrix.forward, &parallel, &perpendicular);

				real const magnitude_parallel_friction = magnitude3d(&parallel);

				if (dot_product3d(&friction_force, &friction_point->rotation_matrix.forward) > 0.0f)
				{
					instance->wheel_total_frictional_torque -= magnitude_parallel_friction;
				}
				else
				{
					instance->wheel_total_frictional_torque += magnitude_parallel_friction;
				}
			}
		}
		else
		{
			havok_vehicle_physics_remove_impacts_for_friction_point_index(instance, friction_point_index, false);
			havok_vehicle_physics_remove_impacts_for_friction_point_index(instance, friction_point_index, true);
		}
	}

	match_assert(THIS_FILE, 643, _tmpl_IN_RANGE<long>(sound_impact_indexes_count, 0, static_cast<long>(NUMBEROF(sound_impact_indexes))));

	for (long havok_component_impact_index_a = 0; havok_component_impact_index_a < havok_component->get_impact_count(); havok_component_impact_index_a++)
	{
		long const sound_impact_datum_index = havok_component->get_impact_datum_index(havok_component_impact_index_a);
		c_impact *sound_impact = impact_get(sound_impact_datum_index);

		if (sound_impact->get_vehicle_friction_point_sound_only())
		{
			bool found_supporting_impact = false;

			for (long sound_iterator_index = 0; sound_iterator_index < sound_impact_indexes_count; sound_iterator_index++)
			{
				if (sound_impact_indexes[sound_iterator_index] == sound_impact_datum_index)
				{
					for (long havok_component_impact_index = 0; havok_component_impact_index < havok_component->get_impact_count(); havok_component_impact_index++)
					{
						long const supporting_impact_datum_index = havok_component->get_impact_datum_index(havok_component_impact_index);
						c_impact *supporting_impact = impact_get(supporting_impact_datum_index);

						if (supporting_impact->get_vehicle_friction_point_index() != NONE &&
							!supporting_impact->get_vehicle_friction_point_sound_only() &&
							supporting_impact->get_global_material_index_a() == sound_impact->get_global_material_index_a() &&
							supporting_impact->get_global_material_index_b() == sound_impact->get_global_material_index_b())
						{
							found_supporting_impact = true;
							break;
						}
					}
				}
			}

			if (found_supporting_impact)
			{
				sound_impact->update_vehicle_impact_sound_only(sound_impact_datum_index);
			}
			else
			{
				while (sound_impact->get_reference_count() > 0)
				{
					sound_impact->remove_reference(sound_impact_datum_index);
				}
			}
		}
	}

	return !has_moving_surface && physics->friction_points.count != 0 && friction_points_with_traction > enabled_friction_points_count >> 1 && instance->world_matrix.up.k > physics->ground_maximum_slope1;
}

static long havok_vehicle_physics_update_contact_description(s_havok_vehicle_physics_instance *instance, c_impact::s_contact_description const *contact_description, real_vector3d const *effect_direction, real grinding_magnitude, bool breaking)
{
	object_datum *object = object_get(instance->vehicle_index);
	c_havok_component *havok_component = havok_component_get(object->object.havok_component_index);
	long impact_datum_index = NONE;

	match_assert(THIS_FILE, 704, contact_description!=NULL);
	match_assert(THIS_FILE, 705, effect_direction!=NULL);

	impact_datum_index = havok_component->find_impact_which_includes_contact(contact_description, false);

	if (impact_datum_index == NONE)
	{
		c_impact::e_states const state = c_impact::_state_contact;
		real const score = c_impact::calculate_score(&contact_description->world_space_position, state);

		match_assert(THIS_FILE, 713, contact_description->vehicle_friction_point_index!=NONE);

		havok_vehicle_physics_remove_impacts_for_friction_point_index(instance, contact_description->vehicle_friction_point_index, contact_description->vehicle_friction_point_sound_only);

		if (havok_component->make_space_for_new_impact(score, NONE))
		{
			c_impact *impact;

			impact_datum_index = impact_new(contact_description, state);
			impact = impact_get(impact_datum_index);
			havok_component->add_impact(impact_datum_index);
			impact->add_reference(impact_datum_index);

			match_assert(THIS_FILE, 724, impact->get_reference_count()==1);
		}
	}

	if (impact_datum_index != NONE)
	{
		c_impact *impact = impact_get(impact_datum_index);

		if (!contact_description->vehicle_friction_point_sound_only)
		{
			impact->update_vehicle_impact(impact_datum_index, contact_description, effect_direction, grinding_magnitude, breaking);
		}
	}

	return impact_datum_index;
}

static void havok_vehicle_physics_remove_impacts_for_friction_point_index(s_havok_vehicle_physics_instance const *instance, long friction_point_index, bool sound_only_impacts)
{
	vehicle_datum *vehicle = vehicle_get(instance->vehicle_index);
	c_havok_component *havok_component = havok_component_get(vehicle->object.havok_component_index);

	if (!sound_only_impacts)
	{
		for (long impact_index = 0; impact_index < havok_component->get_impact_count(); impact_index++)
		{
			long impact_datum_index = havok_component->get_impact_datum_index(impact_index);
			c_impact *impact = impact_get(impact_datum_index);

			if (impact->get_reference_count() > 0 && impact->get_vehicle_friction_point_index() == friction_point_index)
			{
				impact->remove_reference(impact_datum_index);
			}
		}
	}
}

static void compute_ground_plane(s_havok_vehicle_physics_instance *instance, s_havok_sphere_test *sphere, long friction_point_index)
{
	match_assert(THIS_FILE, 828, instance != NULL);
	match_assert(THIS_FILE, 829, IN_RANGE(friction_point_index, 0, k_maximum_friction_points_per_vehicle_physics_definition - 1));

	s_friction_vehicle_physics_point_datum *friction_point = &instance->friction_points[friction_point_index];
	s_friction_point_definition *friction_point_definition = TAG_BLOCK_GET_ELEMENT(&instance->physics->friction_points, friction_point_index, s_friction_point_definition);

	friction_point->ground_plane = *global_up3d;
	friction_point->ground_global_material_type = k_global_material_type_default;
	friction_point->ground_depth = 0.0f;

	if (sphere->hit)
	{
		friction_point->ground_global_material_type = sphere->global_material_type;
		friction_point->ground_plane = sphere->collision_normal;
		match_assert(THIS_FILE, 843, friction_point_definition);
		friction_point->ground_depth = PIN(friction_point_definition->radius - sphere->distance, 0.001f, friction_point_definition->radius);
		friction_point->plane_object_index = NONE;
		friction_point->moving_surface = sphere->is_moving_surface;
		friction_point->surface_velocity = sphere->moving_surface_velocity;
	}
}

static real pin_fraction(real value, real value0, real value1)
{
	if (ABS(value1 - value0) < 0.001f || ABS(value0 - value1) < 0.001f)
	{
		return value <= value0 ? 0.0f : 1.0f;
	}
	else if (value0 < value1)
	{
		if (value <= value0)
		{
			return 0.0f;
		}

		if (value >= value1)
		{
			return 1.0f;
		}

		return (value - value0) / (value1 - value0);
	}
	else
	{
		if (value <= value1)
		{
			return 1.0f;
		}

		if (value >= value0)
		{
			return 0.0f;
		}

		return (value0 - value) / (value0 - value1);
	}
}

void havok_vehicle_physics_render_debug(s_havok_vehicle_physics_instance *instance)
{
	match_assert(THIS_FILE, 883, instance != NULL);

	vehicle_datum *vehicle = vehicle_get(instance->vehicle_index);
	match_assert(THIS_FILE, 886, vehicle);
	vehicle_definition const *vehicle_definition = (::vehicle_definition const *)tag_get(VEHICLE_DEFINITION_TAG, vehicle->definition_index);


	if (vehicle->object.havok_component_index != NONE)
	{
		match_assert(THIS_FILE, 891, vehicle_definition);

		s_havok_vehicle_physics_definition const *physics = &vehicle_definition->vehicle.physics;
		match_assert(THIS_FILE, 894, physics);
		s_havok_sphere_test spheres[k_maximum_friction_points_per_vehicle_physics_definition];

		match_assert(THIS_FILE, 898, physics->friction_points.count<=k_maximum_friction_points_per_vehicle_physics_definition);

		if (physics->friction_points.count > 0)
		{
			havok_calculate_features_in_simple_shape_phantom(vehicle->object.havok_component_index, physics->ground_maximum_slope1, spheres, physics->friction_points.count);
		}

		for (long friction_point_index = 0; friction_point_index < instance->physics->friction_points.count; friction_point_index++)
		{
			s_friction_vehicle_physics_point_datum const *friction_point = &instance->friction_points[friction_point_index];

			if (!friction_point->disabled)
			{
				s_friction_point_definition const *friction_point_definition = TAG_BLOCK_GET_ELEMENT(&instance->physics->friction_points, friction_point_index, s_friction_point_definition const);

				bool const slipping = TEST_BIT(vehicle->vehicle.slipping_wheels_bit_vector, friction_point_index);

				render_debug_sphere(true, &friction_point->position, friction_point_definition->radius, slipping ? global_real_argb_red : global_real_argb_blue);

				if (spheres[friction_point_index].hit)
				{
					render_debug_vector(true, &spheres[friction_point_index].collision_point, &spheres[friction_point_index].collision_normal, 0.35f, global_real_argb_red);
					render_debug_circle(true, &spheres[friction_point_index].collision_point, &spheres[friction_point_index].collision_normal, 0.3f, global_real_argb_darkgreen);
				}
			}
		}

		for (long anti_gravity_point_index = 0; anti_gravity_point_index < instance->physics->anti_gravity_points.count; anti_gravity_point_index++)
		{
			collision_result collision;
			s_anti_gravity_vehicle_physics_point_datum const *anti_gravity_point = &instance->anti_gravity_points[anti_gravity_point_index];
			s_anti_gravity_point_definition const *anti_gravity_point_definition = TAG_BLOCK_GET_ELEMENT(&instance->physics->anti_gravity_points, anti_gravity_point_index, s_anti_gravity_point_definition const);
			real_vector3d vector = *global_down3d;

			scale_vector3d(&vector, (anti_gravity_point_definition->radius + anti_gravity_point_definition->antigrav_height) * -1.0f, &vector);

			bool const collides = collision_test_vector(_collision_test_for_vehicles_flags, &anti_gravity_point->position, &vector, instance->vehicle_index, NONE, &collision);

			render_debug_vector(true, &anti_gravity_point->position, &vector, 1.0f, collides ? global_real_argb_yellow : global_real_argb_blue);
		}
	}
}
