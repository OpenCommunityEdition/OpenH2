/*
VEHICLES.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/sector.h"
#include "animations/animation_channel.h"
#include "animations/animation_definitions.h"
#include "animations/animation_manager.h"
#ifndef TAG_BUILD
#ifndef TAG_BUILD
#include "cache/cache_files.h"
#endif
#endif
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "effects/effects.h"
#include "game/game.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/players.h"
#include "items/weapons.h"
#include "main/console.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "models/models.h"
#include "models/render_model_definitions.h"
#include "models/render_models.h"
#include "objects/damage.h"
#include "objects/objects.h"
#include "objects/objects_profile.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "physics/havok_component.h"
#include "physics/havok_utilities.h"
#include "physics/havok_vehicle_physics.h"
#include "physics/havok_vehicle_physics_definitions.h"
#include "physics/physics_constants.h"
#include "physics/physics_variables.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/unit_action_system.h"
#include "units/unit_animation.h"
#include "units/unit_control.h"
#include "units/unit_definitions.h"
#include "units/unit_scripting.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "..\\units\\vehicles.cpp"

enum e_vehicle_function_variable
{
	_vehicle_function_variable_maximum_forward_speed = 0,
	_vehicle_function_variable_maximum_reverse_speed,
	_vehicle_function_variable_maximum_speed,
	_vehicle_function_variable_maximum_left_slide,
	_vehicle_function_variable_maximum_right_slide,
	_vehicle_function_variable_maximum_slide,
	_vehicle_function_variable_maximum_left_turn,
	_vehicle_function_variable_maximum_right_turn,
	_vehicle_function_variable_maximum_turn,
	k_vehicle_function_variable_count
};

enum
{
	MAXIMUM_THRUSTERS_PER_VEHICLE = 16
};

/* ---------- macros */

#define DEGREES_TO_RADIANS(degrees) ((degrees) * (_pi / 180.0f))

#define _degrees_to_radians 0.017453292f

/* ---------- types */

typedef void (*vehicle_animation_channel_callback)(long vehicle_index, render_model_definition const *render_model, c_animation_channel *animation_channel, real scalar_x, real scalar_y, real blend_weight, void *user_data);

struct node_preprocess_data
{
	long node_orientation_count;
	real_orientation *node_orientations;
	c_static_flags<k_max_nodes_per_animation> const *node_mask;
};

struct debug_output_data
{
	char *string;
	long string_size;
};

/* ---------- prototypes */

static bool vehicle_update_flipping(long vehicle_index);
static void vehicle_deplete_function_variables(long vehicle_index);
static void vehicle_degrade_variable(real *variable, real degrade_rate, real minimum);
static void vehicle_impulse_channel_node_preprocess_callback(long vehicle_index, render_model_definition const *render_model, c_animation_channel *animation_channel, real scalar_x, real scalar_y, real blend_weight, void *user_data);
static void vehicle_process_animation_channels(long vehicle_index, vehicle_animation_channel_callback callback, void *user_data);
static real compute_fractional_value_between_limits(real value, real maximum, real minimum);
static void vehicle_impulse_channel_render_debug_callback(long vehicle_index, render_model_definition const *render_model, c_animation_channel *animation_channel, real scalar_x, real scalar_y, real blend_weight, void *user_data);
static void update_hover_physics(long vehicle_index, s_havok_vehicle_physics_instance *instance);
static void update_human_tank_physics(long vehicle_index, s_havok_vehicle_physics_instance *instance);
static short vehicle_engine_get_desired_gear(long vehicle_index, real input_throttle);
static void vehicle_update_engine(long vehicle_index, real input_throttle, short desired_gear);
static real vehicle_get_gear_ratio(long vehicle_index, short gear);
static real vehicle_get_torque_from_angular_velocity(long vehicle_index, short gear, real angular_velocity, real throttle);
static real vehicle_get_torque_from_torque_curve_definition(long vehicle_index, real angular_velocity, s_toruqe_curve const *torque_definition);
static void vehicle_post_physics_update_engine(long vehicle_index, s_havok_vehicle_physics_instance *instance);
static real vehicle_get_wheel_ground_speed(long vehicle_index, short gear);
static void update_human_jeep_physics(long vehicle_index, s_havok_vehicle_physics_instance *instance);
static void update_human_boat_physics(long vehicle_index, s_havok_vehicle_physics_instance *instance);
static void update_human_plane_physics(long vehicle_index, s_havok_vehicle_physics_instance *instance);
static void update_alien_scout_physics(long vehicle_index, s_havok_vehicle_physics_instance *instance, real steering);
static real vehicle_trick_duration(long vehicle_index);
static void update_alien_fighter_physics(long vehicle_index, s_havok_vehicle_physics_instance *instance);
static bool vehicle_can_select_new_trick(long vehicle_index);
static real vehicle_compute_vehicle_trick_t(long vehicle_index);
static e_vehicle_trick_type vehicle_compute_new_trick_type(long vehicle_index);
static bool vehicle_compute_reference_and_trick_rotation(long vehicle_index, s_havok_vehicle_physics_instance const *instance, real_matrix3x3 *reference_rotation, real_matrix3x3 *trick_rotation);
static void update_turret_physics(long vehicle_index, s_havok_vehicle_physics_instance *instance);
static void update_vehicle_braking(long vehicle_index);
static bool is_vehicle_braking(long vehicle_index);
static real vehicle_calculate_stopping_fraction(long vehicle_index);
static void vehicle_update_stopping_fraction(long vehicle_index);
static void create_vehicle_specific_effects(long vehicle_index);
static void create_pelican_effect(long vehicle_index);
static void create_ghost_effect(long vehicle_index);
static void create_crashing_effects(long vehicle_index, real_vector3d const *old_velocity, s_havok_vehicle_physics_instance *instance);
static bool update_suspension(long vehicle_index, bool interpolate);
static void compute_airborne_ticks(long vehicle_index, s_havok_vehicle_physics_instance *instance);
static real vehicle_function_safe_divide(real numerator, real divisor);
static real vehicle_function_variable(long vehicle_index, e_vehicle_function_variable variable);
static real_vector3d *compute_acceleration(real_vector3d const *current_velocity, real_vector3d const *desired_velocity, real maximum_acceleration, real maximum_deceleration, real_vector3d *acceleration, real dt);

/* ---------- globals */

real k_TUNING_HACK_maximum_trick_frequency = 1.5f;
real k_TUNING_HACK_loop_trick_duration = 1.5f;
real k_TUNING_HACK_roll_trick_duration = 1.5f;
real k_TUNING_HACK_zero_gravity_speed = 1.5f;
real k_TUNING_HACK_full_gravity_speed = 0.5f;
real k_TUNING_HACK_strafe_boost_scale_factor = 7.5f;
real k_TUNING_HACK_finger_off_stick_deceleration_factor = 0.1f;
real k_TUNING_HACK_cruising_throttle = 0.4f;
real k_TUNING_HACK_dive_speed_scale = 0.4f;

bool vehicle_status_display;
static bool g_enable_ghost_effects;
s_status_line vehicle_status_meters[5];

static profile_section profile_section_vehicle_update = { "vehicle_update", NONE, true };

static profile_section profile_section_vehicle_find_pathfinding_location = { "vehicle_find_pathfinding_location", NONE, true };

static real turn_rate_scale_when_boosting = 2.5f;

/* ---------- code */

void vehicles_initialize(void)
{
	status_lines_initialize(vehicle_status_meters, &vehicle_status_display, NUMBEROF(vehicle_status_meters));
}

void vehicles_initialize_for_new_map(void)
{
}

void vehicles_dispose_from_old_map(void)
{
}

void vehicles_dispose(void)
{
}

void vehicle_place(long vehicle_index, s_scenario_vehicle *scenario_vehicle)
{
	unit_place(vehicle_index, &scenario_vehicle->unit);
	object_set_scenario_permutation(vehicle_index, &scenario_vehicle->permutation);

	if (TEST_BIT(scenario_vehicle->unit.flags, _scenario_unit_closed_bit))
	{
		if (unit_animation_set_seat_and_state(vehicle_index, _string_id_default, _string_id_closing, 0.0f, 0))
		{
			vehicle_datum *vehicle = vehicle_get(vehicle_index);
			c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(vehicle_index, vehicle, &match_assert_return(THIS_FILE, 196, vehicle)->object.animation_manager);

			animation_manager->go_to_end_of_state_animation();
		}
		else
		{
			unit_animation_set_seat_and_state(vehicle_index, _string_id_default, _string_id_idle, 0.0f, 0);
		}

		object_compute_node_matrices(vehicle_index);
	}
}

void vehicle_reset(long vehicle_index)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);

	vehicle->vehicle.stopped_ticks = 0;
	vehicle->vehicle.flags.clear();
	vehicle->vehicle.upside_down_on_ground_ticks = 0;
	vehicle->vehicle.airborne_ticks = 0;
	vehicle->vehicle.upending_type = _vehicle_not_upending;
	vehicle->vehicle.upending_ticks = 0;
	vehicle->vehicle.on_ground_ticks = 0;
	vehicle->vehicle.trick_type = _vehicle_trick_type_none;
	vehicle->vehicle.trick_ticks = UNSIGNED_CHAR_MAX;
	vehicle->vehicle.braking_ticks = 0;
	vehicle->vehicle.speed = 0.0f;
	vehicle->vehicle.slide = 0.0f;
	vehicle->vehicle.turn = 0.0f;
	vehicle->unit.boost_time = 0.0f;
	vehicle->unit.boost_dead_time = 0.0f;
	vehicle->vehicle.wheel = 0.0f;
	vehicle->vehicle.rear_wheel = 0.0f;
	vehicle->vehicle.left_tread = 0.0f;
	vehicle->vehicle.right_tread = 0.0f;
	vehicle->vehicle.thrust = 0.0f;
	vehicle->vehicle.hover = 0.0f;
	vehicle->vehicle.engine_angular_velocity = 0.0f;
	vehicle->vehicle.torque_from_wheels = 0.0f;
	vehicle->vehicle.gear = _vehicle_gear_parking;
	vehicle->vehicle.desired_gear = _vehicle_gear_none;
	vehicle->vehicle.clutch_in_ticks = 0;
	vehicle->vehicle.cruising_to_loaded_transition = 0.0f;
	vehicle->vehicle.ticks_in_gear = 0;
	vehicle->vehicle.ticks_above_shift_threshold = 0;
	vehicle->vehicle.ticks_below_shift_threshold = 0;
	vehicle->vehicle.slipping_wheels_bit_vector = 0;
	csmemset(vehicle->vehicle.suspension, 0, sizeof(vehicle->vehicle.suspension));
	csmemset(vehicle->vehicle.suspension_last_measurement, 0, sizeof(vehicle->vehicle.suspension_last_measurement));
	vehicle->vehicle.bipeds_killed = 0;
	vehicle->vehicle.flags.set(_vehicle_suspension_uninitialized_bit, true);

	object_get_center_of_mass(vehicle_index, &vehicle->vehicle.pathfinding_point);
	vehicle->vehicle.last_pathfinding_attempt_time = NONE;
	vehicle->vehicle.pathfinding_surface_index = NONE;
	vehicle->vehicle.pathfinding_object_index = NONE;
	vehicle->vehicle.pathfinding_sector_index = NONE;
	vehicle->vehicle.pathfinding_bsp_reference = NONE;

	vehicle->vehicle.last_known_animation_graph_index = NONE;
	vehicle->vehicle.steering_animation_id.clear();
	vehicle->vehicle.roll_animation_id.clear();
	vehicle->vehicle.throttle_animation_id.clear();
	vehicle->vehicle.velocity_animation_id.clear();
	vehicle->vehicle.wheel_animation_id.clear();
	vehicle->vehicle.rear_wheel_animation_id.clear();
	for (long i = 0; i < k_vehicle_acceleration_axis_count; i++)
	{
		vehicle->vehicle.acceleration_animation_id[i].clear();
	}
}

bool vehicle_new(long vehicle_index, object_placement_data *data, bool *out_of_memory)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	match_assert(THIS_FILE, 292, vehicle_definition);
	s_model_definition *model = model_definition_get(vehicle_definition->object.model.index);
	match_assert(THIS_FILE, 295, model);
	bool result = false;

	if (model->physics_model.index != NONE)
	{
		vehicle->vehicle.squad_index = NONE;
		vehicle->vehicle.next_vehicle_index = NONE;
		vehicle->vehicle.starting_location_name = _string_id_empty_string;
		vehicle->vehicle.disallowed_seats = 0;
		vehicle->vehicle.reserved_seats = 0;

		vehicle_reset(vehicle_index);

		if (TEST_BIT(vehicle_definition->vehicle.physics.flags, _havok_vehicle_physics_definition_invalid_bit))
		{
			object_set_at_rest(vehicle_index, true);
		}

		if (object_has_animation_manager(vehicle_index))
		{
			if (unit_animation_set_seat_and_state(vehicle_index, _string_id_default, _string_id_opening, 0.0f, 0))
			{
				c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(vehicle_index, vehicle, &match_assert_return(THIS_FILE, 322, vehicle)->object.animation_manager);

				animation_manager->go_to_end_of_state_animation();
			}
			else
			{
				unit_animation_set_seat_and_state(vehicle_index, _string_id_default, _string_id_idle, 0.0f, 0);
			}
		}

		result = true;
	}
	else
	{
		error(_error_category_objects, _error_delayed, "Could not construct vehicle object.  Invalid physics_model (%s)", object_describe(vehicle_index));
	}

	return result;
}

void vehicle_update_control_classic(long vehicle_index, real *steering_reference)
{
	real const dt = game_tick_length();
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	match_assert(THIS_FILE, 350, vehicle_definition);
	bool const vehicle_tricking = vehicle_is_running_trick(vehicle_index);
	real_vector3d left;
	real steering;

	cross_product3d(&vehicle->object.up, &vehicle->object.forward, &left);
	steering = arctangent(dot_product3d(&vehicle->unit.desired_facing_vector, &left), dot_product3d(&vehicle->unit.desired_facing_vector, &vehicle->object.forward));

	if (vehicle->vehicle.flags.test(_vehicle_control_brake_bit) && !vehicle_tricking && !unit_is_boosting(vehicle_index))
	{
		physics_variable_speed_update_seek(&vehicle->vehicle.speed, &vehicle_definition->vehicle.speed, 0.0f, 1.0f, dt);
		physics_variable_speed_update_seek(&vehicle->vehicle.slide, &vehicle_definition->vehicle.slide, 0.0f, 1.0f, dt);
	}
	else
	{
		physics_variable_speed_update_seek(&vehicle->vehicle.speed, &vehicle_definition->vehicle.speed, physics_variable_speed_from_fraction(&vehicle_definition->vehicle.speed, vehicle->unit.throttle.i), 1.0f, dt);
		physics_variable_speed_update_seek(&vehicle->vehicle.slide, &vehicle_definition->vehicle.slide, physics_variable_speed_from_fraction(&vehicle_definition->vehicle.slide, vehicle->unit.throttle.j), 1.0f, dt);
	}

	{
		real overdampen_cusp = k_degrees_to_radians * (vehicle_definition->vehicle.overdampen_cusp_angle == 0.0f ? 1.0 : vehicle_definition->vehicle.overdampen_cusp_angle);
		real overdampen_exponent = vehicle_definition->vehicle.overdampen_exponent == 0.0f ? 1.0 : vehicle_definition->vehicle.overdampen_exponent;
		real normalized_steering;
		real steering_sign;

		steering = PIN(steering, -_pi, _pi);
		normalized_steering = fabs(steering / overdampen_cusp);
		steering_sign = steering >= 0.0f ? 1.0f : -1.0f;
		steering = steering_sign * overdampen_cusp * pow(normalized_steering, overdampen_exponent);
		steering = PIN(steering, -_pi, _pi);
	}

	real desired_turn = vehicle->vehicle.gear == _vehicle_gear_reverse ? -steering : steering;
	physics_variable_position_update_seek_unit_conversion(&vehicle->vehicle.turn, &vehicle_definition->vehicle.turn, _degrees_to_radians, false, desired_turn, vehicle_definition->vehicle.turn_rate * _degrees_to_radians, dt);

	*steering_reference = steering;
}

void vehicle_update_control_tank(long vehicle_index)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	real throttle_magnitude_squared = magnitude_squared3d(&vehicle->unit.throttle);
	real turn_around_threshold = 0.3f;
	real_vector2d desired_facing2d;
	real_vector2d throttle2d;
	real_vector2d forward2d;
	real_vector2d left2d;
	bool backward;

	set_real_vector2d(&desired_facing2d, vehicle->unit.desired_facing_vector.i, vehicle->unit.desired_facing_vector.j);
	normalize2d(&desired_facing2d);
	set_real_vector2d(
		&throttle2d,
		vehicle->unit.throttle.i * desired_facing2d.i - vehicle->unit.throttle.j * desired_facing2d.j,
		vehicle->unit.throttle.i * desired_facing2d.j + vehicle->unit.throttle.j * desired_facing2d.i);

	set_real_vector2d(&forward2d, vehicle->object.forward.i, vehicle->object.forward.j);
	if (normalize2d(&forward2d) == 0.0f)
	{
		forward2d = *global_forward2d;
	}
	perpendicular2d(&forward2d, &left2d);

	backward = false;

	/* The throttle is backward when it points behind a direction between that of the vehicle and that of the camera. */
	{
		real reverse_angle = k_degrees_to_radians * 110.0f;
		real angle_to_throttle;
		real absolute_angle;
		real_vector2d facing2d;
		real_vector2d b_component2d;
		real_vector2d steering_forward2d;
		real_vector2d steering_left2d;
		real forward_scale;

		set_real_vector2d(&facing2d, vehicle->unit.desired_facing_vector.i, vehicle->unit.desired_facing_vector.j);
		if (normalize2d(&facing2d) == 0.0f)
		{
			facing2d = *global_forward2d;
		}

		forward_scale = 1.0f - dot_product2d(&forward2d, &facing2d);
		scale_vector2d(&forward2d, forward_scale, &b_component2d);
		add_vectors2d(&facing2d, &b_component2d, &steering_forward2d);
		if (normalize2d(&steering_forward2d) == 0.0f)
		{
			steering_forward2d = forward2d;
		}
		perpendicular2d(&steering_forward2d, &steering_left2d);

		angle_to_throttle = arctangent(dot_product2d(&throttle2d, &steering_left2d), dot_product2d(&throttle2d, &steering_forward2d));
		absolute_angle = fabs(angle_to_throttle);
		backward = absolute_angle >= reverse_angle;
	}

	real angle = arctangent(dot_product2d(&throttle2d, &left2d), dot_product2d(&throttle2d, &forward2d));
	angle = angle + (backward ? (angle > 0.0f ? -_pi : _pi) : 0.0f);

	vehicle->vehicle.gear = magnitude_squared3d(&vehicle->unit.throttle) != 0.0f ? !backward : vehicle->vehicle.gear;

	match_assert(THIS_FILE, 473, vehicle_definition);

	{
		real desired_slide = physics_variable_speed_from_fraction(&vehicle_definition->vehicle.slide, PIN(vehicle_definition->vehicle.turn_scale * angle, -0.25f * _pi, 0.25f * _pi) / (0.25f * _pi));

		physics_variable_speed_update_seek(&vehicle->vehicle.slide, &vehicle_definition->vehicle.slide, desired_slide, 1.0f, game_tick_length());
	}

	vehicle->vehicle.flags.set(_vehicle_control_turning_around_bit, backward && throttle_magnitude_squared > turn_around_threshold * turn_around_threshold);
}

