#include "mcc/vista.h"

/*
VEHICLES.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/sector.h"
#include "animations/animation_channel.h"
#include "animations/animation_definitions.h"
#include "animations/animation_manager.h"
#include "cache/cache_files.h"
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

#undef memset

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\units\\vehicles.cpp"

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

bool vehicle_update_flipping(long vehicle_index);
void vehicle_deplete_function_variables(long vehicle_index);
void vehicle_degrade_variable(real *variable, real degrade_rate, real minimum);
void vehicle_impulse_channel_node_preprocess_callback(long vehicle_index, render_model_definition const *render_model, c_animation_channel *animation_channel, real scalar_x, real scalar_y, real blend_weight, void *user_data);
static void vehicle_process_animation_channels(long vehicle_index, vehicle_animation_channel_callback callback, void *user_data);
real compute_fractional_value_between_limits(real value, real maximum, real minimum);
void vehicle_impulse_channel_render_debug_callback(long vehicle_index, render_model_definition const *render_model, c_animation_channel *animation_channel, real scalar_x, real scalar_y, real blend_weight, void *user_data);
void update_hover_physics(long vehicle_index, s_havok_vehicle_physics_instance *instance);
void update_human_tank_physics(long vehicle_index, s_havok_vehicle_physics_instance *instance);
short vehicle_engine_get_desired_gear(long vehicle_index, real input_throttle);
void vehicle_update_engine(long vehicle_index, real input_throttle, short desired_gear);
real vehicle_get_gear_ratio(long vehicle_index, short gear);
real vehicle_get_torque_from_angular_velocity(long vehicle_index, short gear, real angular_velocity, real throttle);
real vehicle_get_torque_from_torque_curve_definition(long vehicle_index, real angular_velocity, s_toruqe_curve const *torque_definition);
void vehicle_post_physics_update_engine(long vehicle_index, s_havok_vehicle_physics_instance *instance);
real vehicle_get_wheel_ground_speed(long vehicle_index, short gear);
void update_human_jeep_physics(long vehicle_index, s_havok_vehicle_physics_instance *instance);
void update_human_boat_physics(long vehicle_index, s_havok_vehicle_physics_instance *instance);
void update_human_plane_physics(long vehicle_index, s_havok_vehicle_physics_instance *instance);
void update_alien_scout_physics(long vehicle_index, s_havok_vehicle_physics_instance *instance, real steering);
static real vehicle_trick_duration(long vehicle_index);
void update_alien_fighter_physics(long vehicle_index, s_havok_vehicle_physics_instance *instance);
bool vehicle_can_select_new_trick(long vehicle_index);
real vehicle_compute_vehicle_trick_t(long vehicle_index);
e_vehicle_trick_type vehicle_compute_new_trick_type(long vehicle_index);
bool vehicle_compute_reference_and_trick_rotation(long vehicle_index, s_havok_vehicle_physics_instance const *instance, real_matrix3x3 *reference_rotation, real_matrix3x3 *trick_rotation);
void update_turret_physics(long vehicle_index, s_havok_vehicle_physics_instance *instance);
void update_vehicle_braking(long vehicle_index);
bool is_vehicle_braking(long vehicle_index);
real vehicle_calculate_stopping_fraction(long vehicle_index);
void vehicle_update_stopping_fraction(long vehicle_index);
void create_vehicle_specific_effects(long vehicle_index);
void create_pelican_effect(long vehicle_index);
void create_ghost_effect(long vehicle_index);
void create_crashing_effects(long vehicle_index, real_vector3d const *old_velocity, s_havok_vehicle_physics_instance *instance);
bool update_suspension(long vehicle_index, bool interpolate);
void compute_airborne_ticks(long vehicle_index, s_havok_vehicle_physics_instance *instance);
real vehicle_function_safe_divide(real numerator, real divisor);
real vehicle_function_variable(long vehicle_index, e_vehicle_function_variable variable);
real_vector3d *compute_acceleration(real_vector3d const *current_velocity, real_vector3d const *desired_velocity, real maximum_acceleration, real maximum_deceleration, real_vector3d *acceleration, real dt);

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

__declspec(noinline) float normalize3d(union real_vector3d *v);
__declspec(noinline) bool limit3d(union real_vector3d *vector, float length);

/* ---------- code */

void vehicles_initialize(void)
{
	status_lines_initialize(vehicle_status_meters, &vehicle_status_display, NUMBEROF(vehicle_status_meters));
}

void vehicles_initialize_for_new_map(void);