void vehicle_update_control(long vehicle_index, real *steering)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	match_assert(THIS_FILE, 491, vehicle_definition);
	bool const vehicle_tricking = vehicle_is_running_trick(vehicle_index);
	bool const boosting = vehicle_tricking || TEST_BIT_64(vehicle->unit.control_flags, _unit_control_boost_bit);

	if (vehicle_definition->vehicle.type == _vehicle_type_alien_fighter)
	{
		if (IN_RANGE(vehicle->unit.throttle.i, 0.0f, k_TUNING_HACK_cruising_throttle))
		{
			vehicle->unit.throttle.i = k_TUNING_HACK_cruising_throttle;
		}
	}

	*steering = 0.0f;

	vehicle->vehicle.flags.set(
		_vehicle_control_brake_bit,
		TEST_BIT_64(vehicle->unit.control_flags, _unit_control_vehicle_brake_bit) ||
		(vehicle_definition->vehicle.flags.test(_vehicle_control_opposite_speed_sets_brake_bit) &&
			((vehicle->unit.throttle.i > 0.0f && vehicle->vehicle.speed < 0.0f) ||
			(vehicle->unit.throttle.i < 0.0f && vehicle->vehicle.speed > 0.0f))));
	vehicle->vehicle.flags.set(_vehicle_control_jump_bit, TEST_BIT_64(vehicle->unit.control_flags, _unit_control_jump_bit));
	vehicle->vehicle.flags.set(_vehicle_control_trick_bit, TEST_BIT_64(vehicle->unit.control_flags, _unit_control_vehicle_trick_bit));

	if (vehicle_definition->vehicle.flags.test(_vehicle_has_e_brake_bit))
	{
		vehicle->vehicle.flags.set(_vehicle_control_e_brake_bit, TEST_BIT_64(vehicle->unit.control_flags, _unit_control_e_brake_bit));
	}

	vehicle->vehicle.flags.set(_vehicle_control_boost_bit, false);

	if (vehicle_definition->unit.flags.test(_unit_has_boost_bit) && (boosting || vehicle->unit.boost_time > 0.0f))
	{
		vehicle->vehicle.flags.set(_vehicle_control_boost_bit, vehicle->unit.boost_time > vehicle->unit.boost_dead_time);

		if (boosting)
		{
			vehicle->unit.throttle = *global_forward3d;

			if (vehicle_tricking)
			{
				if (vehicle->vehicle.trick_type == _vehicle_trick_type_left_barrel_roll)
				{
					vehicle->unit.throttle = *global_left3d;
					vehicle->vehicle.slide = ABS(vehicle_definition->vehicle.slide.maximum_forward_speed);
				}
				else if (vehicle->vehicle.trick_type == _vehicle_trick_type_right_barrel_roll)
				{
					vehicle->unit.throttle = *global_right3d;
					vehicle->vehicle.slide = -ABS(vehicle_definition->vehicle.slide.maximum_reverse_speed);
				}
			}
		}
	}

	switch (vehicle_definition->vehicle.control)
	{
	case _vehicle_control_classic:
		vehicle_update_control_classic(vehicle_index, steering);
		break;

	case _vehicle_control_tank:
		vehicle_update_control_tank(vehicle_index);
		break;
	}

	if (vehicle->vehicle.flags.test(_vehicle_engine_hack_bit))
	{
		real_point3d const *position = &object_get_node_matrix(vehicle_index, 0)->position;

		physics_variable_speed_update_seek(&vehicle->vehicle.hack_speed, &vehicle_definition->vehicle.speed, physics_variable_speed_from_fraction(&vehicle_definition->vehicle.speed, vehicle->vehicle.hack_throttle), 1.0f, game_tick_length());
		vector_from_points3d(&vehicle->vehicle.hack_last_position, position, &vehicle->vehicle.hack_translation);
		vehicle->vehicle.hack_last_position = *position;
	}
}

bool vehicle_should_override_deactivation(long vehicle_index)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	match_assert(THIS_FILE, 721, vehicle_definition);

	return (vehicle_definition->vehicle.flags.test(_vehicle_speed_wakes_physics_bit) && (vehicle->vehicle.speed != 0.0f || vehicle->vehicle.gear != _vehicle_gear_parking)) ||
		(vehicle_definition->vehicle.flags.test(_vehicle_turn_wakes_physics_bit) && vehicle->vehicle.turn != 0.0f) ||
		(vehicle_definition->vehicle.flags.test(_vehicle_driver_power_wakes_physics_bit) && vehicle->unit.seat_power[_powered_seat_driver] != 0.0f) ||
		(vehicle_definition->vehicle.flags.test(_vehicle_gunner_power_wakes_physics_bit) && vehicle->unit.seat_power[_powered_seat_gunner] != 0.0f) ||
		(vehicle_definition->vehicle.flags.test(_vehicle_slide_wakes_physics_bit) && vehicle->vehicle.slide != 0.0f);
}

bool vehicle_update(long vehicle_index)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	match_assert(THIS_FILE, 773, vehicle_definition);
	bool physics_disabled = vehicle_physics_disabled(vehicle_index);
	bool awake = false;

	profile_enter(profile_section_vehicle_update);

	if (vehicle->object.physics_flags.test(_object_has_havok_shape_phantoms_bit) && vehicle->object.havok_component_index != NONE)
	{
		c_havok_component *havok_component = havok_component_get(vehicle->object.havok_component_index);
		real unit_power = TEST_BIT_64(vehicle->unit.control_flags, _unit_control_phantoms_active_bit) ? 1.0f : 0.0f;
		real object_power = vehicle->object.physics_flags.test(_object_physics_phantom_power_on_bit) ? 1.0f : 0.0f;
		real power = MAX(unit_power, object_power);

		havok_component->update_phantoms(power);
		havok_component->update_phantom_physics_version();
		if (power > 0.0f)
		{
			awake = true;
		}
	}

	if (!vehicle->object.physics_flags.test(_object_at_rest_bit))
	{
		vehicle->object.last_motion_time = game_time_get();
		awake = true;
	}

	if (physics_disabled)
	{
		vehicle_deplete_function_variables(vehicle_index);
	}

	if (vehicle_definition->vehicle.type != _vehicle_type_turret && !physics_disabled && vehicle->object.physics_flags.test(_object_connected_to_physics_bit))
	{
		if (vehicle->object.parent_object_index != NONE)
		{
			object_set_at_rest(vehicle_index, true);
		}
		else if (!TEST_BIT(vehicle_definition->vehicle.physics.flags, _havok_vehicle_physics_definition_invalid_bit))
		{
			real ghost_steering = 0.0f;

			vehicle_update_control(vehicle_index, &ghost_steering);
			awake |= vehicle_update_flipping(vehicle_index);

			collision_log_begin_user(THIS_FILE, 826, _collision_user_vehicles);

			if (vehicle->object.physics_flags.test(_object_at_rest_bit) && !vehicle_should_override_deactivation(vehicle_index))
			{
				if (vehicle->vehicle.flags.test(_vehicle_suspension_uninitialized_bit) && vehicle->object.havok_component_index != NONE)
				{
					c_havok_component *havok_component = havok_component_get(vehicle->object.havok_component_index);
					real_rectangle3d aabb;

					if (havok_vehicle_physics_get_phantom_aabb(&vehicle_definition->vehicle.physics, &aabb))
					{
						real_matrix4x3 world_matrix;

						object_get_world_matrix(vehicle_index, &world_matrix);
						havok_component->move_aabb_phantom(&world_matrix, &aabb);
						update_suspension(vehicle_index, false);
						object_reset_interpolation(vehicle_index);
					}
				}
			}
			else
			{
				s_havok_vehicle_physics_instance physics_instance;
				real_vector3d old_velocity;

				awake = true;
				object_get_velocities(vehicle_index, &old_velocity, NULL);

				if (havok_vehicle_physics_instance_new(&physics_instance, vehicle_index))
				{
					if (vehicle->vehicle.flags.test(_vehicle_hovering_bit))
					{
						update_hover_physics(vehicle_index, &physics_instance);
					}
					else
					{
						switch (vehicle_definition->vehicle.type)
						{
						case _vehicle_type_human_tank:
							update_human_tank_physics(vehicle_index, &physics_instance);
							break;
						case _vehicle_type_human_jeep:
							update_human_jeep_physics(vehicle_index, &physics_instance);
							break;
						case _vehicle_type_human_boat:
							update_human_boat_physics(vehicle_index, &physics_instance);
							break;
						case _vehicle_type_human_plane:
							update_human_plane_physics(vehicle_index, &physics_instance);
							break;
						case _vehicle_type_alien_scout:
							update_alien_scout_physics(vehicle_index, &physics_instance, ghost_steering);
							break;
						case _vehicle_type_alien_fighter:
							update_alien_fighter_physics(vehicle_index, &physics_instance);
							break;
						case _vehicle_type_turret:
							update_turret_physics(vehicle_index, &physics_instance);
							break;
						}
					}

					create_vehicle_specific_effects(vehicle_index);
					if (!update_suspension(vehicle_index, true))
					{
						create_crashing_effects(vehicle_index, &old_velocity, &physics_instance);
					}
					compute_airborne_ticks(vehicle_index, &physics_instance);

					{
						s_havok_vehicle_physics_definition const *physics_definition = &vehicle_definition->vehicle.physics;
						real total_antigrav_fraction = 0.0f;
						long anti_gravity_point_index;

						for (anti_gravity_point_index = 0; anti_gravity_point_index < physics_definition->anti_gravity_points.count; anti_gravity_point_index++)
						{
							s_anti_gravity_vehicle_physics_point_datum const *point = &physics_instance.anti_gravity_points[anti_gravity_point_index];

							total_antigrav_fraction = (total_antigrav_fraction + point->antigrav_height_fraction);
						}

						vehicle->vehicle.mean_antigrav_fraction = physics_definition->anti_gravity_points.count != 0 ? total_antigrav_fraction / physics_definition->anti_gravity_points.count : 0.0f;
					}

					/* Keep the flying vehicles of players inside of the level. */
					if (vehicle->object.physics_flags.test(_object_connected_to_physics_bit) &&
						(FLAG(vehicle_definition->vehicle.type) & (FLAG(_vehicle_type_human_plane) | FLAG(_vehicle_type_alien_fighter))) &&
						vehicle->unit.seat_power[_powered_seat_driver] > 0.0f &&
						!unit_driven_by_ai(vehicle_index) &&
						!vehicle->object.damage_flags.test(_object_dead_bit))
					{
						real vehicle_floor = global_structure_bsp_get()->vehicle_floor;
						real vehicle_ceiling = global_structure_bsp_get()->vehicle_ceiling;
						real vehicle_sphere_radius = global_structure_bsp_get()->vehicle_spherical_limit_radius;
						real_point3d const *sphere_center = &global_structure_bsp_get()->vehicle_spherical_limit_center;
						real spring_acceleration = game_tick_length() * 6.0f;
						real decay = pow(0.3f, game_tick_length());
						real_vector3d translational_velocity;

						object_get_velocities(vehicle_index, &translational_velocity, NULL);

						if (vehicle_floor != 0.0f && vehicle->object.relative_position.z < vehicle_floor)
						{
							translational_velocity.k *= decay;
							translational_velocity.k += (vehicle_floor - vehicle->object.relative_position.z) * spring_acceleration;
						}

						if (vehicle_ceiling != 0.0f && vehicle->object.relative_position.z > vehicle_ceiling)
						{
							translational_velocity.k *= decay;
							translational_velocity.k += (vehicle_ceiling - vehicle->object.relative_position.z) * spring_acceleration;
						}

						if (vehicle_sphere_radius != 0.0f)
						{
							real spherical_limit_radius_squared = vehicle_sphere_radius * vehicle_sphere_radius;
							real distance_squared;
							real_vector3d distance_vector;

							vector_from_points3d(&vehicle->object.relative_position, sphere_center, &distance_vector);
							distance_squared = magnitude_squared3d(&distance_vector);

							if (distance_squared > spherical_limit_radius_squared)
							{
								real distance = square_root(distance_squared);
								real distance_outside = distance - vehicle_sphere_radius;
								real_vector3d acceleration;

								scale_vector3d(&distance_vector, spring_acceleration * distance_outside / distance, &acceleration);
								translational_velocity.k *= decay;
								add_vectors3d(&translational_velocity, &acceleration, &translational_velocity);
							}
						}

						object_set_velocities(vehicle_index, &translational_velocity, NULL);
					}
				}
			}

			collision_log_end_user(THIS_FILE, 961);

			if (!game_is_predicted() && vehicle_definition->vehicle.flags.test(_vehicle_kills_riders_at_terminal_velocity_bit))
			{
				s_game_globals_falling_damage *falling_damage = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->falling_damage, 0, s_game_globals_falling_damage);
				real_vector3d translational_velocity;

				object_get_velocities(vehicle_index, &translational_velocity, NULL);

				if (translational_velocity.k < -falling_damage->runtime_maximum_falling_velocity)
				{
					long child_object_index = vehicle->object.first_child_object_index;

					while (child_object_index != NONE)
					{
						object_datum *child_object = object_get(child_object_index);

						if ((FLAG(child_object->object.object_identifier.get_type()) & _object_mask_biped) && !child_object->object.damage_flags.test(_object_cannot_take_damage_bit))
						{
							s_damage_data damage_data;

							damage_data_new(&damage_data, falling_damage->maximum_distance_damage.index);
							object_cause_damage_simple(&damage_data, child_object_index);
						}

						child_object_index = child_object->object.next_object_index;
					}
				}
			}

			vehicle->unit.flags.set(_unit_crouching_bit, TEST_BIT_64(vehicle->unit.control_flags, _unit_control_crouch_modifier_bit));
			if (vehicle->unit.flags.test(_unit_crouching_bit))
			{
				if (vehicle->unit.crouch < 1.0f)
				{
					vehicle->unit.crouch += game_tick_length() * vehicle_definition->vehicle.runtime_crouch_transition_velocity;
					vehicle->unit.crouch = CEILING(vehicle->unit.crouch, 1.0f);
					awake = true;
				}
			}
			else if (vehicle->unit.crouch > 0.0f)
			{
				vehicle->unit.crouch -= game_tick_length() * vehicle_definition->vehicle.runtime_crouch_transition_velocity;
				vehicle->unit.crouch = MAX(vehicle->unit.crouch, 0.0f);
				awake = true;
			}

			{
				bool const blurred = fabs(vehicle->vehicle.speed) >= vehicle_definition->vehicle.blur_speed;
				bool state_changed = false;

				if (vehicle->vehicle.flags.test(_vehicle_control_e_brake_bit))
				{
					state_changed = blurred != vehicle->vehicle.flags.test(_vehicle_e_brake_blurred_bit);
				}
				else
				{
					state_changed = blurred != vehicle->vehicle.flags.test(_vehicle_blurred_bit);
				}

				if (state_changed)
				{
					short blurred_regions = blurred ? MASK(MAXIMUM_REGIONS_PER_MODEL) : 0;

					/* The wheels on the emergency brake do not turn. */
					if (vehicle->vehicle.flags.test(_vehicle_control_e_brake_bit))
					{
						for (long friction_point_index = 0; friction_point_index < vehicle_definition->vehicle.physics.friction_points.count; friction_point_index++)
						{
							s_friction_point_definition *friction_point_definition = TAG_BLOCK_GET_ELEMENT(&vehicle_definition->vehicle.physics.friction_points, friction_point_index, s_friction_point_definition);

							if (friction_point_definition->flags.test(_friction_point_attached_to_e_brake_bit) && friction_point_definition->destroyed_runtime_region_index != NONE)
							{
								match_assert(THIS_FILE, 1055, IN_RANGE(friction_point_definition->destroyed_runtime_region_index, 0, MAXIMUM_REGIONS_PER_MODEL-1));
								SET_FLAG(blurred_regions, friction_point_definition->destroyed_runtime_region_index, false);
							}
						}
					}

					object_set_model_state_property_per_region(vehicle_index, NONE, 0, blurred_regions);

					if (vehicle->vehicle.flags.test(_vehicle_control_e_brake_bit))
					{
						vehicle->vehicle.flags.set(_vehicle_e_brake_blurred_bit, blurred);
						vehicle->vehicle.flags.set(_vehicle_blurred_bit, false);
					}
					else
					{
						vehicle->vehicle.flags.set(_vehicle_e_brake_blurred_bit, false);
						vehicle->vehicle.flags.set(_vehicle_blurred_bit, blurred);
					}
				}
			}
		}
	}

	{
		bool requires_motion = false;

		if (vehicle->object.parent_object_index != NONE)
		{
			/* The parent moves it. */
		}
		else if (vehicle->object.havok_component_index == NONE)
		{
			requires_motion = true;
		}
		else if (!vehicle->object.physics_flags.test(_object_at_rest_bit))
		{
			requires_motion = true;
		}

		if (unit_animation_is_active(vehicle_index))
		{
			if (unit_animation_get_state(vehicle_index) == _string_id_idle)
			{
				/* Nothing to see. */
			}
			else
			{
				requires_motion = true;
			}
		}

		if (requires_motion)
		{
			awake = true;
			object_set_requires_motion(vehicle_index);
		}
	}

	{
		unit_animation_control_data animation_control_data;

		csmemset(&animation_control_data, 0, sizeof(animation_control_data));
		animation_control_data.mode_desired = _string_id_current;
		animation_control_data.state_desired = _string_id_current;
		awake |= unit_post_update(vehicle_index, &animation_control_data);
	}

	vehicle->vehicle.pathfinding_surface_index = NONE;
	vehicle->vehicle.pathfinding_instanced_geometry_index = NONE;
	vehicle->vehicle.pathfinding_object_index = NONE;
	vehicle->vehicle.pathfinding_bsp_reference = NONE;
	object_get_center_of_mass(vehicle_index, &vehicle->vehicle.pathfinding_point);

	profile_exit(profile_section_vehicle_update);

	return awake;
}

static bool vehicle_update_flipping(long vehicle_index)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	bool awake = false;

	if (vehicle->vehicle.flags.test(_vehicle_upending_bit) &&
		vehicle->vehicle.upending_type != _vehicle_not_upending &&
		vehicle->vehicle.upending_ticks < game_seconds_to_ticks_round(2.0f) &&
		vehicle->object.up.k <= 0.9f)
	{
		match_assert(THIS_FILE, 647, vehicle_definition);

		real_vector3d axis;
		real_vector3d dummy;
		real scale = vehicle->vehicle.upending_type == _vehicle_upending_along_forward || vehicle->vehicle.upending_type == _vehicle_upending_along_right ? 0.3 : -0.3;
		bool toward_up;
		real_vector3d translational_velocity;
		real_vector3d angular_velocity;

		object_get_velocities(vehicle_index, &translational_velocity, &angular_velocity);

		if (vehicle->vehicle.upending_type == _vehicle_upending_along_right || vehicle->vehicle.upending_type == _vehicle_upending_along_left)
		{
			cross_product3d(&vehicle->object.forward, &vehicle->object.up, &axis);
		}
		else
		{
			axis = vehicle->object.forward;
		}

		toward_up = dot_product3d(cross_product3d(&vehicle->object.up, global_up3d, &dummy), &axis) > 0.0f;
		scale *= _tmpl_PIN<real>(-2.0f * vehicle->object.up.k / game_tick_length(), vehicle_definition->vehicle.flipping_angular_velocity_min, vehicle_definition->vehicle.flipping_angular_velocity_max);

		if (vehicle->vehicle.upending_type == _vehicle_upending_along_forward || vehicle->vehicle.upending_type == _vehicle_upending_along_back)
		{
			real_vector3d object_right;

			cross_product3d(&vehicle->object.forward, &vehicle->object.up, &object_right);
			point_from_line3d((real_point3d *)&axis, &object_right, -vehicle->object.forward.k, (real_point3d *)&axis);
		}

		scale_vector3d(&axis, scale, &angular_velocity);

		switch (vehicle_definition->vehicle.type)
		{
		case _vehicle_type_human_tank:
			scale_vector3d(&vehicle->object.forward, dot_product3d(&vehicle->object.forward, &translational_velocity), &translational_velocity);
			break;
		}

		object_set_velocities(vehicle_index, &translational_velocity, &angular_velocity);
		vehicle->vehicle.upending_ticks++;
		awake = true;
	}
	else
	{
		vehicle->vehicle.upending_ticks = 0;
		vehicle->vehicle.upending_type = _vehicle_not_upending;
		vehicle->vehicle.flags.set(_vehicle_upending_bit, false);
	}

	return awake;
}

static void vehicle_deplete_function_variables(long vehicle_index)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	real degrade_rate = game_tick_length() * 10.0f;
	real minimum = 0.05f;

	vehicle->vehicle.gear = _vehicle_gear_parking;
	vehicle->vehicle.flags.set(_vehicle_control_e_brake_bit, false);
	vehicle_degrade_variable(&vehicle->vehicle.engine_angular_velocity, degrade_rate, minimum);
	vehicle_degrade_variable(&vehicle->vehicle.speed, degrade_rate, minimum);
	vehicle_degrade_variable(&vehicle->vehicle.turn, degrade_rate, minimum);
	vehicle_degrade_variable(&vehicle->vehicle.slide, degrade_rate, minimum);
	vehicle_degrade_variable(&vehicle->vehicle.hover, degrade_rate, minimum);
	vehicle_degrade_variable(&vehicle->vehicle.thrust, degrade_rate, minimum);
}

static void vehicle_degrade_variable(real *variable, real degrade_rate, real minimum)
{
	match_assert(THIS_FILE, 735, variable!=NULL);

	if (ABS(*variable) < minimum)
	{
		*variable = 0.0f;
	}
	else
	{
		*variable *= degrade_rate;
	}
}

bool vehicle_calculate_aabb_phantom_bounds(long vehicle_index, real_rectangle3d *aabb)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	match_assert(THIS_FILE, 1419, vehicle_definition);
	s_havok_vehicle_physics_definition const *physics = &vehicle_definition->vehicle.physics;

	return havok_vehicle_physics_get_phantom_aabb(physics, aabb);
}

void vehicle_preprocess_node_orientations(long vehicle_index, c_static_flags<k_max_nodes_per_animation> const *node_mask, long node_orientation_count, real_orientation *node_orientations)
{
	node_preprocess_data preprocess_data;

	preprocess_data.node_orientation_count = node_orientation_count;
	preprocess_data.node_orientations = node_orientations;
	preprocess_data.node_mask = node_mask;
	vehicle_process_animation_channels(vehicle_index, vehicle_impulse_channel_node_preprocess_callback, &preprocess_data);
}

static void vehicle_impulse_channel_node_preprocess_callback(long vehicle_index, render_model_definition const *render_model, c_animation_channel *animation_channel, real scalar_x, real scalar_y, real blend_weight, void *user_data)
{
	node_preprocess_data *preprocess_data = (node_preprocess_data *)user_data;

	if (animation_channel->aiming_screen_attached())
	{
		animation_channel->apply_weighted_blend_screen_node_orientations(scalar_x, scalar_y, blend_weight, preprocess_data->node_mask, preprocess_data->node_orientation_count, preprocess_data->node_orientations, object_profile_record_animation_timing, vehicle_index);
	}
	else
	{
		animation_channel->apply_weighted_node_orientations_at_fractional_time(render_model, scalar_x, blend_weight, preprocess_data->node_mask, preprocess_data->node_orientation_count, preprocess_data->node_orientations, object_profile_record_animation_timing, vehicle_index);
	}
}

static void vehicle_process_animation_channels(long vehicle_index, void (*callback)(long, render_model_definition const *, c_animation_channel *, real, real, real, void *), void *user_data)
{
	match_assert(THIS_FILE, 1255, callback);

	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition const *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	match_assert(THIS_FILE, 1259, vehicle_definition);
	s_model_definition const *model_definition = model_definition_get(vehicle_definition->object.model.index);
	render_model_definition const *render_model = render_model_definition_get(model_definition->render_model.index);
	real_vector3d translational_velocity;

	object_get_velocities(vehicle_index, &translational_velocity, NULL);

	if (render_model && object_has_animation_manager(vehicle_index))
	{
		c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(vehicle_index, vehicle, &match_assert_return(THIS_FILE, 1269, vehicle)->object.animation_manager);
		c_animation_channel temp_channel;

		if (animation_manager->get_graph_tag_index() != vehicle->vehicle.last_known_animation_graph_index
			&& animation_manager->get_weapon_class_name() != NONE && animation_manager->get_weapon_type_name() != NONE)
		{
			vehicle->vehicle.last_known_animation_graph_index = animation_manager->get_graph_tag_index();
			vehicle->vehicle.steering_animation_id = animation_manager->find_parallel_impulse_animation_id(_string_id_current, _string_id_current, _string_id_steering);
			vehicle->vehicle.roll_animation_id = animation_manager->find_parallel_impulse_animation_id(_string_id_current, _string_id_current, _string_id_roll);
			vehicle->vehicle.throttle_animation_id = animation_manager->find_parallel_impulse_animation_id(_string_id_current, _string_id_current, _string_id_throttle);
			vehicle->vehicle.velocity_animation_id = animation_manager->find_parallel_impulse_animation_id(_string_id_current, _string_id_current, _string_id_velocity);
			vehicle->vehicle.wheel_animation_id = animation_manager->find_parallel_impulse_animation_id(_string_id_current, _string_id_current, _string_id_ground_speed);
			vehicle->vehicle.rear_wheel_animation_id = animation_manager->find_parallel_impulse_animation_id(_string_id_current, _string_id_current, _string_id_ground_speed_rear);

			for (long acceleration_axis_index = 0; acceleration_axis_index < k_vehicle_acceleration_axis_count; acceleration_axis_index++)
			{
				vehicle->vehicle.acceleration_animation_id[acceleration_axis_index] = animation_manager->find_acceleration_axis_animation(acceleration_axis_index);
			}
		}

		if (vehicle->vehicle.steering_animation_id.valid() && animation_manager->setup_animation_channel_by_index(&temp_channel, vehicle->vehicle.steering_animation_id, 0))
		{
			callback(vehicle_index, render_model, &temp_channel, vehicle->vehicle.turn, 0.0f, 1.0f, user_data);
		}

		if (vehicle->vehicle.roll_animation_id.valid() && animation_manager->setup_animation_channel_by_index(&temp_channel, vehicle->vehicle.roll_animation_id, 0))
		{
			real left_velocity = triple_product3d(&vehicle->object.up, &vehicle->object.forward, &translational_velocity);
			real roll_fraction = 0.5f * left_velocity / vehicle_definition->vehicle.speed.maximum_forward_speed + 0.5f;

			callback(vehicle_index, render_model, &temp_channel, roll_fraction, 0.0f, 1.0f, user_data);
		}

		if (vehicle->vehicle.throttle_animation_id.valid() && animation_manager->setup_animation_channel_by_index(&temp_channel, vehicle->vehicle.throttle_animation_id, 0))
		{
			real throttle_fraction = compute_fractional_value_between_limits(vehicle->vehicle.speed, vehicle_definition->vehicle.speed.maximum_forward_speed, vehicle_definition->vehicle.speed.maximum_reverse_speed);

			callback(vehicle_index, render_model, &temp_channel, throttle_fraction, 0.0f, 1.0f, user_data);
		}

		if (vehicle->vehicle.velocity_animation_id.valid() && animation_manager->setup_animation_channel_by_index(&temp_channel, vehicle->vehicle.velocity_animation_id, 0))
		{
			real forward_velocity = dot_product3d(&translational_velocity, &vehicle->object.forward);
			real velocity_fraction = compute_fractional_value_between_limits(forward_velocity, vehicle_definition->vehicle.speed.maximum_forward_speed, vehicle_definition->vehicle.speed.maximum_reverse_speed);

			callback(vehicle_index, render_model, &temp_channel, velocity_fraction, 0.0f, 1.0f, user_data);
		}

		if (vehicle->vehicle.wheel_animation_id.valid() && animation_manager->setup_animation_channel_by_index(&temp_channel, vehicle->vehicle.wheel_animation_id, 0))
		{
			real ground_speed_fraction = vehicle_definition->vehicle.wheel_circumference > 0.0f ? vehicle->vehicle.wheel / vehicle_definition->vehicle.wheel_circumference : 0.0f;

			callback(vehicle_index, render_model, &temp_channel, ground_speed_fraction, 0.0f, 1.0f, user_data);
		}

		if (vehicle->vehicle.rear_wheel_animation_id.valid() && animation_manager->setup_animation_channel_by_index(&temp_channel, vehicle->vehicle.rear_wheel_animation_id, 0))
		{
			real ground_speed_fraction = vehicle_definition->vehicle.wheel_circumference > 0.0f ? vehicle->vehicle.rear_wheel / vehicle_definition->vehicle.wheel_circumference : 0.0f;

			callback(vehicle_index, render_model, &temp_channel, ground_speed_fraction, 0.0f, 1.0f, user_data);
		}

		{
			suspension_animation_iterator iterator;
			c_animation_channel temp_channel2;

			while (animation_manager->find_next_vehicle_suspension(&iterator))
			{
				if (animation_manager->setup_animation_channel_from_vehicle_suspension_iterator(&temp_channel2, &iterator))
				{
					match_assert(THIS_FILE, 1374, iterator.suspension_index>=0 && iterator.suspension_index<MAXIMUM_NUMBER_OF_SUSPENSION_ANIMATIONS);

					real suspension_fraction = dequantize_byte_to_real(0.0f, 1.0f, vehicle->vehicle.suspension[iterator.suspension_index]);

					callback(vehicle_index, render_model, &temp_channel2, suspension_fraction, 0.0f, 1.0f, user_data);
				}
			}
		}

		for (long acceleration_axis_index = 0; acceleration_axis_index < k_vehicle_acceleration_axis_count; acceleration_axis_index++)
		{
			if (vehicle->vehicle.acceleration_animation_id[acceleration_axis_index].valid())
			{
				real acceleration_scale = vehicle->unit.seat_acceleration.n[acceleration_axis_index];

				acceleration_scale = (acceleration_scale * 0.5f) + 0.5f;
				acceleration_scale = PIN(acceleration_scale, 0.0f, 1.0f);
				if (animation_manager->setup_animation_channel_by_index(&temp_channel, vehicle->vehicle.acceleration_animation_id[acceleration_axis_index], 0))
				{
					callback(vehicle_index, render_model, &temp_channel, acceleration_scale, 0.0f, 1.0f, user_data);
				}
			}
		}
	}
}

static real compute_fractional_value_between_limits(real value, real maximum, real minimum)
{
	real fraction = 0.5f;

	if (value > 0.0f)
	{
		if (maximum > 0.0f)
		{
			fraction = (0.5f * value / maximum) + 0.5f;
		}
	}
	else if (minimum > 0.0f)
	{
		fraction = (0.5f * value / minimum) + 0.5f;
	}

	return PIN(fraction, 0.0f, 1.0f);
}

void vehicle_render_debug_animation_channels(long vehicle_index, char *string, long string_size)
{
	debug_output_data output_data;

	output_data.string = string;
	output_data.string_size = string_size;
	vehicle_process_animation_channels(vehicle_index, vehicle_impulse_channel_render_debug_callback, &output_data);
}

static void vehicle_impulse_channel_render_debug_callback(long vehicle_index, render_model_definition const *render_model, c_animation_channel *animation_channel, real scalar_x, real scalar_y, real blend_weight, void *user_data)
{
	debug_output_data *output = (debug_output_data *)user_data;
	string_id impulse_name = animation_channel->get_impulse_name();

	if (animation_channel->aiming_screen_attached())
	{
		csnzappendf(output->string, output->string_size, "%s (y:%.02f, p:%.02f) \r\n", string_id_get_string_const(impulse_name), scalar_x, scalar_y);
	}
	else
	{
		csnzappendf(output->string, output->string_size, "%s (t:%.02f) \r\n", string_id_get_string_const(impulse_name), scalar_x);
	}
}

bool vehicle_causes_collision_damage(long vehicle_index)
{
	vehicle_datum const *vehicle = vehicle_get(vehicle_index);
	vehicle_definition const *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	match_assert(THIS_FILE, 1464, vehicle_definition);

	return vehicle_definition->vehicle.flags.test(_vehicle_causes_collision_damage_bit);
}

bool vehicle_build_update(long vehicle_index, void *buffer, short *offset, short size)
{
	return true;
}

bool vehicle_parse_update(long vehicle_index, void *buffer, short *offset, short size)
{
	return true;
}

void vehicle_hover(long vehicle_index, bool hover_flag)
{
	if (vehicle_index != NONE)
	{
		vehicle_datum *vehicle = vehicle_get(vehicle_index);
		bool old_hover_flag = vehicle->vehicle.flags.test(_vehicle_hovering_bit);

		vehicle->vehicle.flags.set(_vehicle_hovering_bit, hover_flag);
		if (old_hover_flag != hover_flag && vehicle->object.havok_component_index != NONE)
		{
			c_havok_component *havok_component = havok_component_get(vehicle->object.havok_component_index);
			bool was_connected_to_world = havok_component->is_connected_to_world();

			if (was_connected_to_world)
			{
				havok_component->disconnect_from_havok_world();
			}
			havok_component->clear_rigid_bodies();
			havok_component_construct_rigid_bodies(vehicle->object.havok_component_index);
			if (was_connected_to_world)
			{
				havok_component->connect_to_havok_world();
			}
		}
	}
}

void vehicle_render_debug(long vehicle_index)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition const *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	s_havok_vehicle_physics_instance physics_instance;

	if (debug_objects_vehicle_physics && vehicle->object.parent_object_index == NONE)
	{
		char text_buffer[1024];
		real_point3d text_point;
		real_argb_color const *color = NULL;

		if (havok_vehicle_physics_instance_new(&physics_instance, vehicle_index))
		{
			havok_vehicle_physics_render_debug(&physics_instance);
			if (vehicle_definition->vehicle.physics.friction_points.count > 0 && vehicle_definition->vehicle.engine_max_angular_velocity > _valid_real_epsilon)
			{
				real engine_speed = vehicle->vehicle.engine_angular_velocity / vehicle_definition->vehicle.engine_max_angular_velocity;
				long const max_ticks = 20;
				long ticks = (long)PIN(engine_speed * max_ticks, 0.0f, max_ticks);
				long ticks_over = (long)PIN(engine_speed * max_ticks - max_ticks, 0.0f, max_ticks);

				csnzprintf(text_buffer, sizeof(text_buffer), "gear %d %s%s%s",
					vehicle->vehicle.gear,
					"********************" + max_ticks - ticks,
					"--------------------" + ticks,
					"^^^^^^^^^^^^^^^^^^^^" + max_ticks - ticks_over);
				color = ticks_over == 0 ? global_real_argb_blue : global_real_argb_red;
			}
			else
			{
				csstrnzcpy(text_buffer, "", sizeof(text_buffer));
				color = global_real_argb_blue;
			}
		}
		else
		{
			csstrnzcpy(text_buffer, "invalid vehicle!!! read your debug.txt", sizeof(text_buffer));
			color = global_real_argb_red;
		}

		object_get_origin(vehicle_index, &text_point);
		render_debug_string_at_point(&text_point, text_buffer, color);
	}
}

void vehicle_find_pathfinding_location(long vehicle_index, long *surface_index_ref, long *sector_index_ref, real_point3d *pathfinding_point_ref, long *object_index_ref, unsigned long *bsp_reference_ref)
{
	profile_enter(profile_section_vehicle_find_pathfinding_location);

	bool success = false;
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition const *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	match_assert(THIS_FILE, 1624, vehicle_definition);

	switch (vehicle_definition->vehicle.type)
	{
	case _vehicle_type_human_tank:
	case _vehicle_type_human_jeep:
	case _vehicle_type_alien_scout:
	case _vehicle_type_turret:
	{
		long current_time = game_time_get();

		if (current_time > vehicle->vehicle.last_pathfinding_attempt_time)
		{
			collision_result result;
			real_point3d collision_origin;
			real_vector3d collision_vector;
			bool collided;

			vehicle->vehicle.last_pathfinding_attempt_time = current_time;
			object_get_origin(vehicle_index, &collision_origin);
			point_from_line3d(&collision_origin, global_up3d, 0.4f, &collision_origin);
			scale_vector3d(global_down3d, 2.0f, &collision_vector);

			collision_log_begin_user(THIS_FILE, 1648, _collision_user_ai_path);
#ifndef TAG_BUILD
			collided = collision_test_vector(_collision_test_pathfinding_flags, &collision_origin, &collision_vector, NONE, NONE, &result);
#else
			collided = true;
#endif
			collision_log_end_user(THIS_FILE, 1654);

			if (collided)
			{
				vehicle->vehicle.pathfinding_point = result.point;
				vehicle->vehicle.pathfinding_surface_index = result.surface_index;
				vehicle->vehicle.pathfinding_object_index = result.object_index;
				vehicle->vehicle.pathfinding_bsp_reference = result.bsp_reference;
				if (result.surface_index != NONE)
				{
#ifndef TAG_BUILD
					vehicle->vehicle.pathfinding_sector_index = collision_surface_get_sector(result.surface_index, result.instanced_geometry_instance_index, result.object_index, result.bsp_reference, &result.point);
#endif
				}
				else
				{
					vehicle->vehicle.pathfinding_sector_index = NONE;
				}
				success = true;
			}
		}
		else
		{
			success = true;
		}
		break;
	}
	}

	if (success)
	{
		if (pathfinding_point_ref)
		{
			*pathfinding_point_ref = vehicle->vehicle.pathfinding_point;
		}
		if (surface_index_ref)
		{
			*surface_index_ref = vehicle->vehicle.pathfinding_surface_index;
		}
		if (object_index_ref)
		{
			*object_index_ref = vehicle->vehicle.pathfinding_object_index;
		}
		if (bsp_reference_ref)
		{
			*bsp_reference_ref = vehicle->vehicle.pathfinding_bsp_reference;
		}
		if (sector_index_ref)
		{
			*sector_index_ref = vehicle->vehicle.pathfinding_sector_index;
		}
	}
	else
	{
		if (pathfinding_point_ref)
		{
			object_get_origin(vehicle_index, pathfinding_point_ref);
		}
		if (surface_index_ref)
		{
			*surface_index_ref = NONE;
		}
		if (object_index_ref)
		{
			*object_index_ref = NONE;
		}
		if (sector_index_ref)
		{
			*sector_index_ref = NONE;
		}
		if (bsp_reference_ref)
		{
			*bsp_reference_ref = NONE;
		}
	}

	profile_exit(profile_section_vehicle_find_pathfinding_location);
}

bool vehicle_can_be_teleported(long vehicle_index)
{
	vehicle_datum const *vehicle = vehicle_get(vehicle_index);
	vehicle_definition const *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	bool can_be_teleported = false;

	match_assert(THIS_FILE, 1717, vehicle_definition);

	if (vehicle_definition->vehicle.type != _vehicle_type_turret)
	{
		can_be_teleported = true;
	}

	return can_be_teleported;
}

bool vehicle_physics_disabled(long vehicle_index)
{
	vehicle_datum const *vehicle = vehicle_get(vehicle_index);
	vehicle_definition const *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	bool physics_disabled = false;

	if (vehicle->object.damage_flags.test(_object_dead_bit))
	{
		match_assert(THIS_FILE, 1736, vehicle_definition);

		if (vehicle_definition->vehicle.type == _vehicle_type_alien_scout && vehicle_definition->vehicle.specific_type == _vehicle_specific_type_ghost)
		{
			physics_disabled = true;
		}
		else if (vehicle_definition->vehicle.type == _vehicle_type_alien_fighter)
		{
			physics_disabled = true;
		}
	}

	return physics_disabled;
}

void vehicle_enable_ghost_effects(bool enable)
{
	g_enable_ghost_effects = enable;
}

static void update_hover_physics(long vehicle_index, s_havok_vehicle_physics_instance *instance)
{
}

static void update_human_tank_physics(long vehicle_index, s_havok_vehicle_physics_instance *instance)
{
	real dt = game_tick_length();
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	match_assert(THIS_FILE, 2154, vehicle_definition);
	real throttle = magnitude3d(&vehicle->unit.throttle);
	real maximum_slide = FLOOR(vehicle_definition->vehicle.slide.maximum_forward_speed, _valid_real_epsilon);
	real slide_fraction = vehicle->vehicle.slide / maximum_slide;

	vehicle_update_engine(vehicle_index, MIN(throttle, 1.0f), vehicle_engine_get_desired_gear(vehicle_index, MIN(throttle, 1.0f)));

	real wheel_ground_speed = vehicle_get_wheel_ground_speed(vehicle_index, vehicle->vehicle.gear);
	real unsigned_wheel_ground_speed = ABS(wheel_ground_speed);
	real left_tread_speed = (1.0f - ABS(slide_fraction)) * wheel_ground_speed - unsigned_wheel_ground_speed * slide_fraction;
	real right_tread_speed = (1.0f - ABS(slide_fraction)) * wheel_ground_speed + unsigned_wheel_ground_speed * slide_fraction;

	for (long friction_point_index = 0; friction_point_index < instance->physics->friction_points.count; friction_point_index++)
	{
		instance->friction_points[friction_point_index].ground_friction_velocity = (friction_point_index & 1) ? right_tread_speed : left_tread_speed;
	}

	vehicle->vehicle.left_tread += left_tread_speed * dt;
	vehicle->vehicle.left_tread = vehicle_definition->vehicle.wheel_circumference > _valid_real_epsilon ?
		fmod(vehicle->vehicle.left_tread > 0.0f ? vehicle->vehicle.left_tread : vehicle_definition->vehicle.wheel_circumference + vehicle->vehicle.left_tread, vehicle_definition->vehicle.wheel_circumference) :
		0.0f;
	vehicle->vehicle.right_tread += right_tread_speed * dt;
	vehicle->vehicle.right_tread = vehicle_definition->vehicle.wheel_circumference > _valid_real_epsilon ?
		fmod(vehicle->vehicle.right_tread > 0.0f ? vehicle->vehicle.right_tread : vehicle_definition->vehicle.wheel_circumference + vehicle->vehicle.right_tread, vehicle_definition->vehicle.wheel_circumference) :
		0.0f;

	havok_vehicle_physics_update(vehicle_index, instance, vehicle_calculate_stopping_fraction(vehicle_index), NULL, NULL);
	vehicle_post_physics_update_engine(vehicle_index, instance);
	vehicle_update_stopping_fraction(vehicle_index);
}