void vehicles_dispose_from_old_map(void);

void vehicles_dispose(void);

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
	memset(vehicle->vehicle.suspension, 0, sizeof(vehicle->vehicle.suspension));
	memset(vehicle->vehicle.suspension_last_measurement, 0, sizeof(vehicle->vehicle.suspension_last_measurement));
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
		steering = steering_sign * overdampen_cusp * powf(normalized_steering, overdampen_exponent);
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
	match_assert(THIS_FILE, 511, vehicle_definition);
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

bool vehicle_should_override_deactivation(long vehicle_index);

bool vehicle_update(long vehicle_index);

bool vehicle_update_flipping(long vehicle_index);

void vehicle_deplete_function_variables(long vehicle_index);

void vehicle_degrade_variable(real *variable, real degrade_rate, real minimum)
{
	match_assert(THIS_FILE, 755, variable!=NULL);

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
	match_assert(THIS_FILE, 1439, vehicle_definition);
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

void vehicle_impulse_channel_node_preprocess_callback(long vehicle_index, render_model_definition const *render_model, c_animation_channel *animation_channel, real scalar_x, real scalar_y, real blend_weight, void *user_data)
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
	match_assert(THIS_FILE, 1275, callback);

	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition const *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	match_assert(THIS_FILE, 1279, vehicle_definition);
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
					match_assert(THIS_FILE, 1394, iterator.suspension_index>=0 && iterator.suspension_index<MAXIMUM_NUMBER_OF_SUSPENSION_ANIMATIONS);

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

real compute_fractional_value_between_limits(real value, real maximum, real minimum)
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

void vehicle_impulse_channel_render_debug_callback(long vehicle_index, render_model_definition const *render_model, c_animation_channel *animation_channel, real scalar_x, real scalar_y, real blend_weight, void *user_data)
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

bool vehicle_causes_collision_damage(long vehicle_index);

bool vehicle_build_update(long vehicle_index, void *buffer, short *offset, short size);

bool vehicle_parse_update(long vehicle_index, void *buffer, short *offset, short size);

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

void vehicle_find_pathfinding_location(long vehicle_index, long *surface_index_ref, long *sector_index_ref, real_point3d *pathfinding_point_ref, long *object_index_ref, unsigned long *bsp_reference_ref);

bool vehicle_can_be_teleported(long vehicle_index)
{
	vehicle_datum const *vehicle = vehicle_get(vehicle_index);
	vehicle_definition const *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	bool can_be_teleported = false;

	match_assert(THIS_FILE, 1737, vehicle_definition);

	if (vehicle_definition->vehicle.type != _vehicle_type_turret)
	{
		can_be_teleported = true;
	}

	return can_be_teleported;
}

bool vehicle_physics_disabled(long vehicle_index);

void vehicle_enable_ghost_effects(bool enable);

void update_hover_physics(long vehicle_index, s_havok_vehicle_physics_instance *instance);

void update_human_tank_physics(long vehicle_index, s_havok_vehicle_physics_instance *instance);

short vehicle_engine_get_desired_gear(long vehicle_index, real input_throttle);

void vehicle_update_engine(long vehicle_index, real input_throttle, short desired_gear);

real vehicle_get_gear_ratio(long vehicle_index, short gear)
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
		match_assert(THIS_FILE, 1827, vehicle_definition);
		s_vehicle_gear const *gear_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1828, vehicle_definition)->vehicle.gears, gear, s_vehicle_gear);
		match_assert(THIS_FILE, 1829, gear_definition);

		gear_ratio = gear_definition->gear_ratio;
	}
	}

	return gear_ratio;
}

real vehicle_get_torque_from_angular_velocity(long vehicle_index, short gear, real angular_velocity, real throttle);

real vehicle_get_torque_from_torque_curve_definition(long vehicle_index, real angular_velocity, s_toruqe_curve const *torque_definition)
{
	match_assert(THIS_FILE, 1867, torque_definition != NULL);

	vehicle_datum const *vehicle = vehicle_get(vehicle_index);
	vehicle_definition const *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	match_assert(THIS_FILE, 1871, vehicle_definition);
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

void vehicle_post_physics_update_engine(long vehicle_index, s_havok_vehicle_physics_instance *instance);

real vehicle_get_wheel_ground_speed(long vehicle_index, short gear);

void update_human_jeep_physics(long vehicle_index, s_havok_vehicle_physics_instance *instance);

void update_human_boat_physics(long vehicle_index, s_havok_vehicle_physics_instance *instance);

void update_human_plane_physics(long vehicle_index, s_havok_vehicle_physics_instance *instance);

void update_alien_scout_physics(long vehicle_index, s_havok_vehicle_physics_instance *instance, real steering);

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

	match_assert(THIS_FILE, 3291, IN_RANGE(vehicle_trick_type, 0, k_vehicle_trick_type_count-1));

	vehicle->vehicle.trick_type = vehicle_trick_type;
	vehicle->vehicle.trick_ticks = 0;
	simulation_request_vehicle_trick(vehicle_index, vehicle_trick_type);

	return true;
}