static short vehicle_engine_get_desired_gear(long vehicle_index, real input_throttle)
{
	vehicle_datum const *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	match_assert(THIS_FILE, 1918, vehicle_definition);
	bool is_braking = is_vehicle_braking(vehicle_index);
	short desired_gear = vehicle->vehicle.gear;

	if (vehicle_definition->vehicle.engine_max_angular_velocity >= _valid_real_epsilon)
	{
		real const throttle = is_braking ? 0.0f : input_throttle;
		real const angular_velocity = vehicle->vehicle.engine_angular_velocity;
		real angular_velocity_scale = PIN(angular_velocity / vehicle_definition->vehicle.engine_max_angular_velocity, 0.0f, 1.0f);

		if (throttle == 0.0f)
		{
			real const k_ghost_ride_time = 1.0f;

			if (angular_velocity < 0.25f * vehicle_definition->vehicle.engine_max_angular_velocity ||
				(vehicle->unit.motion_control_unit_index == NONE && game_ticks_to_seconds(vehicle->vehicle.ticks_in_gear) > k_ghost_ride_time))
			{
				desired_gear = _vehicle_gear_parking;
			}
		}
		else if (vehicle_definition->vehicle.type == _vehicle_type_human_jeep)
		{
			if (throttle < 0.0f)
			{
				if (!is_braking)
				{
					desired_gear = _vehicle_gear_reverse;
				}
			}
			else
			{
				match_assert(THIS_FILE, 1952, throttle>0.0f);

				if (vehicle->vehicle.gear < _vehicle_gear_1st)
				{
					if (!is_braking)
					{
						desired_gear = _vehicle_gear_1st;
					}
				}
				else
				{
					s_vehicle_gear const *vehicle_gear = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1963, vehicle_definition)->vehicle.gears, vehicle->vehicle.gear, s_vehicle_gear);

					if (game_ticks_to_seconds(vehicle->vehicle.ticks_above_shift_threshold) > vehicle_gear->minimum_time_above_threshold_to_upshift &&
						throttle >= angular_velocity_scale &&
						angular_velocity_scale > vehicle_gear->up_shift_engine_scale)
					{
						match_assert(THIS_FILE, 1969, vehicle->vehicle.gear>=_vehicle_gear_1st);
						desired_gear = (short)PIN(vehicle->vehicle.gear + 1, _vehicle_gear_1st, vehicle_definition->vehicle.gears.count - 1);
					}

					if (game_ticks_to_seconds(vehicle->vehicle.ticks_below_shift_threshold) > vehicle_gear->minimum_time_below_threshold_to_downshift &&
						angular_velocity_scale < vehicle_gear->down_shift_engine_scale)
					{
						match_assert(THIS_FILE, 1978, vehicle->vehicle.gear>=_vehicle_gear_1st);
						desired_gear = (short)(desired_gear <= _vehicle_gear_reverse ? _vehicle_gear_1st : PIN(vehicle->vehicle.gear - 1, _vehicle_gear_1st, vehicle_definition->vehicle.gears.count - 1));
					}
				}
			}
		}
	}

	return desired_gear;
}

static void vehicle_update_engine(long vehicle_index, real input_throttle, short desired_gear)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	match_assert(THIS_FILE, 1998, vehicle_definition);

	if (vehicle_definition->vehicle.engine_max_angular_velocity > _valid_real_epsilon)
	{
		bool const clutching = vehicle->vehicle.clutch_in_ticks != 0;
		real throttle = clutching || is_vehicle_braking(vehicle_index) ? 0.0f : input_throttle;
		real gear_ratio = vehicle_get_gear_ratio(vehicle_index, vehicle->vehicle.gear);
		real angular_velocity = PIN(vehicle->vehicle.engine_angular_velocity, -0.5f * vehicle_definition->vehicle.engine_max_angular_velocity, 1.5f * vehicle_definition->vehicle.engine_max_angular_velocity);
		real angular_velocity_scale = angular_velocity / vehicle_definition->vehicle.engine_max_angular_velocity;
		bool switching_transmission_direction = desired_gear != _vehicle_gear_none && (desired_gear >= _vehicle_gear_1st) != (vehicle->vehicle.gear >= _vehicle_gear_1st) ? true : false;

		vehicle->vehicle.cruising_to_loaded_transition += (throttle - angular_velocity_scale) * (game_tick_length() / 0.022f);
		vehicle->vehicle.cruising_to_loaded_transition = PIN(vehicle->vehicle.cruising_to_loaded_transition, 0.0f, 1.0f);

		if (switching_transmission_direction || (vehicle->vehicle.gear == _vehicle_gear_parking && desired_gear != vehicle->vehicle.gear))
		{
			vehicle->vehicle.gear = (char)desired_gear;
			vehicle->vehicle.desired_gear = _vehicle_gear_none;
			vehicle->vehicle.ticks_in_gear = 0;
			vehicle->vehicle.ticks_above_shift_threshold = 0;
			vehicle->vehicle.ticks_below_shift_threshold = 0;
			vehicle->vehicle.clutch_in_ticks = 0;
		}
		else if (vehicle->vehicle.desired_gear != _vehicle_gear_none || desired_gear != vehicle->vehicle.gear)
		{
			long clutch_shift_ticks = real_to_long_chop(game_tick_rate() * 0.05f);

			clutch_shift_ticks = MAX(clutch_shift_ticks, 1);
			if (vehicle->vehicle.clutch_in_ticks == 0)
			{
				vehicle->vehicle.desired_gear = (char)desired_gear;
				vehicle->vehicle.clutch_in_ticks = 1;
			}
			else if (vehicle->vehicle.clutch_in_ticks == clutch_shift_ticks)
			{
				match_assert(THIS_FILE, 2036, vehicle->vehicle.desired_gear != _vehicle_gear_none);
				vehicle->vehicle.gear = vehicle->vehicle.desired_gear;
				vehicle->vehicle.desired_gear = _vehicle_gear_none;
				vehicle->vehicle.ticks_in_gear = 0;
				vehicle->vehicle.ticks_above_shift_threshold = 0;
				vehicle->vehicle.ticks_below_shift_threshold = 0;
				vehicle->vehicle.clutch_in_ticks = 0;
			}
			else
			{
				match_assert(THIS_FILE, 2046, IN_RANGE(vehicle->vehicle.clutch_in_ticks, 0, clutch_shift_ticks - 1));
				vehicle->vehicle.clutch_in_ticks++;
			}
		}
		else
		{
			vehicle->vehicle.clutch_in_ticks = 0;
			vehicle->vehicle.ticks_in_gear = MIN(vehicle->vehicle.ticks_in_gear + 1, UNSIGNED_CHAR_MAX);
			if (vehicle->vehicle.gear >= _vehicle_gear_reverse)
			{
				s_vehicle_gear const *vehicle_gear = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2057, vehicle_definition)->vehicle.gears, vehicle->vehicle.gear, s_vehicle_gear);
				match_assert(THIS_FILE, 2059, vehicle_gear);

				if (angular_velocity_scale > vehicle_gear->up_shift_engine_scale)
				{
					vehicle->vehicle.ticks_above_shift_threshold = MIN(vehicle->vehicle.ticks_above_shift_threshold + 1, UNSIGNED_CHAR_MAX);
				}
				else
				{
					vehicle->vehicle.ticks_above_shift_threshold = 0;
				}

				if (angular_velocity_scale < vehicle_gear->down_shift_engine_scale)
				{
					vehicle->vehicle.ticks_below_shift_threshold = MIN(vehicle->vehicle.ticks_below_shift_threshold + 1, UNSIGNED_CHAR_MAX);
				}
				else
				{
					vehicle->vehicle.ticks_below_shift_threshold = 0;
				}
			}
		}

		if (vehicle->vehicle.gear >= _vehicle_gear_reverse)
		{
			match_assert(THIS_FILE, 2083, vehicle_definition->vehicle.engine_moment > _real_epsilon);

			real engine_torque = vehicle_get_torque_from_angular_velocity(vehicle_index, vehicle->vehicle.gear, vehicle->vehicle.engine_angular_velocity, throttle);
			real ground_torque = gear_ratio * vehicle->vehicle.torque_from_wheels;
			real delta_angular_velocity = (engine_torque + ground_torque) / vehicle_definition->vehicle.engine_moment * game_tick_length();

			vehicle->vehicle.engine_angular_velocity += delta_angular_velocity;
			vehicle->vehicle.engine_angular_velocity = PIN(vehicle->vehicle.engine_angular_velocity, 0.05f * vehicle_definition->vehicle.engine_max_angular_velocity, 1.3f * vehicle_definition->vehicle.engine_max_angular_velocity);
		}
		else
		{
			vehicle->vehicle.engine_angular_velocity *= 0.95f;
		}
	}
}

static real vehicle_get_gear_ratio(long vehicle_index, short gear)
{
	vehicle_datum const *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	real gear_ratio = 0.0f;

	switch (gear)
	{
	case _vehicle_gear_parking:
		gear_ratio = 0.0f;
		break;
	default:
	{
		match_assert(THIS_FILE, 1807, vehicle_definition);
		s_vehicle_gear const *gear_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1808, vehicle_definition)->vehicle.gears, gear, s_vehicle_gear);
		match_assert(THIS_FILE, 1809, gear_definition);

		gear_ratio = gear_definition->gear_ratio;
	}
	}

	return gear_ratio;
}

static real vehicle_get_torque_from_angular_velocity(long vehicle_index, short gear, real angular_velocity, real throttle)
{
	vehicle_datum const *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	match_assert(THIS_FILE, 1827, vehicle_definition);
	s_vehicle_gear const *vehicle_gear = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1829, vehicle_definition)->vehicle.gears, gear, s_vehicle_gear);
	real loading_torque = vehicle_get_torque_from_torque_curve_definition(vehicle_index, angular_velocity, &vehicle_gear->loaded);
	real cruising_torque = vehicle_get_torque_from_torque_curve_definition(vehicle_index, angular_velocity, &vehicle_gear->cruising);
	real torque = 0.0f;

	match_assert(THIS_FILE, 1835, IN_RANGE(vehicle->vehicle.cruising_to_loaded_transition, 0.0f, 1.0f));
	torque = (1.0f - vehicle->vehicle.cruising_to_loaded_transition) * cruising_torque + vehicle->vehicle.cruising_to_loaded_transition * loading_torque;

	return torque;
}

static real vehicle_get_torque_from_torque_curve_definition(long vehicle_index, real angular_velocity, s_toruqe_curve const *torque_definition)
{
	match_assert(THIS_FILE, 1847, torque_definition != NULL);

	vehicle_datum const *vehicle = vehicle_get(vehicle_index);
	vehicle_definition const *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	match_assert(THIS_FILE, 1851, vehicle_definition);
	real angular_velocity_of_peak_torque = FLOOR(torque_definition->peak_torque_scale, _valid_real_epsilon) * vehicle_definition->vehicle.engine_max_angular_velocity;
	real torque = 0.0f;

	if (angular_velocity < angular_velocity_of_peak_torque)
	{
		if (angular_velocity_of_peak_torque > _valid_real_epsilon)
		{
			real m = (torque_definition->max_torque - torque_definition->min_torque) / (angular_velocity_of_peak_torque - 0.0f);
			real b = torque_definition->min_torque;

			torque = m * angular_velocity + b;
		}
		else
		{
			torque = 0.0f;
		}
	}
	else if (angular_velocity >= vehicle_definition->vehicle.engine_max_angular_velocity)
	{
		real m = (torque_definition->torque_at_2x_max_angular_velocity - torque_definition->torque_at_max_angular_velocity) / vehicle_definition->vehicle.engine_max_angular_velocity;
		real b = torque_definition->torque_at_max_angular_velocity - m * vehicle_definition->vehicle.engine_max_angular_velocity;

		torque = m * angular_velocity + b;
	}
	else if (ABS(vehicle_definition->vehicle.engine_max_angular_velocity - angular_velocity_of_peak_torque) > _real_epsilon)
	{
		real m = (torque_definition->torque_at_max_angular_velocity - torque_definition->max_torque) / (vehicle_definition->vehicle.engine_max_angular_velocity - angular_velocity_of_peak_torque);
		real b = torque_definition->max_torque - angular_velocity_of_peak_torque * m;

		if (ABS(torque_definition->max_torque) > _valid_real_epsilon)
		{
			real range = torque_definition->max_torque;
			real scale = (m * angular_velocity + b) / range;

			if (IN_RANGE(scale, 0.0f, 1.0f))
			{
				scale = power(scale, torque_definition->past_peak_torque_exponent);
			}
			torque = scale * range;
		}
		else
		{
			torque = 0.0f;
		}
	}
	else
	{
		torque = 0.0f;
	}

	return torque;
}

static void vehicle_post_physics_update_engine(long vehicle_index, s_havok_vehicle_physics_instance *instance)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	bool on_ground = false;

	vehicle->vehicle.torque_from_wheels = instance->wheel_total_frictional_torque;
	for (long friction_point_index = 0; friction_point_index < instance->physics->friction_points.count; friction_point_index++)
	{
		if (instance->friction_points[friction_point_index].on_ground)
		{
			on_ground = true;
			break;
		}
	}

	if (!on_ground)
	{
		vehicle->vehicle.ticks_above_shift_threshold = 0;
	}
}

static real vehicle_get_wheel_ground_speed(long vehicle_index, short gear)
{
	vehicle_datum const *vehicle = vehicle_get(vehicle_index);
	real speed = gear == _vehicle_gear_parking ? 0.0f : vehicle_get_gear_ratio(vehicle_index, gear) * vehicle->vehicle.engine_angular_velocity;

	return speed;
}

static void update_human_jeep_physics(long vehicle_index, s_havok_vehicle_physics_instance *instance)
{
	real dt = game_tick_length();
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition const *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	real half_angle = 0.5f * vehicle->vehicle.turn;
	real cosine_half_angle = cosine(half_angle);
	real sine_half_angle = sine(half_angle);

	update_vehicle_braking(vehicle_index);

	bool is_braking = is_vehicle_braking(vehicle_index);

	vehicle_update_engine(vehicle_index, ABS(vehicle->unit.throttle.i), vehicle_engine_get_desired_gear(vehicle_index, vehicle->unit.throttle.i));

	real wheel_ground_speed = is_braking ? 0.0f : vehicle_get_wheel_ground_speed(vehicle_index, vehicle->vehicle.gear);

	for (long friction_point_index = 0; friction_point_index < instance->physics->friction_points.count; friction_point_index++)
	{
		s_friction_point_definition const *friction_point_definition = TAG_BLOCK_GET_ELEMENT(&instance->physics->friction_points, friction_point_index, s_friction_point_definition);
		bool front_turning = friction_point_definition->flags.test(_friction_point_front_turning_bit);
		bool rear_turning = friction_point_definition->flags.test(_friction_point_rear_turning_bit);
		real_quaternion rotation;

		instance->friction_points[friction_point_index].ground_friction_velocity = wheel_ground_speed;
		if (is_braking)
		{
			instance->friction_points[friction_point_index].braking = true;
		}

		if (front_turning)
		{
			set_real_quaternion(&rotation, 0.0f, 0.0f, sine_half_angle, cosine_half_angle);
			matrix4x3_rotation_from_quaternion(&instance->friction_points[friction_point_index].rotation_matrix, &rotation);
			matrix4x3_multiply(&instance->world_matrix, &instance->friction_points[friction_point_index].rotation_matrix, &instance->friction_points[friction_point_index].rotation_matrix);
		}
		else if (rear_turning)
		{
			set_real_quaternion(&rotation, 0.0f, 0.0f, -sine_half_angle, cosine_half_angle);
			matrix4x3_rotation_from_quaternion(&instance->friction_points[friction_point_index].rotation_matrix, &rotation);
			matrix4x3_multiply(&instance->world_matrix, &instance->friction_points[friction_point_index].rotation_matrix, &instance->friction_points[friction_point_index].rotation_matrix);
		}
		else
		{
			instance->friction_points[friction_point_index].rotation_matrix.matrix3x3 = instance->world_matrix.matrix3x3;
		}
	}

	havok_vehicle_physics_update(vehicle_index, instance, vehicle_calculate_stopping_fraction(vehicle_index), NULL, NULL);
	vehicle_post_physics_update_engine(vehicle_index, instance);
	vehicle_update_stopping_fraction(vehicle_index);

	vehicle->vehicle.wheel += wheel_ground_speed * dt;
	vehicle->vehicle.wheel = vehicle_definition->vehicle.wheel_circumference > _valid_real_epsilon ? fmod(vehicle->vehicle.wheel, vehicle_definition->vehicle.wheel_circumference) : 0.0f;
	if (vehicle->vehicle.wheel < 0.0f)
	{
		vehicle->vehicle.wheel += vehicle_definition->vehicle.wheel_circumference;
	}

	if (!vehicle->vehicle.flags.test(_vehicle_control_e_brake_bit))
	{
		vehicle->vehicle.rear_wheel += wheel_ground_speed * dt;
		vehicle->vehicle.rear_wheel = vehicle_definition->vehicle.wheel_circumference > _valid_real_epsilon ? fmod(vehicle->vehicle.rear_wheel, vehicle_definition->vehicle.wheel_circumference) : 0.0f;
		if (vehicle->vehicle.rear_wheel < 0.0f)
		{
			vehicle->vehicle.rear_wheel += vehicle_definition->vehicle.wheel_circumference;
		}
	}
}

static void update_human_boat_physics(long vehicle_index, s_havok_vehicle_physics_instance *instance)
{
	match_unreachable(THIS_FILE, 2259);
}

static void update_human_plane_physics(long vehicle_index, s_havok_vehicle_physics_instance *instance)
{
	real const dt = game_tick_length();
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	match_assert(THIS_FILE, 2345, vehicle_definition);
	real const thrust_scale = vehicle_definition->vehicle.thrust_scale;
	real const boost_power = vehicle->vehicle.flags.test(_vehicle_control_boost_bit) ?
		1.0f + (unit_compute_boost_fraction(vehicle_index) * (vehicle_definition->unit.boost_peak_power - 1.0f)) :
		1.0f;
	real const maximum_forward_speed = vehicle_definition->vehicle.speed.maximum_forward_speed * boost_power;
	real_vector3d desired_up;
	real_vector3d desired_left;
	real_vector3d left;
	real_vector3d magic_force;
	real_vector3d magic_torque;
	real_vector3d const *desired_forward = &vehicle->unit.desired_facing_vector;
	real_vector3d thrust;
	real_vector3d translational_velocity;
	real_vector3d linear_velocity;

	object_get_velocities(vehicle_index, &translational_velocity, &linear_velocity);

	if (vehicle->unit.flags.test(_unit_crouching_bit))
	{
		vehicle->unit.throttle.k = -1.0f;
	}
	else if (TEST_BIT_64(vehicle->unit.control_flags, _unit_control_jump_bit))
	{
		vehicle->unit.throttle.k = 1.0f;
	}

	physics_variable_speed_update_seek(
		&vehicle->vehicle.hover,
		&vehicle_definition->vehicle.slide,
		physics_variable_speed_from_fraction(&vehicle_definition->vehicle.speed, vehicle->unit.throttle.k),
		1.0f,
		dt);

	thrust.i = PIN(vehicle->vehicle.speed * boost_power, -maximum_forward_speed, maximum_forward_speed) / maximum_forward_speed;
	thrust.j = PIN(vehicle->vehicle.slide, -maximum_forward_speed, maximum_forward_speed) / maximum_forward_speed;
	thrust.k = PIN(vehicle->vehicle.hover, -maximum_forward_speed, maximum_forward_speed) / maximum_forward_speed;
	multiply_vectors3d(&thrust, &thrust, &thrust);
	scale_vector3d(&thrust, vehicle->unit.seat_power[_powered_seat_driver], &thrust);

	set_real_vector3d(
		&desired_up,
		-desired_forward->i * desired_forward->k,
		-desired_forward->j * desired_forward->k,
		1.0f - desired_forward->k * desired_forward->k);
	if (normalize3d(&desired_up) == 0.0f)
	{
		set_real_vector3d(&desired_up, 1.0f, 0.0f, 0.0f);
	}

	cross_product3d(&desired_up, desired_forward, &desired_left);
	cross_product3d(&vehicle->object.up, &vehicle->object.forward, &left);

	{
		real const velocity_dot_forward = dot_product3d(&translational_velocity, desired_forward);
		real const velocity_dot_up = dot_product3d(&translational_velocity, &desired_up);
		real const velocity_dot_left = dot_product3d(&translational_velocity, &desired_left);
		real const thrust_force_i = thrust.i * thrust_scale * instance->mass * (vehicle->vehicle.speed * boost_power - velocity_dot_forward);
		real const thrust_force_j = thrust.j * thrust_scale * instance->mass * (vehicle->vehicle.slide - velocity_dot_left);
		real thrust_force_k = thrust.k * thrust_scale * instance->mass * (vehicle->vehicle.hover - velocity_dot_up);

		magic_force.i = thrust_force_i * desired_forward->i + thrust_force_j * desired_left.i + thrust_force_k * desired_up.i;
		magic_force.j = thrust_force_i * desired_forward->j + thrust_force_j * desired_left.j + thrust_force_k * desired_up.j;
		magic_force.k = thrust_force_i * desired_forward->k + thrust_force_j * desired_left.k + thrust_force_k * desired_up.k;

		static real air_friction_force_scale = game_tick_rate() * 0.1f;

		if (vehicle->vehicle.speed == 0.0f)
		{
			real_vector3d deceleration_force;
			real const direction = velocity_dot_forward > 0.0f ? 1.0f : -1.0f;
			real abs_velocity_dot_forward = ABS(velocity_dot_forward);
			real deceleration = -direction * vehicle_definition->vehicle.air_friction_deceleration_scale * thrust_scale *
				ABS(vehicle_definition->vehicle.speed.deceleration);

			deceleration = PIN(
				deceleration,
				-abs_velocity_dot_forward * air_friction_force_scale,
				abs_velocity_dot_forward * air_friction_force_scale);
			scale_vector3d(desired_forward, deceleration * instance->mass, &deceleration_force);
			add_vectors3d(&magic_force, &deceleration_force, &magic_force);
		}

		if (vehicle->vehicle.slide == 0.0f)
		{
			real_vector3d deceleration_force;
			real const direction = velocity_dot_left > 0.0f ? 1.0f : -1.0f;
			real abs_velocity_dot_left = ABS(velocity_dot_left);
			real deceleration = -direction * vehicle_definition->vehicle.air_friction_deceleration_scale *
				ABS(vehicle_definition->vehicle.slide.deceleration);

			deceleration = PIN(
				deceleration,
				-abs_velocity_dot_left * air_friction_force_scale,
				abs_velocity_dot_left * air_friction_force_scale);
			scale_vector3d(&desired_left, deceleration * instance->mass, &deceleration_force);
			add_vectors3d(&magic_force, &deceleration_force, &magic_force);
		}

		if (vehicle->vehicle.hover == 0.0f)
		{
			real_vector3d deceleration_force;
			real const direction = velocity_dot_up > 0.0f ? 1.0f : -1.0f;
			real abs_velocity_dot_up = ABS(velocity_dot_up);
			real deceleration = -direction * vehicle_definition->vehicle.air_friction_deceleration_scale *
				ABS(vehicle_definition->vehicle.slide.deceleration);

			deceleration = PIN(
				deceleration,
				-abs_velocity_dot_up * air_friction_force_scale,
				abs_velocity_dot_up * air_friction_force_scale);
			scale_vector3d(&desired_up, deceleration * instance->mass, &deceleration_force);
			add_vectors3d(&magic_force, &deceleration_force, &magic_force);
		}
	}

	{
		real const torque_scale = 15.0f * vehicle_definition->vehicle.flying_torque_scale;
		real const k_slide_roll_dominance_threshold = 0.075f;
		real const k_slide_to_roll_factor = -0.25f;
		real maximum_angular_velocity = 2.0f * _pi / 3.0f;
		real maximum_roll = _pi / 2.0f;
		real_vector2d forward2d;
		real_vector2d velocity2d;

		if (vehicle_definition->vehicle.specific_type == _vehicle_specific_type_sentinel_enforcer)
		{
			if (TEST_BIT_64(vehicle->unit.control_flags, _unit_control_turn_boost_bit))
			{
				maximum_angular_velocity *= turn_rate_scale_when_boosting;
			}
			maximum_roll = _pi / 4.0f;
		}

		forward2d = *(real_vector2d const *)desired_forward;
		velocity2d = *(real_vector2d const *)&translational_velocity;

		real const slide_scale = vehicle_definition->vehicle.slide.maximum_forward_speed < 0.001f ?
			0.0f :
			vehicle->vehicle.slide / fabs(vehicle_definition->vehicle.slide.maximum_forward_speed);
		real const speed_scale = maximum_forward_speed < 0.001f ? 0.0f : vehicle->vehicle.speed * boost_power / maximum_forward_speed;
		real const motion_roll = FLOOR(ABS(speed_scale) - ABS(slide_scale), 0.0f) * maximum_roll * cross_product2d(&forward2d, &velocity2d) /
			fabs(maximum_forward_speed);
		real const slide_roll = k_slide_to_roll_factor * slide_scale * maximum_roll;
		real roll = ABS(slide_roll) > maximum_roll * k_slide_roll_dominance_threshold ?
			(slide_roll < 0.0f ? MIN(slide_roll, motion_roll) : MAX(slide_roll, motion_roll)) :
			(ABS(motion_roll) > ABS(slide_roll) ? motion_roll : slide_roll);
		roll = PIN(roll, -maximum_roll, maximum_roll);
		yaw_vectors(&desired_up, desired_forward, (sine(roll)), (cosine(roll)));

		real_matrix4x3 current_matrix;
		real_matrix4x3 desired_matrix;
		real_matrix4x3 rotation_matrix;
		real_quaternion rotation_quaternion;
		real_vector3d axis;
		real angle;
		real desired_angular_velocity_magnitude;
		real_vector3d desired_angular_velocity;
		real torque;

		matrix4x3_rotation_from_vectors(&current_matrix, &vehicle->object.forward, &vehicle->object.up);
		matrix4x3_rotation_from_vectors(&desired_matrix, desired_forward, &desired_up);
		matrix4x3_inverse(&current_matrix, &current_matrix);
		matrix4x3_multiply(&desired_matrix, &current_matrix, &rotation_matrix);
		matrix4x3_rotation_to_quaternion(&rotation_matrix, &rotation_quaternion);
		quaternion_to_angle_and_vector(&rotation_quaternion, &angle, &axis);

		desired_angular_velocity_magnitude = 3.0f * angle / _pi * maximum_angular_velocity;
		desired_angular_velocity_magnitude = PIN(desired_angular_velocity_magnitude, -maximum_angular_velocity, maximum_angular_velocity);
		desired_angular_velocity.i = desired_angular_velocity_magnitude * axis.i;
		desired_angular_velocity.j = desired_angular_velocity_magnitude * axis.j;
		desired_angular_velocity.k = desired_angular_velocity_magnitude * axis.k;

		torque = torque_scale * instance->mass;
		magic_torque.i = (desired_angular_velocity.i - vehicle->object.angular_velocity.i) * torque;
		magic_torque.j = (desired_angular_velocity.j - vehicle->object.angular_velocity.j) * torque;
		magic_torque.k = (desired_angular_velocity.k - vehicle->object.angular_velocity.k) * torque;
	}

	scale_vector3d(&magic_force, vehicle->unit.seat_power[_powered_seat_driver], &magic_force);
	scale_vector3d(&magic_torque, vehicle->unit.seat_power[_powered_seat_driver], &magic_torque);

	havok_vehicle_physics_update(vehicle_index, instance, 0.0f, &magic_force, &magic_torque);
}

static void update_alien_scout_physics(long vehicle_index, s_havok_vehicle_physics_instance *instance, real steering)
{
	real const dt = game_tick_length();
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	s_havok_vehicle_physics_definition *physics = &vehicle_definition->vehicle.physics;
	real const k_maximum_water_depth = 0.5f;
	real const water_depth = scenario_location_water_depth(&vehicle->object.location, &vehicle->object.relative_position);
	real_vector3d magic_force = *global_zero_vector3d;
	real_vector3d magic_torque = *global_zero_vector3d;
	real const antigrav_fraction = vehicle->unit.seat_power[_powered_seat_driver];
	real_vector3d translational_velocity;
	real_vector3d angular_velocity;

	object_get_velocities(vehicle_index, &translational_velocity, &angular_velocity);

	match_assert(THIS_FILE, 2608, vehicle->object.parent_object_index==NONE);

	if (water_depth < k_maximum_water_depth && vehicle->object.up.k > -0.2f)
	{
		real_vector3d velocity;
		real_vector3d throttle;
		real_vector2d desired_facing2d;
		real_vector2d forward2d;
		real_vector2d rotation;

		matrix4x3_inverse_transform_vector(&instance->world_matrix, &translational_velocity, &velocity);

		set_real_vector2d(&desired_facing2d, vehicle->unit.desired_facing_vector.i, vehicle->unit.desired_facing_vector.j);
		normalize2d(&desired_facing2d);
		set_real_vector2d(&forward2d, vehicle->object.forward.i, vehicle->object.forward.j);
		normalize2d(&forward2d);
		set_real_vector2d(&rotation, dot_product2d(&forward2d, &desired_facing2d), cross_product2d(&forward2d, &desired_facing2d));
		set_real_vector3d(
			&throttle,
			vehicle->unit.throttle.i * rotation.i - vehicle->unit.throttle.j * rotation.j,
			vehicle->unit.throttle.i * rotation.j + vehicle->unit.throttle.j * rotation.i,
			vehicle->unit.throttle.k);

		if (vehicle->vehicle.hover > 0.0f)
		{
			real boost_power = 1.0f;
			real top_speed;
			real acceleration_limit;
			real_vector3d desired_velocity;
			real_vector3d desired_acceleration;

			if (vehicle->vehicle.flags.test(_vehicle_control_boost_bit))
			{
				boost_power = 1.0f + unit_compute_boost_fraction(vehicle_index) * (vehicle_definition->unit.boost_peak_power - 1.0f);
			}

			{
				real const throttle_angle = arctangent(throttle.j, throttle.i);
				real const x = (_pi / 2.0f - fabs(throttle_angle)) / (_pi / 2.0f);
				real const x_abs = fabs(x);
				real const y = (1.0f - x_abs) * (throttle_angle > 0.0f ? 1.0f : -1.0f);
				real const y_abs = fabs(y);
				bool positive_x = x > 0.0f ? true : false;
				bool positive_y = y > 0.0f ? true : false;
				real x_speed = positive_x ?
					vehicle_definition->vehicle.speed.maximum_forward_speed :
					vehicle_definition->vehicle.speed.maximum_reverse_speed;
				real y_speed = positive_y ?
					vehicle_definition->vehicle.slide.maximum_forward_speed :
					vehicle_definition->vehicle.slide.maximum_reverse_speed;

				if (vehicle_definition->vehicle.specific_type == _vehicle_specific_type_ghost)
				{
					real const k_max_slope = 0.55f * _pi / 4.0f;
					real const k_speed_slope_boost = 0.33f;
					real const k_slide_slope_boost = 0.33f;
					real const speed_theta = arctangent(instance->world_matrix.forward.k, magnitude2d((real_vector2d const *)&instance->world_matrix.forward));
					real const slide_theta = arctangent(instance->world_matrix.left.k, magnitude2d((real_vector2d const *)&instance->world_matrix.left));
					real const speed_scale = MIN(SQR(speed_theta / k_max_slope), 1.0f);
					real const slide_scale = MIN(SQR(slide_theta / k_max_slope), 1.0f);

					x_speed -= ABS(speed_scale) * k_speed_slope_boost * x_speed * (positive_x == (speed_theta > 0.0f) ? 1.0f : -1.0f);
					y_speed -= ABS(slide_scale) * k_slide_slope_boost * y_speed * (positive_y == (slide_theta > 0.0f) ? 1.0f : -1.0f);
				}

				top_speed = x_abs * x_speed + y_abs * y_speed;
			}

			if (vehicle->vehicle.flags.test(_vehicle_control_jump_bit))
			{
				real const jump_speed_reduction = 0.8f;

				top_speed *= jump_speed_reduction;
			}
			top_speed *= boost_power;

			scale_vector3d(&throttle, top_speed, &desired_velocity);
			subtract_vectors3d(&desired_velocity, &velocity, &desired_acceleration);
			scale_vector3d(&desired_acceleration, 1.0f / dt, &desired_acceleration);
			desired_acceleration.k = 0.0f;

			{
				bool accelerate = vehicle->unit.throttle.i != 0.0f || vehicle->unit.throttle.j != 0.0f;
				real const acceleration_angle = accelerate ?
					arctangent(desired_velocity.j, desired_velocity.i) :
					arctangent(-desired_acceleration.j, -desired_acceleration.i);
				real const x = (_pi / 2.0f - fabs(acceleration_angle)) / (_pi / 2.0f);
				real const x_abs = fabs(x);
				real const y = (1.0f - x_abs) * (acceleration_angle > 0.0f ? 1.0f : -1.0f);
				real const y_abs = fabs(y);
				real const x_acceleration = accelerate ?
					vehicle_definition->vehicle.speed.acceleration :
					vehicle_definition->vehicle.speed.deceleration;
				real const y_acceleration = accelerate ?
					vehicle_definition->vehicle.slide.acceleration :
					vehicle_definition->vehicle.slide.deceleration;

				acceleration_limit = x_abs * x_acceleration + y_abs * y_acceleration;
			}

			if (vehicle->vehicle.on_ground_ticks > 0 && fabs(steering) > _pi / 4.0f)
			{
				real const on_ground_acceleration_decay = 0.05f;
				real const on_ground_acceleration_decay_max = 0.98f;
				real const decay_amount = MIN(vehicle->vehicle.on_ground_ticks * on_ground_acceleration_decay, on_ground_acceleration_decay_max);

				acceleration_limit *= 1.0f - decay_amount;
			}
			acceleration_limit *= boost_power;
			limit3d(&desired_acceleration, acceleration_limit);

			{
				real const k_light_damage_acceleration_scale = 0.9f;
				real const k_major_damage_acceleration_scale = 0.5f;

				if (TEST_BIT(vehicle->vehicle.damage_flags, _vehicle_major_damage_engine_bit))
				{
					scale_vector3d(&desired_acceleration, k_major_damage_acceleration_scale, &desired_acceleration);
				}
				else if (TEST_BIT(vehicle->vehicle.damage_flags, _vehicle_light_damage_engine_bit))
				{
					scale_vector3d(&desired_acceleration, k_light_damage_acceleration_scale, &desired_acceleration);
				}
			}

			matrix4x3_transform_vector(&instance->world_matrix, &desired_acceleration, &desired_acceleration);
			point_from_line3d((real_point3d *)&magic_force, &desired_acceleration, (instance->mass * vehicle->vehicle.hover), (real_point3d *)&magic_force);
		}

		if (vehicle->vehicle.hover > 0.0f)
		{
			real const theta = steering;
			real omega;
			real constant_alpha;

			if (vehicle_definition->vehicle.specific_type == _vehicle_specific_type_ghost ||
				vehicle_definition->vehicle.specific_type == _vehicle_specific_type_wraith ||
				vehicle_definition->vehicle.specific_type == _vehicle_specific_type_spectre)
			{
				constant_alpha = 1.5f * _pi;
				omega = (dot_product3d(&vehicle->object.angular_velocity, &vehicle->object.up) + vehicle->object.angular_velocity.k) * 0.5f;

				if ((theta > 0.0f) != (omega > 0.0f))
				{
					real const max_scale = 8.0f;
					real const floor = _pi / 4.0f;
					real const ceiling = _pi;
					real abs_omega = ABS(omega);

					abs_omega = PIN(abs_omega, floor, ceiling);
					constant_alpha *= 1.0f + (max_scale - 1.0f) * (abs_omega - floor) / (ceiling - floor);
				}
			}
			else
			{
				omega = dot_product3d(&vehicle->object.angular_velocity, &vehicle->object.up);
				constant_alpha = _pi;
			}

			real desired_omega = (real)SGN(theta) * square_root(2.0f * constant_alpha * fabs(theta));
			if (SGN(theta) == SGN(desired_omega) && ABS(theta) < ABS(desired_omega) * 2.0f * dt)
			{
				desired_omega = 0.5f * theta / dt;
			}

			real const alpha = PIN((desired_omega - omega) / dt, -constant_alpha, constant_alpha);
			real const torque = instance->inertia_tensor.up.k * alpha;
			point_from_line3d((real_point3d *)&magic_torque, &vehicle->object.up, (torque * vehicle->vehicle.hover), (real_point3d *)&magic_torque);
		}

		if (vehicle->vehicle.hover < 1.0f)
		{
			real const throttle_alpha = 80.0f * k_degrees_to_radians;
			real_vector3d vehicle_left;
			real_vector2d vehicle_forward_horizontal;
			real_vector2d vehicle_left_horizontal;
			real_vector2d applied_alpha = *global_zero_vector2d;

			cross_product3d(&vehicle->object.up, &vehicle->object.forward, &vehicle_left);
			vehicle_forward_horizontal = *(real_vector2d const *)&vehicle->object.forward;
			vehicle_left_horizontal = *(real_vector2d const *)&vehicle_left;
			normalize2d(&vehicle_forward_horizontal);
			normalize2d(&vehicle_left_horizontal);

			if (vehicle->object.up.k > 0.0f)
			{
				real const k_angular_velocity_for_maximum_desire = 2.0f;
				real_vector2d offset_from_vertical;
				real_vector2d local_angular_velocity;
				real_vector2d alpha_desire;

				offset_from_vertical.i = dot_product2d((real_vector2d const *)&vehicle->object.up, &vehicle_forward_horizontal);
				offset_from_vertical.j = dot_product2d((real_vector2d const *)&vehicle->object.up, &vehicle_left_horizontal);
				local_angular_velocity.i = dot_product2d((real_vector2d const *)&vehicle->object.angular_velocity, &vehicle_left_horizontal);
				local_angular_velocity.j = -dot_product2d((real_vector2d const *)&vehicle->object.angular_velocity, &vehicle_forward_horizontal);

				alpha_desire = *global_zero_vector2d;
				point_from_line2d((real_point2d *)&alpha_desire, &offset_from_vertical, -1.0f, (real_point2d *)&alpha_desire);
				point_from_line2d((real_point2d *)&alpha_desire, &local_angular_velocity, -1.0f / k_angular_velocity_for_maximum_desire, (real_point2d *)&alpha_desire);

				{
					real const help_factor = 1.0f;
					real_vector2d alpha_bonus;

					alpha_bonus.i = SGN(alpha_desire.i * throttle.i) * help_factor * fabs(alpha_desire.i);
					alpha_bonus.j = SGN(alpha_desire.j * throttle.j) * help_factor * fabs(alpha_desire.j);
					applied_alpha.i += throttle_alpha * throttle.i * PIN(1.0f + alpha_bonus.i, 0.3f, 2.5f);
					applied_alpha.j += throttle_alpha * throttle.j * PIN(1.0f + alpha_bonus.j, 0.3f, 2.5f);
				}

				{
					real const leveling_alpha = 200.0f * k_degrees_to_radians;

					applied_alpha.i += leveling_alpha * alpha_desire.i * (1.0f - vehicle->object.up.k);
					applied_alpha.j += leveling_alpha * alpha_desire.j * (1.0f - vehicle->object.up.k);
				}
			}
			else
			{
				applied_alpha.i += throttle_alpha * throttle.i;
				applied_alpha.j += throttle_alpha * throttle.j;
			}

			{
				real_vector3d turning_torque = *global_zero_vector3d;

				point_from_line3d((real_point3d *)&turning_torque, &vehicle_left, applied_alpha.i * instance->inertia_tensor.left.j, (real_point3d *)&turning_torque);
				point_from_line3d((real_point3d *)&turning_torque, &vehicle->object.forward, -applied_alpha.j * instance->inertia_tensor.forward.i, (real_point3d *)&turning_torque);
				point_from_line3d((real_point3d *)&magic_torque, &turning_torque, 1.0f - vehicle->vehicle.hover, (real_point3d *)&magic_torque);
			}
		}

		if (vehicle->vehicle.flags.test(_vehicle_control_jump_bit))
		{
			real forward_velocity_magnitude = dot_product3d(&translational_velocity, &vehicle->object.forward) / vehicle_definition->vehicle.speed.maximum_forward_speed;
			real_vector3d vehicle_left;

			forward_velocity_magnitude = PIN(forward_velocity_magnitude, 0.0f, 1.0f);
			cross_product3d(&vehicle->object.up, &vehicle->object.forward, &vehicle_left);

			if (forward_velocity_magnitude > 0.0f)
			{
				real const front_offset_alpha = 300.0f * k_degrees_to_radians;
				real const constant_leap_accel = 0.004f * 30.0f * 30.0f;

				point_from_line3d((real_point3d *)&magic_torque, &vehicle_left,
					-front_offset_alpha * instance->inertia_tensor.left.j * forward_velocity_magnitude * vehicle->vehicle.hover, (real_point3d *)&magic_torque);
				point_from_line3d((real_point3d *)&magic_force, global_up3d,
					constant_leap_accel * instance->mass * forward_velocity_magnitude * vehicle->vehicle.hover, (real_point3d *)&magic_force);
			}

			if (vehicle->vehicle.airborne_ticks > 0)
			{
				real_vector3d vehicle_horizontal_forward;

				cross_product3d(&vehicle_left, global_up3d, &vehicle_horizontal_forward);
				if (normalize3d(&vehicle_horizontal_forward) > 0.0f)
				{
					real const constant_float_fwd_accel = 0.002f * 30.0f * 30.0f;
					real const constant_float_up_accel = 0.001f * 30.0f * 30.0f;
					real const float_max_time = 1.0f;
					real const float_amount = PIN(1.0f - vehicle->vehicle.airborne_ticks * dt / float_max_time, 0.0f, 1.0f);

					point_from_line3d((real_point3d *)&magic_force, &vehicle_horizontal_forward,
						constant_float_fwd_accel * float_amount * instance->mass * (1.0f - vehicle->vehicle.hover), (real_point3d *)&magic_force);
					point_from_line3d((real_point3d *)&magic_force, global_up3d,
						constant_float_up_accel * float_amount * instance->mass * (1.0f - vehicle->vehicle.hover), (real_point3d *)&magic_force);
				}
			}
		}

		scale_vector3d(&magic_force, antigrav_fraction, &magic_force);
		scale_vector3d(&magic_torque, antigrav_fraction, &magic_torque);
	}

	{
		long region_count;
		char *region_permutation_indices;
		object_region_information *region_information;

		object_get_region_information(vehicle_index, &region_count, &region_permutation_indices, NULL, &region_information);

		for (long anti_gravity_point_index = 0; anti_gravity_point_index < physics->anti_gravity_points.count; anti_gravity_point_index++)
		{
			s_anti_gravity_point_definition *anti_gravity_point_definition =
				TAG_BLOCK_GET_ELEMENT(&physics->anti_gravity_points, anti_gravity_point_index, s_anti_gravity_point_definition);
			s_anti_gravity_vehicle_physics_point_datum *anti_gravity_point = &instance->anti_gravity_points[anti_gravity_point_index];

			anti_gravity_point->antigrav_fraction = antigrav_fraction;
			if (TEST_BIT(anti_gravity_point_definition->flags, _anti_gravity_point_definition_gets_damage_from_region_bit) &&
				anti_gravity_point_definition->runtime_damage_source_region_index >= 0 &&
				anti_gravity_point_definition->runtime_damage_source_region_index < region_count)
			{
				match_assert(THIS_FILE, 2977, region_information);
				long region_state = region_information[anti_gravity_point_definition->runtime_damage_source_region_index].region_state;

				match_assert(THIS_FILE, 2980, region_state>=0 && region_state<k_number_of_model_states);
				anti_gravity_point->antigrav_error = anti_gravity_point_definition->damage_error[region_state];
			}
			else
			{
				anti_gravity_point->antigrav_error = 0.0f;
			}
		}
	}

	instance->steering = steering;
	havok_vehicle_physics_update(vehicle_index, instance, 0.0f, &magic_force, &magic_torque);

	{
		real maximum_hover_fraction = MAX(0.4f, vehicle->object.up.k);
		real hover_fraction = 0.0f;
		real desired_hover;
		long anti_gravity_points_with_power_count = 0;
		long anti_gravity_points_antigraving_count = 0;

		for (long anti_gravity_point_index = 0; anti_gravity_point_index < physics->anti_gravity_points.count; anti_gravity_point_index++)
		{
			s_anti_gravity_vehicle_physics_point_datum *anti_gravity_point = &instance->anti_gravity_points[anti_gravity_point_index];

			anti_gravity_points_with_power_count++;
			if (anti_gravity_point->anti_gravitating)
			{
				anti_gravity_points_antigraving_count++;
			}
		}

		if (anti_gravity_points_with_power_count > 0)
		{
			hover_fraction = (real)anti_gravity_points_antigraving_count / (real)anti_gravity_points_with_power_count;
		}

		desired_hover = PIN(maximum_hover_fraction * hover_fraction, 0.0f, 1.0f);

		{
			real const max_delta = 0.1f;
			real const delta_hover = desired_hover - vehicle->vehicle.hover;

			if (delta_hover > max_delta)
			{
				vehicle->vehicle.hover = vehicle->vehicle.hover + max_delta;
			}
			else if (delta_hover < -max_delta)
			{
				vehicle->vehicle.hover = vehicle->vehicle.hover - max_delta;
			}
			else
			{
				vehicle->vehicle.hover = desired_hover;
			}
		}
	}
}