void update_alien_fighter_physics(long vehicle_index, s_havok_vehicle_physics_instance *instance);

real_vector3d *compute_acceleration(real_vector3d const *current_velocity, real_vector3d const *desired_velocity, real maximum_acceleration, real maximum_deceleration, real_vector3d *acceleration, real dt)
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

bool vehicle_can_select_new_trick(long vehicle_index);

__declspec(noinline) real vehicle_compute_vehicle_trick_t(long vehicle_index)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	real trick_time = game_ticks_to_seconds((real)vehicle->vehicle.trick_ticks);
	real trick_duration = vehicle_trick_duration(vehicle_index);
	real t = 0.0f;

	if (trick_time < trick_duration)
	{
		match_assert(THIS_FILE, 3131, trick_duration>_valid_real_epsilon);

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

e_vehicle_trick_type vehicle_compute_new_trick_type(long vehicle_index);

bool vehicle_compute_reference_and_trick_rotation(long vehicle_index, s_havok_vehicle_physics_instance const *instance, real_matrix3x3 *reference_rotation, real_matrix3x3 *trick_rotation)
{
	match_assert(THIS_FILE, 3212, instance!=NULL);
	match_assert(THIS_FILE, 3213, reference_rotation!=NULL);
	match_assert(THIS_FILE, 3214, trick_rotation!=NULL);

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
			match_unreachable(THIS_FILE, 3271);
		}

		cross_product3d(&trick_rotation->up, &trick_rotation->forward, &trick_rotation->left);
	}
	else
	{
		*trick_rotation = instance->world_matrix.matrix3x3;
	}

	return is_executing_trick;
}

void update_turret_physics(long vehicle_index, s_havok_vehicle_physics_instance *instance);

void update_vehicle_braking(long vehicle_index);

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

bool is_vehicle_braking(long vehicle_index)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);

	return vehicle->vehicle.braking_ticks != 0 &&
		(game_ticks_to_seconds((real)vehicle->vehicle.braking_ticks) < 0.5f || TEST_BIT_64(vehicle->unit.control_flags, _unit_control_vehicle_brake_bit));
}

bool vehicle_is_flipped(long vehicle_index);

bool vehicle_is_stopped(long vehicle_index)
{
	real stopping_fraction = vehicle_calculate_stopping_fraction(vehicle_index);

	return stopping_fraction == 1.0f;
}

__declspec(noinline) real vehicle_calculate_stopping_fraction(long vehicle_index)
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

bool vehicle_compute_function_value(long vehicle_index, string_id function, real *value, bool *active);

bool vehicle_moving_near_any_player(long *dangerous_object_index);

bool vehicle_about_to_detonate_near_any_player(long *dangerous_object_index);