bool vehicle_is_running_trick(long vehicle_index)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	bool tricking = false;

	if (vehicle->vehicle.trick_type != _vehicle_trick_type_none)
	{
		real time = game_ticks_to_seconds((real)vehicle->vehicle.trick_ticks);
		real duration = vehicle_trick_duration(vehicle_index);

		tricking = time < duration;
	}

	return tricking;
}

static real vehicle_trick_duration(long vehicle_index)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	real duration = 0.0f;

	switch (vehicle->vehicle.trick_type)
	{
	case _vehicle_trick_type_back_loop:
		duration = k_TUNING_HACK_loop_trick_duration;
		break;
	case _vehicle_trick_type_left_barrel_roll:
	case _vehicle_trick_type_right_barrel_roll:
		duration = k_TUNING_HACK_roll_trick_duration;
		break;
	default:
		duration = 0.0f;
		break;
	}

	return duration;
}

bool vehicle_start_trick(long vehicle_index, e_vehicle_trick_type vehicle_trick_type)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);

	match_assert(THIS_FILE, 3262, IN_RANGE(vehicle_trick_type, 0, k_vehicle_trick_type_count-1));

	vehicle->vehicle.trick_type = vehicle_trick_type;
	vehicle->vehicle.trick_ticks = 0;
#ifndef TAG_BUILD
	simulation_request_vehicle_trick(vehicle_index, vehicle_trick_type);
#endif

	return true;
}

static void update_alien_fighter_physics(long vehicle_index, s_havok_vehicle_physics_instance *instance)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	real_matrix3x3 reference_rotation;
	real_matrix3x3 trick_rotation;

	if (vehicle_can_select_new_trick(vehicle_index))
	{
		e_vehicle_trick_type new_trick_type = vehicle_compute_new_trick_type(vehicle_index);

		if (new_trick_type != _vehicle_trick_type_none)
		{
			vehicle_start_trick(vehicle_index, new_trick_type);
		}
	}

	bool executing_trick = vehicle_compute_reference_and_trick_rotation(vehicle_index, instance, &reference_rotation, &trick_rotation);
	vehicle->vehicle.trick_ticks = MIN(vehicle->vehicle.trick_ticks + 1, UNSIGNED_CHAR_MAX - 1);

	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	match_assert(THIS_FILE, 3296, vehicle_definition);
	real const nose_angle = arctangent(vehicle->object.forward.k, magnitude2d((real_vector2d const *)&vehicle->object.forward));
	real const k_minimum_dive_angle = 0.0f;
	real const k_maximum_dive_angle = 0.1875f * _pi;
	real const dive_speed_scale_fraction = 1.0f + (nose_angle < 0.0f ? 1.0f : -1.0f) * k_TUNING_HACK_dive_speed_scale *
		(PIN(ABS(nose_angle), k_minimum_dive_angle, k_maximum_dive_angle) - k_minimum_dive_angle) /
		(k_maximum_dive_angle - k_minimum_dive_angle);
	real const boost_power = vehicle->vehicle.flags.test(_vehicle_control_boost_bit)
		? 1.0f + (unit_compute_boost_fraction(vehicle_index) * (vehicle_definition->unit.boost_peak_power - 1.0f))
		: 1.0f;
	real const maximum_forward_speed = dive_speed_scale_fraction * boost_power * vehicle_definition->vehicle.speed.maximum_forward_speed;
	real_vector3d magic_force;
	real_vector3d magic_torque;
	real_vector3d translational_velocity;
	real_vector3d angular_velocity;

	object_get_velocities(vehicle_index, &translational_velocity, &angular_velocity);
	subtract_vectors3d(&translational_velocity, global_physics_velocity_frame_get(), &translational_velocity);

	{
		real_vector3d desired_velocity;
		real_vector3d acceleration;
		real acceleration_attenuation;

		scale_vector3d(&vehicle->object.forward, vehicle->vehicle.speed * boost_power * dive_speed_scale_fraction, &desired_velocity);

		if (vehicle->vehicle.flags.test(_vehicle_control_boost_bit) && !executing_trick && !vehicle->vehicle.flags.test(_vehicle_control_brake_bit))
		{
			acceleration_attenuation = 1.0f;
		}
		else
		{
			acceleration_attenuation = vehicle->vehicle.speed > 0.0f
				? (ABS(maximum_forward_speed) < _valid_real_epsilon ? 0.0f : vehicle->vehicle.speed / maximum_forward_speed)
				: (ABS(vehicle_definition->vehicle.speed.maximum_reverse_speed) < _valid_real_epsilon ? 0.0f : -vehicle->vehicle.speed / vehicle_definition->vehicle.speed.maximum_reverse_speed);
		}

		compute_acceleration(&translational_velocity, &desired_velocity,
			acceleration_attenuation * vehicle_definition->vehicle.speed.acceleration,
			acceleration_attenuation * vehicle_definition->vehicle.speed.deceleration,
			&acceleration, game_tick_length());

		if (vehicle->vehicle.speed == 0.0f)
		{
			real_vector3d velocity_direction;
			real_vector3d left_component;

			scale_vector3d(&reference_rotation.left, dot_product3d(&reference_rotation.left, &translational_velocity), &left_component);
			subtract_vectors3d(&translational_velocity, &left_component, &velocity_direction);
			velocity_direction.k = 0.0f;

			if (normalize3d(&velocity_direction) != 0.0f)
			{
				real_vector3d deceleration;

				scale_vector3d(&velocity_direction, -k_TUNING_HACK_finger_off_stick_deceleration_factor * ABS(vehicle_definition->vehicle.speed.deceleration), &deceleration);
				add_vectors3d(&acceleration, &deceleration, &acceleration);
			}
		}

		if (vehicle->vehicle.speed <= 0.0f)
		{
			real_vector3d new_velocity;

			add_vectors3d(&translational_velocity, &acceleration, &new_velocity);
			for (long dimension = 0; dimension < 3; dimension++)
			{
				bool const acceleration_negative = acceleration.n[dimension] <= 0.0f;

				acceleration.n[dimension] = (new_velocity.n[dimension] >= 0.0f) == acceleration_negative ? acceleration.n[dimension] : -translational_velocity.n[dimension];
			}
			acceleration.k = 0.0f;
		}

		bool const strafe_tricking = vehicle_is_running_trick(vehicle_index) &&
			(vehicle->vehicle.trick_type == _vehicle_trick_type_left_barrel_roll || vehicle->vehicle.trick_type == _vehicle_trick_type_right_barrel_roll);

		if (!vehicle->vehicle.flags.test(_vehicle_control_boost_bit) || strafe_tricking)
		{
			real const strafe_boost_power = strafe_tricking
				? k_TUNING_HACK_strafe_boost_scale_factor * boost_power * (1.0f - vehicle_compute_vehicle_trick_t(vehicle_index))
				: 1.0f;
			real const strafe_maximum_forward_speed = strafe_boost_power * vehicle_definition->vehicle.speed.maximum_forward_speed;
			real const strafe_maximum_reverse_speed = strafe_boost_power * vehicle_definition->vehicle.speed.maximum_forward_speed;
			real const strafe_acceleration_attenuation = strafe_boost_power * vehicle->vehicle.slide > 0.0f
				? (ABS(strafe_maximum_forward_speed) < _valid_real_epsilon ? 0.0f : strafe_boost_power * vehicle->vehicle.slide / strafe_maximum_forward_speed)
				: (ABS(strafe_maximum_reverse_speed) < _valid_real_epsilon ? 0.0f : -strafe_boost_power * vehicle->vehicle.slide / strafe_maximum_reverse_speed);
			real_vector3d desired_strafe_velocity;
			real_vector3d strafe_velocity;
			real_vector3d strafe_acceleration;

			scale_vector3d(&reference_rotation.left, vehicle->vehicle.slide * strafe_boost_power, &desired_strafe_velocity);
			real velocity_dot_strafe = dot_product3d(&reference_rotation.left, &translational_velocity);
			scale_vector3d(&reference_rotation.left, velocity_dot_strafe, &strafe_velocity);
			compute_acceleration(&strafe_velocity, &desired_strafe_velocity,
				strafe_acceleration_attenuation * vehicle_definition->vehicle.slide.acceleration,
				strafe_boost_power * strafe_acceleration_attenuation * vehicle_definition->vehicle.slide.deceleration,
				&strafe_acceleration, game_tick_length());

			real const acceleration_dot_left = dot_product3d(&acceleration, &reference_rotation.left);
			real_vector3d strafe_component;
			scale_vector3d(&reference_rotation.left, acceleration_dot_left * strafe_acceleration_attenuation, &strafe_component);
			subtract_vectors3d(&acceleration, &strafe_component, &acceleration);
			add_vectors3d(&strafe_acceleration, &acceleration, &acceleration);

			if (vehicle->vehicle.slide == 0.0f)
			{
				real const velocity_in_side_direction = dot_product3d(&translational_velocity, &reference_rotation.left);
				real const abs_velocity_in_side_direction = ABS(velocity_in_side_direction);
				real const deceleration_magnitude = PIN(k_TUNING_HACK_finger_off_stick_deceleration_factor * vehicle_definition->vehicle.slide.deceleration, -abs_velocity_in_side_direction, abs_velocity_in_side_direction);
				real_vector3d deceleration;

				scale_vector3d(&reference_rotation.left, velocity_in_side_direction < 0.0f ? deceleration_magnitude : -deceleration_magnitude, &deceleration);
				add_vectors3d(&acceleration, &deceleration, &acceleration);
			}
		}

		real const xy_speed = magnitude2d((real_vector2d const *)&translational_velocity);
		real const abs_speed = MAX(ABS(vehicle->vehicle.speed), MAX(ABS(vehicle->vehicle.slide), xy_speed));
		real speed_anti_gravity_fraction = CEILING(FLOOR(abs_speed - k_TUNING_HACK_full_gravity_speed, 0.0f), k_TUNING_HACK_zero_gravity_speed) /
			(k_TUNING_HACK_zero_gravity_speed - k_TUNING_HACK_full_gravity_speed);

		speed_anti_gravity_fraction = PIN(speed_anti_gravity_fraction, 0.0f, 1.0f);
		if (vehicle->vehicle.speed == 0.0f && !executing_trick)
		{
			real const k_upward_antigravity_damping = 0.2f;
			real const velocity_delta = PIN(translational_velocity.k, 0.0f, 1.0f);

			speed_anti_gravity_fraction *= 1.0f - velocity_delta * k_upward_antigravity_damping;
		}

		acceleration.k += global_gravity_get() * PIN(speed_anti_gravity_fraction, 0.0f, 1.0f) * vehicle_definition->vehicle.physics.gravity_scale;
		scale_vector3d(&acceleration, (instance->mass * vehicle->unit.seat_power[_powered_seat_driver]), &magic_force);
	}


	{
		real_matrix3x3 current_rotation;
		real_matrix3x3 desired_rotation;
		real_matrix3x3 rotation;
		real_quaternion rotation_quaternion;
		real angle;
		real_vector3d axis;
		real_vector3d desired_angular_velocity;
		real_vector3d angular_acceleration;
		real const turn_rate = DEGREES_TO_RADIANS(vehicle_definition->vehicle.turn_rate);

		matrix3x3_from_forward_and_up(&current_rotation, &vehicle->object.forward, &vehicle->object.up);

		if (executing_trick)
		{
			desired_rotation = trick_rotation;
		}
		else
		{
			desired_rotation.forward = vehicle->unit.desired_facing_vector;
			point_from_line3d((real_point3d const *)global_up3d, &desired_rotation.forward, -desired_rotation.forward.k, (real_point3d *)&desired_rotation.up);
			if (normalize3d(&desired_rotation.up) == 0.0f)
			{
				desired_rotation.up = *global_forward3d;
			}
		}

		if (vehicle->unit.flags.test(_unit_actively_controlled_bit) && !unit_driven_by_ai(vehicle_index))
		{
			pitch_vectors(&desired_rotation.forward, &desired_rotation.up, sine(vehicle_definition->vehicle.fixed_gun_pitch), cosine(vehicle_definition->vehicle.fixed_gun_pitch));
		}

		if (!executing_trick || vehicle->vehicle.trick_type != _vehicle_trick_type_back_loop)
		{
			real const k_strafe_to_roll_ratio = -0.7f;
			real const k_minimum_rotation_cross_velocity = 2.0f;
			real const maximum_turn_position_angle = DEGREES_TO_RADIANS(vehicle_definition->vehicle.turn.maximum_position);
			real const speed_proportion = vehicle_definition->vehicle.speed.maximum_forward_speed < _valid_real_epsilon ? 0.0f : ABS(vehicle->vehicle.speed) / vehicle_definition->vehicle.speed.maximum_forward_speed;
			real const turn_proportion = abs(maximum_turn_position_angle < _valid_real_epsilon ? 0.0f : vehicle->vehicle.turn / maximum_turn_position_angle);
			real const slide_proportion = vehicle_definition->vehicle.slide.maximum_forward_speed < _valid_real_epsilon ? 0.0f : vehicle->vehicle.slide / vehicle_definition->vehicle.slide.maximum_forward_speed;
			real const runtime_minimum_rotation_cross_velocity = ABS(turn_proportion) * k_minimum_rotation_cross_velocity;
			real const rotation_cross_velocity = cross_product2d((real_vector2d const *)&desired_rotation.forward, (real_vector2d const *)&translational_velocity);
			real const adjusted_rotation_cross_velocity = ABS(rotation_cross_velocity) < _valid_real_epsilon
				? 0.0f
				: (rotation_cross_velocity < 0.0f
					? CEILING(rotation_cross_velocity + runtime_minimum_rotation_cross_velocity, 0.0f) - runtime_minimum_rotation_cross_velocity
					: FLOOR(rotation_cross_velocity - runtime_minimum_rotation_cross_velocity, 0.0f) + runtime_minimum_rotation_cross_velocity);
			real const turn_roll = MAX(speed_proportion, turn_proportion) * maximum_turn_position_angle * adjusted_rotation_cross_velocity / maximum_forward_speed;
			real const strafe_roll = k_strafe_to_roll_ratio * slide_proportion * maximum_turn_position_angle;
			real const roll = strafe_roll < 0.0f
				? (turn_roll < 0.0f ? MIN(turn_roll, strafe_roll) : turn_roll + strafe_roll)
				: (turn_roll >= 0.0f ? MAX(turn_roll, strafe_roll) : turn_roll + strafe_roll);

			yaw_vectors(&desired_rotation.up, &desired_rotation.forward, (sine(roll)), (cosine(roll)));
		}

		cross_product3d(&desired_rotation.up, &desired_rotation.forward, &desired_rotation.left);
		matrix3x3_transpose(&current_rotation, &current_rotation);
		matrix3x3_multiply(&desired_rotation, &current_rotation, &rotation);
		matrix3x3_rotation_to_quaternion(&rotation, &rotation_quaternion);
		quaternion_to_angle_and_vector(&rotation_quaternion, &angle, &axis);
		scale_vector3d(&axis, turn_rate * angle / _pi, &desired_angular_velocity);
		subtract_vectors3d(&desired_angular_velocity, &vehicle->object.angular_velocity, &angular_acceleration);
		scale_vector3d(&angular_acceleration, 1.0f / game_tick_length(), &angular_acceleration);

		{
			real_matrix3x3 local_rotation = instance->world_matrix.matrix3x3;
			real_matrix3x3 inertial_matrix;

			matrix3x3_multiply(&local_rotation, &instance->inertia_tensor, &inertial_matrix);
			matrix3x3_multiply(&inertial_matrix, matrix3x3_transpose(&local_rotation, &local_rotation), &inertial_matrix);
			matrix3x3_transform_vector(&inertial_matrix, &angular_acceleration, &magic_torque);
		}

		scale_vector3d(&magic_torque, (vehicle->unit.seat_power[_powered_seat_driver] * vehicle_definition->vehicle.flying_torque_scale), &magic_torque);
	}

	{
		real ideal_thrust_decay = 0.05f;
		real ideal_thrust_increase = 0.2f;
		real minimum_thrust_decay = 0.005f;
		real minimum_thrust_increase = 0.01f;
		real maximum_thrust_increase = 0.05f;
		real desired_thrust = magnitude3d(&vehicle->object.angular_velocity) / DEGREES_TO_RADIANS(vehicle_definition->vehicle.turn_rate);
		real thrust_delta;

		if (desired_thrust > vehicle->vehicle.thrust)
		{
			thrust_delta = PIN(SQR(1.0f - vehicle->vehicle.thrust) * ideal_thrust_increase, minimum_thrust_increase, maximum_thrust_increase);
			thrust_delta = MIN(desired_thrust - vehicle->vehicle.thrust, thrust_delta);
		}
		else
		{
			thrust_delta = -MAX(SQR(vehicle->vehicle.thrust) * ideal_thrust_decay, minimum_thrust_decay);
			thrust_delta = MAX(desired_thrust - vehicle->vehicle.thrust, thrust_delta);
		}

		vehicle->vehicle.thrust += thrust_delta;
	}

	for (long anti_gravity_point_index = 0; anti_gravity_point_index < instance->physics->anti_gravity_points.count; anti_gravity_point_index++)
	{
		instance->anti_gravity_points[anti_gravity_point_index].antigrav_fraction = vehicle->unit.seat_power[_powered_seat_driver];
	}

	havok_vehicle_physics_update(vehicle_index, instance, 0.0f, &magic_force, &magic_torque);
}

static real_vector3d *compute_acceleration(real_vector3d const *current_velocity, real_vector3d const *desired_velocity, real maximum_acceleration, real maximum_deceleration, real_vector3d *acceleration, real dt)
{
	real dot;

	subtract_vectors3d(desired_velocity, current_velocity, acceleration);
	scale_vector3d(acceleration, 1.0f / dt, acceleration);

	dot = dot_product3d(acceleration, desired_velocity);
	if (dot > _real_epsilon)
	{
		real t = dot * dot / magnitude_squared3d(acceleration) / magnitude_squared3d(desired_velocity);

		maximum_acceleration = (maximum_acceleration - maximum_deceleration) * t + maximum_deceleration;
	}
	else
	{
		maximum_acceleration = maximum_deceleration;
	}

	limit3d(acceleration, maximum_acceleration);

	return acceleration;
}

static bool vehicle_can_select_new_trick(long vehicle_index)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);

	match_assert(THIS_FILE, 3064, game_seconds_to_ticks_round(k_TUNING_HACK_maximum_trick_frequency)<UNSIGNED_CHAR_MAX);

	return vehicle->vehicle.trick_ticks > game_seconds_to_ticks_round(k_TUNING_HACK_maximum_trick_frequency);
}

static real vehicle_compute_vehicle_trick_t(long vehicle_index)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	real trick_time = game_ticks_to_seconds((real)vehicle->vehicle.trick_ticks);
	real trick_duration = vehicle_trick_duration(vehicle_index);
	real t = 0.0f;

	if (trick_time < trick_duration)
	{
		match_assert(THIS_FILE, 3102, trick_duration>_valid_real_epsilon);

		if (vehicle->vehicle.trick_type == _vehicle_trick_type_left_barrel_roll || vehicle->vehicle.trick_type == _vehicle_trick_type_right_barrel_roll)
		{
			t = trick_time / trick_duration;
			t = SQR(1.0f - t);
			t = 1.0f - t;
		}
		else
		{
			t = trick_time / trick_duration;
			t = SQR(t);
		}
	}

	return t;
}

static e_vehicle_trick_type vehicle_compute_new_trick_type(long vehicle_index)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	e_vehicle_trick_type trick_type = _vehicle_trick_type_none;

	if (vehicle->vehicle.flags.test(_vehicle_control_trick_bit) && !TEST_BIT_64(vehicle->unit.control_flags, _unit_control_boost_bit))
	{
		real const abs_i = ABS(vehicle->unit.throttle.i);
		real const abs_j = ABS(vehicle->unit.throttle.j);

		if (abs_i > 0.75f || abs_j > 0.7f)
		{
			real const theta = fmod(arctangent(vehicle->unit.throttle.j, vehicle->unit.throttle.i) + 2.0f * (2.0f * _pi), 2.0f * _pi);
			real const k_roll_range = 144.0f * k_degrees_to_radians;
			real const k_dead_range = 5.0f * k_degrees_to_radians;

			if (IN_RANGE(theta, k_roll_range, 2.0f * _pi - k_roll_range))
			{
				trick_type = _vehicle_trick_type_back_loop;
			}
			else if (!(theta < k_dead_range || theta > 2.0f * _pi - k_dead_range))
			{
				if (IN_RANGE(theta, 0.0f, k_roll_range))
				{
					trick_type = _vehicle_trick_type_left_barrel_roll;
				}
				else
				{
					trick_type = _vehicle_trick_type_right_barrel_roll;
				}
			}
		}
	}

	return trick_type;
}

static bool vehicle_compute_reference_and_trick_rotation(long vehicle_index, s_havok_vehicle_physics_instance const *instance, real_matrix3x3 *reference_rotation, real_matrix3x3 *trick_rotation)
{
	match_assert(THIS_FILE, 3183, instance!=NULL);
	match_assert(THIS_FILE, 3184, reference_rotation!=NULL);
	match_assert(THIS_FILE, 3185, trick_rotation!=NULL);

	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	real trick_fraction = vehicle_compute_vehicle_trick_t(vehicle_index);
	bool const is_executing_trick = trick_fraction > 0.0f;
	real_vector3d up_forward_component;
	real up_dot_forward;

	reference_rotation->forward = vehicle->unit.desired_facing_vector;
	reference_rotation->up = *global_up3d;
	up_dot_forward = dot_product3d(&reference_rotation->forward, &reference_rotation->up);
	scale_vector3d(&reference_rotation->forward, up_dot_forward, &up_forward_component);
	subtract_vectors3d(&reference_rotation->up, &up_forward_component, &reference_rotation->up);
	if (normalize3d(&reference_rotation->up) == 0.0f)
	{
		reference_rotation->up = *global_forward3d;
	}
	cross_product3d(&reference_rotation->up, &reference_rotation->forward, &reference_rotation->left);

	if (is_executing_trick)
	{
		*trick_rotation = *reference_rotation;

		switch (vehicle->vehicle.trick_type)
		{
		case _vehicle_trick_type_back_loop:
		{
			real pitch = trick_fraction * (2.0f * _pi);

			pitch_vectors(&trick_rotation->forward, &trick_rotation->up, sine(pitch), cosine(pitch));
			break;
		}
		case _vehicle_trick_type_left_barrel_roll:
		{
			real roll = -trick_fraction * (2.0f * _pi - _pi / 16.0f) + _pi / 16.0f;

			yaw_vectors(&trick_rotation->up, &trick_rotation->forward, (sine(roll)), (cosine(roll)));
			break;
		}
		case _vehicle_trick_type_right_barrel_roll:
		{
			real roll = trick_fraction * (2.0f * _pi - _pi / 16.0f) - _pi / 16.0f;

			yaw_vectors(&trick_rotation->up, &trick_rotation->forward, (sine(roll)), (cosine(roll)));
			break;
		}
		default:
			match_unreachable(THIS_FILE, 3242);
		}

		cross_product3d(&trick_rotation->up, &trick_rotation->forward, &trick_rotation->left);
	}
	else
	{
		*trick_rotation = instance->world_matrix.matrix3x3;
	}

	return is_executing_trick;
}

static void update_turret_physics(long vehicle_index, s_havok_vehicle_physics_instance *instance)
{
	havok_vehicle_physics_update(vehicle_index, instance, 0.0f, NULL, NULL);
}

static void update_vehicle_braking(long vehicle_index)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	match_assert(THIS_FILE, 3563, vehicle_definition);
	bool is_braking = false;

	if (vehicle_definition->vehicle.type == _vehicle_type_human_jeep)
	{
		if (TEST_BIT_64(vehicle->unit.control_flags, _unit_control_vehicle_brake_bit))
		{
			is_braking = true;
		}
		else if (vehicle->unit.throttle.i != 0.0f)
		{
			real_vector3d velocity;
			real speed;

			object_get_velocities(vehicle_index, &velocity, NULL);
			speed = normalize3d(&velocity);
			if (speed > 1.0f)
			{
				if (vehicle->unit.throttle.i < 0.0f)
				{
					is_braking = dot_product3d(&velocity, &vehicle->object.forward) > 0.0f;
				}
				else if (vehicle->unit.throttle.i > 0.0f)
				{
					is_braking = dot_product3d(&velocity, &vehicle->object.forward) < 0.0f;
				}
			}
		}
	}

	vehicle->vehicle.braking_ticks = is_braking ? MIN(vehicle->vehicle.braking_ticks + 1, UNSIGNED_CHAR_MAX - 1) : 0;
}

bool vehicle_ai_reserve_seat(long vehicle_index, long seat_index, bool reserve)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	bool result = false;

	match_assert(THIS_FILE, 3606, MAXIMUM_SEATS_PER_UNIT_DEFINITION<=LONG_BITS);

	if (seat_index >= 0 && seat_index < MAXIMUM_SEATS_PER_UNIT_DEFINITION)
	{
		SET_BIT(vehicle->vehicle.reserved_seats, seat_index, reserve);
		result = true;
	}

	return result;
}

static bool is_vehicle_braking(long vehicle_index)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);

	return vehicle->vehicle.braking_ticks != 0 &&
		(game_ticks_to_seconds((real)vehicle->vehicle.braking_ticks) < 0.5f || TEST_BIT_64(vehicle->unit.control_flags, _unit_control_vehicle_brake_bit));
}

bool vehicle_is_flipped(long vehicle_index)
{
	s_game_globals_player_control *constants = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_control, 0, s_game_globals_player_control);
	match_assert(THIS_FILE, 3628, constants);
	real minimum_flipping_cosine = cosine(_pi / 2.0f - constants->minimum_vehicle_flipping_angle);
	bool flipped = vehicle_get(vehicle_index)->object.up.k < minimum_flipping_cosine;

	return flipped;
}

bool vehicle_is_stopped(long vehicle_index)
{
	real stopping_fraction = vehicle_calculate_stopping_fraction(vehicle_index);

	return stopping_fraction == 1.0f;
}

static real vehicle_calculate_stopping_fraction(long vehicle_index)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	long start_stop_time = game_seconds_to_ticks_round(0.45f);
	real stopping_force_fraction = 0.0f;

	if (vehicle->vehicle.stopped_ticks > start_stop_time &&
		(vehicle->unit.motion_control_unit_index == NONE || magnitude_squared3d(&vehicle->object.translational_velocity) < 1.75f * 1.75f))
	{
		stopping_force_fraction = ((real)vehicle->vehicle.stopped_ticks * game_tick_length() - 0.45f) / 0.8f;
	}
	stopping_force_fraction = PIN(stopping_force_fraction, 0.0f, 1.0f);

	return stopping_force_fraction;
}

bool vehicle_compute_function_value(long vehicle_index, string_id function, real *value, bool *active)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	real magnitude = 0.0f;
	bool exists = true;
	bool force_active = false;

	switch (function)
	{
	case _string_id_tread_grind:
		if (vehicle->vehicle.gear != _vehicle_gear_none && vehicle->vehicle.gear != _vehicle_gear_parking)
		{
			match_assert(THIS_FILE, 4145, vehicle_definition);
			magnitude = vehicle_function_safe_divide(fabs(vehicle->vehicle.slide), vehicle_function_variable(vehicle_index, _vehicle_function_variable_maximum_slide));

			real slide_magnitude = magnitude;
			real engine_rpm = vehicle_function_safe_divide(vehicle->vehicle.engine_angular_velocity, vehicle_definition->vehicle.engine_max_angular_velocity);

			magnitude = (slide_magnitude + engine_rpm) * 0.5f;
		}
		break;

	case _string_id_speed_absolute:
		magnitude = vehicle_function_safe_divide(fabs(vehicle->vehicle.speed), vehicle_function_variable(vehicle_index, _vehicle_function_variable_maximum_speed));
		break;

	case _string_id_speed_forward:
		magnitude = vehicle_function_safe_divide(FLOOR(vehicle->vehicle.speed, 0.0f), vehicle_function_variable(vehicle_index, _vehicle_function_variable_maximum_forward_speed));
		break;

	case _string_id_speed_backward:
		magnitude = vehicle_function_safe_divide(fabs(CEILING(vehicle->vehicle.speed, 0.0f)), vehicle_function_variable(vehicle_index, _vehicle_function_variable_maximum_reverse_speed));
		break;

	case _string_id_slide_absolute:
		magnitude = vehicle_function_safe_divide(fabs(vehicle->vehicle.slide), vehicle_function_variable(vehicle_index, _vehicle_function_variable_maximum_slide));
		break;

	case _string_id_slide_left:
		magnitude = vehicle_function_safe_divide(fabs(vehicle->vehicle.slide), vehicle_function_variable(vehicle_index, _vehicle_function_variable_maximum_left_slide));
		break;

	case _string_id_slide_right:
		magnitude = vehicle_function_safe_divide(fabs(vehicle->vehicle.slide), vehicle_function_variable(vehicle_index, _vehicle_function_variable_maximum_right_slide));
		break;

	case _string_id_speed_slide_maximum:
	{
		real speed = vehicle_function_safe_divide(fabs(vehicle->vehicle.speed), vehicle_function_variable(vehicle_index, _vehicle_function_variable_maximum_speed));
		real slide = vehicle_function_safe_divide(fabs(vehicle->vehicle.slide), vehicle_function_variable(vehicle_index, _vehicle_function_variable_maximum_slide));

		magnitude = MAX(speed, slide);
		break;
	}

	case _string_id_turn_absolute:
		magnitude = vehicle_function_safe_divide(fabs(vehicle->vehicle.turn), vehicle_function_variable(vehicle_index, _vehicle_function_variable_maximum_turn));
		break;

	case _string_id_turn_left:
		magnitude = vehicle_function_safe_divide(fabs(vehicle->vehicle.turn), vehicle_function_variable(vehicle_index, _vehicle_function_variable_maximum_left_turn));
		break;

	case _string_id_turn_right:
		magnitude = vehicle_function_safe_divide(fabs(vehicle->vehicle.turn), vehicle_function_variable(vehicle_index, _vehicle_function_variable_maximum_right_turn));
		break;

	case _string_id_jump:
		magnitude = !is_vehicle_braking(vehicle_index)
			&& !TEST_BIT_64(vehicle->unit.control_flags, _unit_control_jump_bit)
			&& !vehicle->vehicle.flags.test(_vehicle_control_e_brake_bit) ? 0.0f : 1.0f;
		break;

	case _string_id_boost:
		magnitude = TEST_BIT_64(vehicle->unit.control_flags, _unit_control_turn_boost_bit) ? 1.0f : unit_compute_boost_fraction(vehicle_index);
		break;

	case _string_id_velocity_air:
		magnitude = magnitude = vehicle_function_safe_divide(magnitude3d(&vehicle->object.translational_velocity), vehicle_function_variable(vehicle_index, _vehicle_function_variable_maximum_speed));
		break;

	case _string_id_velocity_water:
		magnitude = vehicle->object.flags.test_range(_object_partially_under_media_bit, _object_wholly_under_media_bit) ?
			vehicle_function_safe_divide(magnitude3d(&vehicle->object.translational_velocity), vehicle_function_variable(vehicle_index, _vehicle_function_variable_maximum_speed)) : 0.0f;
		break;

	case _string_id_velocity_ground:
		magnitude = vehicle->vehicle.on_ground_ticks > 0 ?
			vehicle_function_safe_divide(magnitude3d(&vehicle->object.translational_velocity), vehicle_function_variable(vehicle_index, _vehicle_function_variable_maximum_speed)) : 0.0f;
		break;

	case _string_id_velocity_forward:
		magnitude = vehicle_function_safe_divide(fabs(dot_product3d(&vehicle->object.translational_velocity, &vehicle->object.forward)), vehicle_function_variable(vehicle_index, _vehicle_function_variable_maximum_speed));
		break;

	case _string_id_velocity_left:
		magnitude = vehicle_function_safe_divide(fabs(triple_product3d(&vehicle->object.up, &vehicle->object.forward, &vehicle->object.translational_velocity)), vehicle_function_variable(vehicle_index, _vehicle_function_variable_maximum_speed));
		break;

	case _string_id_velocity_up:
		magnitude = vehicle_function_safe_divide(fabs(dot_product3d(&vehicle->object.translational_velocity, &vehicle->object.up)), vehicle_function_variable(vehicle_index, _vehicle_function_variable_maximum_speed));
		break;

	case _string_id_left_tread_position:
		match_assert(THIS_FILE, 4212, vehicle_definition);
		magnitude = vehicle_function_safe_divide(vehicle->vehicle.left_tread, vehicle_definition->vehicle.wheel_circumference);
		break;

	case _string_id_right_tread_position:
		match_assert(THIS_FILE, 4216, vehicle_definition);
		magnitude = vehicle_function_safe_divide(vehicle->vehicle.right_tread, vehicle_definition->vehicle.wheel_circumference);
		break;

	case _string_id_left_tread_velocity:
		magnitude = vehicle_function_safe_divide(fabs(vehicle->vehicle.speed - vehicle->vehicle.turn), vehicle_function_variable(vehicle_index, _vehicle_function_variable_maximum_speed));
		break;

	case _string_id_right_tread_velocity:
		magnitude = vehicle_function_safe_divide(fabs(vehicle->vehicle.speed + vehicle->vehicle.turn), vehicle_function_variable(vehicle_index, _vehicle_function_variable_maximum_speed));
		break;

	case _string_id_front_left_tire_position:
	case _string_id_front_right_tire_position:
	case _string_id_back_left_tire_position:
	case _string_id_back_right_tire_position:
		match_assert(THIS_FILE, 4229, vehicle_definition);
		magnitude = vehicle_function_safe_divide(vehicle->vehicle.wheel, vehicle_definition->vehicle.wheel_circumference);
		break;

	case _string_id_front_left_tire_velocity:
	case _string_id_front_right_tire_velocity:
	case _string_id_back_left_tire_velocity:
	case _string_id_back_right_tire_velocity:
		magnitude = vehicle_function_safe_divide(fabs(vehicle->vehicle.speed), vehicle_function_variable(vehicle_index, _vehicle_function_variable_maximum_speed));
		break;

	case _string_id_wingtip_contrail:
	{
		real wingtip_contrail_speed = 0.3f;
		real_vector3d parallel_velocity;
		real_vector3d perpendicular_velocity;

		component_vectors_from_normal3d(&vehicle->object.translational_velocity, &vehicle->object.forward, &parallel_velocity, &perpendicular_velocity);
		magnitude = vehicle_function_safe_divide(magnitude3d(&perpendicular_velocity), wingtip_contrail_speed);
		magnitude = magnitude * magnitude;
		break;
	}

	case _string_id_thrust:
		magnitude = vehicle->vehicle.thrust;
		break;

	case _string_id_hover:
		magnitude = vehicle->vehicle.hover;
		break;

	case _string_id_mean_antigrav:
		magnitude = vehicle->vehicle.mean_antigrav_fraction;
		break;

	case _string_id_engine_hack:
	case _string_id_engine_power:
		match_assert(THIS_FILE, 4259, vehicle_definition);
		if (vehicle_definition->vehicle.type == _vehicle_type_human_jeep || vehicle_definition->vehicle.type == _vehicle_type_human_tank)
		{
			magnitude = vehicle_function_safe_divide(vehicle->vehicle.engine_angular_velocity, vehicle_definition->vehicle.engine_max_angular_velocity);
		}
		else
		{
			real_vector3d const *translational_velocity = vehicle->vehicle.flags.test(_vehicle_engine_hack_bit) ? &vehicle->vehicle.hack_translation : &vehicle->object.translational_velocity;
			real vehicle_speed = vehicle->vehicle.flags.test(_vehicle_engine_hack_bit) ? vehicle->vehicle.hack_speed : vehicle->vehicle.speed;
			real ground_magnitude = vehicle_function_safe_divide(fabs(dot_product3d(translational_velocity, &vehicle->object.forward)), vehicle_function_variable(vehicle_index, _vehicle_function_variable_maximum_speed));
			real airborne_magnitude = vehicle_function_safe_divide(fabs(vehicle_speed), vehicle_function_variable(vehicle_index, _vehicle_function_variable_maximum_forward_speed));
			real airborne_blend = (vehicle->vehicle.airborne_ticks / 5.0f) * 0.5f + 0.5f;

			airborne_blend = PIN(airborne_blend, 0.0f, 1.0f);
			magnitude = (1.0f - airborne_blend) * ground_magnitude + airborne_blend * airborne_magnitude;
		}

		if (function == _string_id_engine_power && vehicle->unit.seat_power[_powered_seat_driver] <= 0.0f)
		{
			magnitude = 0.0f;
			force_active = false;
		}
		else
		{
			force_active = true;
		}
		break;

	case _string_id_engine_rpm:
		match_assert(THIS_FILE, 4296, vehicle_definition);
		magnitude = vehicle_function_safe_divide(vehicle->vehicle.engine_angular_velocity, vehicle_definition->vehicle.engine_max_angular_velocity);
		break;

	case _string_id_wingtip_contrail_new:
	{
		real maximum_fraction = 0.3f;
		real minimum_fraction = 0.15f;
		real velocity = vehicle_function_safe_divide(magnitude3d(&vehicle->object.translational_velocity), vehicle_function_variable(vehicle_index, _vehicle_function_variable_maximum_forward_speed));

		magnitude = vehicle_function_safe_divide(velocity * vehicle->vehicle.thrust - minimum_fraction, maximum_fraction - minimum_fraction);
		break;
	}

	case _string_id_emitting:
		if (unit_action_executing(vehicle_index, _unit_action_emit_ai))
		{
			magnitude = 1.0f;
		}
		else
		{
			magnitude = 0.0f;
		}
		break;

	default:
		exists = false;
		break;
	}

	if (exists)
	{
		magnitude = PIN(magnitude, 0.0f, 1.0f);
		*value = magnitude;
		*active = magnitude > 0.0f || force_active;
	}

	return exists;
}

bool vehicle_moving_near_any_player(long *dangerous_object_index)
{
	long unit_indices[k_maximum_players];
	real_point3d players_centers[k_maximum_players];
	long player_count = 0;

	{
		c_data_iterator<player_datum> player_iterator;

		player_iterator.begin(player_data);
		while (player_iterator.next() && player_count < k_maximum_players)
		{
			player_datum *player = player_iterator.get_datum();

			if (player->unit_index != NONE && unit_get(player->unit_index)->object.parent_object_index == NONE)
			{
				real dummy;

				match_assert(THIS_FILE, 4405, player_count>=0 && player_count<k_maximum_players);
				unit_indices[player_count] = player->unit_index;
				object_get_bounding_sphere(player->unit_index, &players_centers[player_count], &dummy);
				player_count++;
			}
		}
	}

	if (player_count > 0)
	{
		c_object_iterator<vehicle_datum> iterator;

		iterator.begin(_object_mask_vehicle, 0);
		while (iterator.next())
		{
			vehicle_datum *vehicle = iterator.get_datum();

			for (short player_index = 0; player_index < player_count; player_index++)
			{
				if (unit_get(unit_indices[player_index])->object.parent_object_index != iterator.get_index()
					&& distance_squared3d(&players_centers[player_index], &vehicle->object.bounding_sphere_center) < 100.0f
					&& magnitude_squared3d(&vehicle->object.translational_velocity) >= 1.0f)
				{
					*dangerous_object_index = iterator.get_index();
					return true;
				}
			}
		}
	}

	return false;
}