bool vehicle_stuck(long vehicle_index, real_vector3d *approximate_direction);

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
	match_assert(THIS_FILE, 4655, vehicle);

	if (vehicle->unit.seat_power[_powered_seat_driver] != 0.0f)
	{
		vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
		match_assert(THIS_FILE, 4660, vehicle_definition);

		match_assert(THIS_FILE, 4662, gravity_acceleration!=NULL);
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

void vehicle_update_stopping_fraction(long vehicle_index)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	match_assert(THIS_FILE, 3695, vehicle_definition);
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

void create_vehicle_specific_effects(long vehicle_index);

void create_pelican_effect(long vehicle_index);

void create_ghost_effect(long vehicle_index);

void create_crashing_effects(long vehicle_index, real_vector3d const *old_velocity, s_havok_vehicle_physics_instance *instance);

bool update_suspension(long vehicle_index, bool interpolate)
{
	bool compressed = false;
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	match_assert(THIS_FILE, 3951, vehicle_definition);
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

			match_assert(THIS_FILE, 3971, iterator.suspension_index>=0 && iterator.suspension_index<MAXIMUM_NUMBER_OF_SUSPENSION_ANIMATIONS);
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
						match_assert(THIS_FILE, 3989, IN_RANGE(friction_point_definition->destroyed_runtime_region_index, 0, region_count-1));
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

void compute_airborne_ticks(long vehicle_index, s_havok_vehicle_physics_instance *instance);

real vehicle_function_safe_divide(real numerator, real divisor);

real vehicle_function_variable(long vehicle_index, e_vehicle_function_variable variable);




bool vehicle_is_flipped(long vehicle_index)
{
	s_game_globals_player_control *constants = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_control, 0, s_game_globals_player_control);
	match_assert(THIS_FILE, 3657, constants);
	real minimum_flipping_cosine = cosine(_pi / 2.0f - constants->minimum_vehicle_flipping_angle);
	bool flipped = vehicle_get(vehicle_index)->object.up.k < minimum_flipping_cosine;

	return flipped;
}

void vehicle_enable_ghost_effects(bool enable)
{
	g_enable_ghost_effects = enable;
}

void create_pelican_effect(long vehicle_index)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	match_assert(THIS_FILE, 3756, vehicle_definition);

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

			_random_vector_in_cone3d(get_local_random_seed_address(), NULL, THIS_FILE, 3774, &thruster->matrix.forward, 0.0f, _pi / 12.0f, &direction);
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

void create_ghost_effect(long vehicle_index)
{
	if (g_enable_ghost_effects)
	{
		vehicle_datum *vehicle = vehicle_get(vehicle_index);
		vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
		match_assert(THIS_FILE, 3818, vehicle_definition);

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
				_random_vector_in_cone3d(get_local_random_seed_address(), NULL, THIS_FILE, 3835, &thruster->matrix.forward, 0.0f, 15.0f, &direction);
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

void compute_airborne_ticks(long vehicle_index, s_havok_vehicle_physics_instance *instance)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	match_assert(THIS_FILE, 4089, vehicle_definition);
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

bool vehicle_should_override_deactivation(long vehicle_index)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	match_assert(THIS_FILE, 741, vehicle_definition);

	return (vehicle_definition->vehicle.flags.test(_vehicle_speed_wakes_physics_bit) && (vehicle->vehicle.speed != 0.0f || vehicle->vehicle.gear != _vehicle_gear_parking)) ||
		(vehicle_definition->vehicle.flags.test(_vehicle_turn_wakes_physics_bit) && vehicle->vehicle.turn != 0.0f) ||
		(vehicle_definition->vehicle.flags.test(_vehicle_driver_power_wakes_physics_bit) && vehicle->unit.seat_power[_powered_seat_driver] != 0.0f) ||
		(vehicle_definition->vehicle.flags.test(_vehicle_gunner_power_wakes_physics_bit) && vehicle->unit.seat_power[_powered_seat_gunner] != 0.0f) ||
		(vehicle_definition->vehicle.flags.test(_vehicle_slide_wakes_physics_bit) && vehicle->vehicle.slide != 0.0f);
}

bool vehicle_update_flipping(long vehicle_index)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	bool awake = false;

	if (vehicle->vehicle.flags.test(_vehicle_upending_bit) &&
		vehicle->vehicle.upending_type != _vehicle_not_upending &&
		vehicle->vehicle.upending_ticks < game_seconds_to_ticks_round(2.0f) &&
		vehicle->object.up.k <= 0.9f)
	{
		match_assert(THIS_FILE, 667, vehicle_definition);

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

bool vehicle_causes_collision_damage(long vehicle_index)
{
	vehicle_datum const *vehicle = vehicle_get(vehicle_index);
	vehicle_definition const *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	match_assert(THIS_FILE, 1484, vehicle_definition);

	return vehicle_definition->vehicle.flags.test(_vehicle_causes_collision_damage_bit);
}

bool vehicle_physics_disabled(long vehicle_index)
{
	vehicle_datum const *vehicle = vehicle_get(vehicle_index);
	vehicle_definition const *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	bool physics_disabled = false;

	if (vehicle->object.damage_flags.test(_object_dead_bit))
	{
		match_assert(THIS_FILE, 1756, vehicle_definition);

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

				match_assert(THIS_FILE, 4443, player_count>=0 && player_count<k_maximum_players);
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

				match_assert(THIS_FILE, 4500, player_count>=0 && player_count<k_maximum_players);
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
					object_damage_sections = (object_damage_section *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(iterator.get_index(), vehicle, &match_assert_return(THIS_FILE, 4531, vehicle)->object.damage_sections, sizeof(object_damage_section), &damage_section_count);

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