bool vehicle_about_to_detonate_near_any_player(long *dangerous_object_index)
{
	long unit_indices[k_maximum_players];
	real_point3d players_centers[k_maximum_players];
	long player_count = 0;

	{
		c_data_iterator<player_datum> player_iterator;

		player_iterator.begin(player_data);
		while (player_iterator.next())
		{
			player_datum *player = player_iterator.get_datum();

			if (player->unit_index != NONE)
			{
				real dummy;

				match_assert(THIS_FILE, 4462, player_count>=0 && player_count<k_maximum_players);
				unit_indices[player_count] = player->unit_index;
				object_get_bounding_sphere(player->unit_index, &players_centers[player_count], &dummy);
				player_count++;
			}
		}
	}

	if (player_count > 0)
	{
		c_object_iterator<vehicle_datum> iterator;

		iterator.begin(_object_mask_vehicle, 0);
		while (iterator.next())
		{
			vehicle_datum *vehicle = iterator.get_datum();

			for (short player_index = 0; player_index < player_count; player_index++)
			{
				if (unit_get(unit_indices[player_index])->object.parent_object_index != iterator.get_index()
					&& distance_squared3d(&players_centers[player_index], &vehicle->object.bounding_sphere_center) < 100.0f
					&& vehicle->object.damage_flags.test(_object_dead_bit))
				{
					object_damage_section *object_damage_sections;
					long damage_section_count;
					object_damage_sections = (object_damage_section *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(iterator.get_index(), vehicle, &match_assert_return(THIS_FILE, 4493, vehicle)->object.damage_sections, sizeof(object_damage_section), &damage_section_count);

					for (long damage_section_index = 0; damage_section_index < damage_section_count; damage_section_index++)
					{
						if (object_damage_sections[damage_section_index].timed_response_timer > 0)
						{
							*dangerous_object_index = iterator.get_index();
							return true;
						}
					}
				}
			}
		}
	}

	return false;
}

bool vehicle_stuck(long vehicle_index, real_vector3d *approximate_direction)
{
	bool stuck = false;

	return stuck;
}

long vehicle_count_bipeds_killed(long vehicle_index)
{
	long bipeds_killed = 0;

	if (vehicle_index != NONE)
	{
		vehicle_datum *vehicle = vehicle_get(vehicle_index);

		bipeds_killed = vehicle->vehicle.bipeds_killed;
	}

	return bipeds_killed;
}

void vehicle_engine_hack(long vehicle_index, bool enable, real throttle)
{
	vehicle_datum *vehicle = vehicle_try_and_get(vehicle_index);

	if (vehicle)
	{
		if (!unit_is_playing_custom_animation(vehicle_index))
		{
			error(_error_silent, "oops, you should only call vehicle_engine_hack while a custom animation is being played");
		}

		if (enable != vehicle->vehicle.flags.test(_vehicle_engine_hack_bit))
		{
			if (enable)
			{
				vehicle->vehicle.hack_speed = vehicle->vehicle.speed;
			}
			else
			{
				vehicle->vehicle.speed = vehicle->vehicle.hack_speed;
			}

			vehicle->vehicle.flags.set(_vehicle_engine_hack_bit, enable);
		}

		vehicle->vehicle.hack_throttle = throttle;
	}
}

void vehicle_adjust_gravity(long vehicle_index, real_vector3d *gravity_acceleration)
{
	vehicle_datum *vehicle = vehicle_try_and_get(vehicle_index);
	match_assert(THIS_FILE, 4617, vehicle);

	if (vehicle->unit.seat_power[_powered_seat_driver] != 0.0f)
	{
		vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
		match_assert(THIS_FILE, 4622, vehicle_definition);

		match_assert(THIS_FILE, 4624, gravity_acceleration!=NULL);
		scale_vector3d(gravity_acceleration, vehicle_definition->vehicle.physics.gravity_scale, gravity_acceleration);

		switch (vehicle_definition->vehicle.type)
		{
		case _vehicle_type_alien_fighter:
			if (unit_is_boosting(vehicle_index))
			{
				scale_vector3d(gravity_acceleration, 1.0f - ABS(vehicle->unit.throttle.i), gravity_acceleration);
			}
			break;

		case _vehicle_type_human_tank:
		case _vehicle_type_human_jeep:
			if (vehicle_definition->vehicle.physics.friction_points.count > 0)
			{
				long gripping_wheel_count = 0;

				for (long friction_point_index = 0; friction_point_index < vehicle_definition->vehicle.physics.friction_points.count; friction_point_index++)
				{
					if (!TEST_BIT(vehicle->vehicle.slipping_wheels_bit_vector, friction_point_index))
					{
						gripping_wheel_count++;
					}
				}

				if (gripping_wheel_count > vehicle_definition->vehicle.physics.friction_points.count >> 1)
				{
					real up_gravity = dot_product3d(gravity_acceleration, &vehicle->object.up);

					if (up_gravity < 0.0f)
					{
						real off_axis_gravity_scale = 0.45f;
						real_vector3d gravity_along_up_vector;
						real_vector3d gravity_not_along_up;

						scale_vector3d(&vehicle->object.up, up_gravity, &gravity_along_up_vector);
						subtract_vectors3d(gravity_acceleration, &gravity_along_up_vector, &gravity_not_along_up);
						scale_vector3d(&gravity_not_along_up, off_axis_gravity_scale, &gravity_not_along_up);
						add_vectors3d(&gravity_not_along_up, &gravity_along_up_vector, gravity_acceleration);
					}
				}
			}
			break;
		}
	}
}

static void vehicle_update_stopping_fraction(long vehicle_index)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	match_assert(THIS_FILE, 3666, vehicle_definition);
	bool is_throttling;

	if (vehicle_definition->vehicle.type == _vehicle_type_human_jeep)
	{
		is_throttling = ABS(vehicle->unit.throttle.i) > _valid_real_epsilon;
	}
	else
	{
		is_throttling = magnitude_squared3d(&vehicle->unit.throttle) > _valid_real_epsilon * _valid_real_epsilon;
	}

	if ((is_throttling && !is_vehicle_braking(vehicle_index))
		|| vehicle->vehicle.slipping_wheels_bit_vector == MASK(vehicle_definition->vehicle.physics.friction_points.count)
		|| (vehicle->unit.motion_control_unit_index != NONE && magnitude_squared3d(&vehicle->object.translational_velocity) > 1.75f * 1.75f))
	{
		vehicle->vehicle.stopped_ticks = 0;
	}
	else
	{
		vehicle->vehicle.stopped_ticks = CEILING(vehicle->vehicle.stopped_ticks + 1, CHAR_MAX - 1);
	}
}

static void create_vehicle_specific_effects(long vehicle_index)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	match_assert(THIS_FILE, 3698, vehicle_definition);

	switch (vehicle_definition->vehicle.type)
	{
	case _vehicle_type_human_tank:
		break;

	case _vehicle_type_human_jeep:
		break;

	case _vehicle_type_human_boat:
		break;

	case _vehicle_type_human_plane:
		create_pelican_effect(vehicle_index);
		break;

	case _vehicle_type_alien_scout:
		create_ghost_effect(vehicle_index);
		break;
	}
}

static void create_pelican_effect(long vehicle_index)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	match_assert(THIS_FILE, 3727, vehicle_definition);

	if (vehicle_definition->vehicle.special_effect.index != NONE)
	{
		object_marker thrusters[MAXIMUM_THRUSTERS_PER_VEHICLE];
		short hover_count = object_get_markers_by_string_id(vehicle_index, _string_id_hover_thrusters, thrusters, MAXIMUM_THRUSTERS_PER_VEHICLE - 1);
		short jet_count = object_get_markers_by_string_id(vehicle_index, _string_id_jet_thrusters, &thrusters[hover_count], MAXIMUM_THRUSTERS_PER_VEHICLE - hover_count);
		short thruster_index;

		for (thruster_index = 0; thruster_index < hover_count + jet_count; thruster_index++)
		{
			object_marker *thruster = &thrusters[thruster_index];
			real_vector3d direction;
			real power;
			real_vector3d vector;
			collision_result collision;

			_random_vector_in_cone3d(get_local_random_seed_address(), NULL, THIS_FILE, 3745, &thruster->matrix.forward, 0.0f, _pi / 12.0f, &direction);
			power = thruster_index < hover_count ? vehicle->vehicle.hover : vehicle->vehicle.thrust;
			scale_vector3d(&direction, power * 6.0f + 2.0f, &vector);

			if (collision_test_vector(_collision_test_environment_flags, &thruster->matrix.position, &vector, vehicle_index, NONE, &collision))
			{
				s_effect_vector effect_vectors[6];
				real_vector3d normalized_direction = direction;

				normalize3d_with_default(&normalized_direction, global_down3d);
				build_common_effect_vectors(&collision.point, &normalized_direction, &collision.plane.n, effect_vectors);
				effect_new_unattached_from_markers(vehicle_definition->vehicle.special_effect.index, NULL, NULL, NUMBEROF(effect_vectors), effect_vectors, 1.0f - collision.t, _effect_deterministic);
			}
		}
	}
}

static void create_ghost_effect(long vehicle_index)
{
	if (g_enable_ghost_effects)
	{
		vehicle_datum *vehicle = vehicle_get(vehicle_index);
		vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
		match_assert(THIS_FILE, 3789, vehicle_definition);

		if (vehicle_definition->vehicle.special_effect.index != NONE && vehicle->unit.seat_power[_powered_seat_driver] > 0.0f)
		{
			object_marker thrusters[MAXIMUM_THRUSTERS_PER_VEHICLE];
			short hover_thruster_count = object_get_markers_by_string_id(vehicle_index, _string_id_hover_thrusters, thrusters, MAXIMUM_THRUSTERS_PER_VEHICLE - 1);
			short thruster_index;

			for (thruster_index = 0; thruster_index < hover_thruster_count; thruster_index++)
			{
				object_marker *thruster = &thrusters[thruster_index];
				real_vector3d direction;
				real_vector3d vector;
				collision_result collision;

				/* 15.0f is meant in degrees, but the function takes radians */
				_random_vector_in_cone3d(get_local_random_seed_address(), NULL, THIS_FILE, 3806, &thruster->matrix.forward, 0.0f, 15.0f, &direction);
				scale_vector3d(&direction, 1.0f, &vector);

				if (collision_test_vector(_collision_test_environment_flags, &thruster->matrix.position, &vector, vehicle_index, NONE, &collision))
				{
					real effect_intensity = PIN((1.0f - collision.t) * vehicle->unit.seat_power[_powered_seat_driver] * (-thruster->matrix.forward.k), 0.0f, 1.0f);

					if (effect_intensity > 0.0f)
					{
						real_point3d midpoint;
						s_effect_vector effect_vectors[7];
						real_vector3d normalized_direction;

						midpoint.x = (collision.point.x + thruster->matrix.position.x) * 0.5f;
						midpoint.y = (collision.point.y + thruster->matrix.position.y) * 0.5f;
						midpoint.z = (collision.point.z + thruster->matrix.position.z) * 0.5f;

						normalized_direction = direction;
						normalize3d_with_default(&normalized_direction, global_down3d);
						build_common_effect_vectors(&collision.point, &normalized_direction, &collision.plane.n, effect_vectors);

						effect_vectors[6].name = _string_id_midpoint;
						effect_vectors[6].position = midpoint;
						reflect_vector3d(&normalized_direction, &collision.plane.n, &effect_vectors[6].forward);

						effect_new_unattached_from_markers(vehicle_definition->vehicle.special_effect.index, NULL, NULL, NUMBEROF(effect_vectors), effect_vectors, effect_intensity, _effect_deterministic);
					}
				}
			}
		}
	}
}

static void create_crashing_effects(long vehicle_index, real_vector3d const *old_velocity, s_havok_vehicle_physics_instance *instance)
{
}

static bool update_suspension(long vehicle_index, bool interpolate)
{
	bool compressed = false;
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	match_assert(THIS_FILE, 3922, vehicle_definition);
	s_havok_vehicle_physics_definition const *physics = &vehicle_definition->vehicle.physics;
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(vehicle_index, vehicle, &match_assert_return(THIS_FILE, 3925, vehicle)->object.animation_manager);
	long const k_update_frequency = 4;

	if (!TEST_BIT(physics->flags, _havok_vehicle_physics_definition_invalid_bit))
	{
		suspension_animation_iterator iterator;
		real maximum_displacement = 0.0f;
		object_region_information *region_information;
		long region_count;
		bool suspensions_changed;

		object_get_region_information(vehicle_index, &region_count, NULL, NULL, &region_information);
		suspensions_changed = false;

		while (animation_manager->find_next_vehicle_suspension(&iterator))
		{
			real old_suspension_fraction;
			real measured_compression;
			object_marker marker;
			short count;

			match_assert(THIS_FILE, 3942, iterator.suspension_index>=0 && iterator.suspension_index<MAXIMUM_NUMBER_OF_SUSPENSION_ANIMATIONS);
			old_suspension_fraction = dequantize_byte_to_real(0.0f, 1.0f, vehicle->vehicle.suspension[iterator.suspension_index]);
			count = object_get_markers_by_string_id(vehicle_index, iterator.marker_name, &marker, 1);

			if (count == 1 && iterator.marker_name != _string_id_empty_string)
			{
				bool suspension_destroyed = false;

				for (long friction_point_index = 0; friction_point_index < physics->friction_points.count; friction_point_index++)
				{
					s_friction_point_definition *friction_point_definition = TAG_BLOCK_GET_ELEMENT(&physics->friction_points, friction_point_index, s_friction_point_definition);

					if (friction_point_definition->destroyed_region_name == iterator.region_name && friction_point_definition->destroyed_runtime_region_index != NONE)
					{
						match_assert(THIS_FILE, 3960, IN_RANGE(friction_point_definition->destroyed_runtime_region_index, 0, region_count-1));
						if (region_information[friction_point_definition->destroyed_runtime_region_index].region_state >= friction_point_definition->model_state_friction_point_destroyed)
						{
							suspension_destroyed = true;
						}
						break;
					}
				}

				{
					s_havok_ray_test ray_test;
					real offset = suspension_destroyed ? iterator.destroyed_offset : iterator.offset;
					real compression_distance = suspension_destroyed ? iterator.destroyed_compression_distance : iterator.compression_distance;
					real extension_distance = suspension_destroyed ? iterator.destroyed_extension_distance : iterator.extension_distance;

					ray_test.start_point = marker.matrix.position;
					ray_test.vector = vehicle->object.up;
					point_from_line3d(&ray_test.start_point, &ray_test.vector, offset, &ray_test.start_point);
					scale_vector3d(&ray_test.vector, -extension_distance, &ray_test.vector);

					if (marker.node_index == 0)
					{
						if (!interpolate || (game_time_get() + iterator.suspension_index) % k_update_frequency == 0)
						{
							if (havok_ray_cast_in_aabb_phantom(vehicle->object.havok_component_index, &ray_test))
							{
								measured_compression = 1.0f - (extension_distance * ray_test.t - compression_distance) / (extension_distance - compression_distance);
								measured_compression = PIN(measured_compression, 0.0f, 1.0f);
							}
							else
							{
								measured_compression = collision_test_point(_collision_test_for_vehicles_flags, &ray_test.start_point, vehicle_index, NONE) ? 1.0f : 0.0f;
							}
							vehicle->vehicle.suspension_last_measurement[iterator.suspension_index] = quantize_real_to_byte_lower_bound(0.0f, 1.0f, measured_compression);
						}
						else
						{
							measured_compression = dequantize_byte_to_real(0.0f, 1.0f, vehicle->vehicle.suspension_last_measurement[iterator.suspension_index]);
						}
					}
					else
					{
						measured_compression = 0.0f;
					}
				}

				maximum_displacement = MAX(measured_compression - old_suspension_fraction, maximum_displacement);
				real new_compression = interpolate ? 0.5f * measured_compression + 0.5f * old_suspension_fraction : measured_compression;
				long new_suspension_value = quantize_real_to_byte_lower_bound(0.0f, 1.0f, new_compression);
				if (vehicle->vehicle.suspension[iterator.suspension_index] != new_suspension_value)
				{
					suspensions_changed = true;
					vehicle->vehicle.suspension[iterator.suspension_index] = (unsigned char)new_suspension_value;
				}
			}
		}

		{
			real displacement_threshold = 0.3f;
			real displacement_maximum = 0.9f;

			if (vehicle_definition->vehicle.suspension_sound.index != NONE && maximum_displacement > displacement_threshold && interpolate)
			{
				real effect_scale = (maximum_displacement - displacement_threshold) / (displacement_maximum - displacement_threshold);

				object_impulse_sound_new(vehicle_index, vehicle_definition->vehicle.suspension_sound.index, NONE, global_origin3d, global_forward3d, PIN(effect_scale, 0.0f, 1.0f));
				compressed = true;
			}
		}

		if (suspensions_changed)
		{
			object_set_requires_motion(vehicle_index);
		}
	}

	vehicle->vehicle.flags.set(_vehicle_suspension_uninitialized_bit, interpolate);

	return compressed;
}

static void compute_airborne_ticks(long vehicle_index, s_havok_vehicle_physics_instance *instance)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	match_assert(THIS_FILE, 4060, vehicle_definition);
	s_havok_vehicle_physics_definition const *physics = &vehicle_definition->vehicle.physics;
	real maximum_upside_down_up_k = vehicle_definition->vehicle.type == _vehicle_type_alien_fighter ? -0.075f : 0.0f;
	bool on_ground = false;

	if (vehicle->vehicle.airborne_ticks < UNSIGNED_CHAR_MAX)
	{
		vehicle->vehicle.airborne_ticks += 1;
	}

	for (long anti_gravity_point_index = 0; anti_gravity_point_index < physics->anti_gravity_points.count; anti_gravity_point_index++)
	{
		s_anti_gravity_vehicle_physics_point_datum *anti_gravity_point = &instance->anti_gravity_points[anti_gravity_point_index];

		if (anti_gravity_point->anti_gravitating)
		{
			vehicle->vehicle.airborne_ticks = 0;
			break;
		}
	}

	for (long friction_point_index = 0; friction_point_index < physics->friction_points.count; friction_point_index++)
	{
		s_friction_vehicle_physics_point_datum *friction_point = &instance->friction_points[friction_point_index];

		if (friction_point->on_ground)
		{
			on_ground = true;
			break;
		}
	}

	if (vehicle->object.havok_component_index != NONE)
	{
		c_havok_component *havok_component = havok_component_get(vehicle->object.havok_component_index);

		if (havok_component->get_contact_point_count() != 0)
		{
			on_ground = true;
		}
	}

	if (on_ground)
	{
		if (vehicle->vehicle.on_ground_ticks < UNSIGNED_CHAR_MAX)
		{
			vehicle->vehicle.on_ground_ticks += 1;
		}
		vehicle->vehicle.airborne_ticks = 0;
	}
	else
	{
		vehicle->vehicle.on_ground_ticks = 0;
	}

	if (on_ground && vehicle->object.up.k < maximum_upside_down_up_k)
	{
		if (vehicle->vehicle.upside_down_on_ground_ticks < UNSIGNED_CHAR_MAX)
		{
			vehicle->vehicle.upside_down_on_ground_ticks += 1;
		}
	}
	else
	{
		vehicle->vehicle.upside_down_on_ground_ticks = 0;
	}
}

static real vehicle_function_safe_divide(real numerator, real divisor)
{
	real result = 0.0f;

	if (fabs(divisor) > _valid_real_epsilon)
	{
		result = numerator / divisor;
	}

	return result;
}

static real vehicle_function_variable(long vehicle_index, e_vehicle_function_variable variable)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	match_assert(THIS_FILE, 4359, vehicle_definition);
	real value = 0.0f;

	switch (variable)
	{
	case _vehicle_function_variable_maximum_forward_speed:
		value = fabs(vehicle_definition->vehicle.speed.maximum_forward_speed);
		break;

	case _vehicle_function_variable_maximum_reverse_speed:
		value = fabs(vehicle_definition->vehicle.speed.maximum_reverse_speed);
		break;

	case _vehicle_function_variable_maximum_speed:
		value = MAX(fabs(vehicle_definition->vehicle.speed.maximum_forward_speed), fabs(vehicle_definition->vehicle.speed.maximum_reverse_speed));
		break;

	case _vehicle_function_variable_maximum_left_slide:
		value = fabs(vehicle_definition->vehicle.slide.maximum_forward_speed);
		break;

	case _vehicle_function_variable_maximum_right_slide:
		value = fabs(vehicle_definition->vehicle.slide.maximum_reverse_speed);
		break;

	case _vehicle_function_variable_maximum_slide:
		value = MAX(fabs(vehicle_definition->vehicle.slide.maximum_forward_speed), fabs(vehicle_definition->vehicle.slide.maximum_reverse_speed));
		break;

	case _vehicle_function_variable_maximum_left_turn:
		value = fabs(DEGREES_TO_RADIANS(vehicle_definition->vehicle.turn.maximum_position));
		break;

	case _vehicle_function_variable_maximum_right_turn:
		value = fabs(DEGREES_TO_RADIANS(vehicle_definition->vehicle.turn.minimum_position));
		break;

	case _vehicle_function_variable_maximum_turn:
		value = MAX(fabs(DEGREES_TO_RADIANS(vehicle_definition->vehicle.turn.maximum_position)), fabs(DEGREES_TO_RADIANS(vehicle_definition->vehicle.turn.minimum_position)));
		break;

	default:
		match_unreachable(THIS_FILE, 4377);
		break;
	}

	return value;
}
