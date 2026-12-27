/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/profile.h"
#include "animations/animation_graph_definitions.h"
#include "animations/animation_navigator.h"
#include "effects/effects.h"
#include "effects/material_effect_definitions.h"
#include "effects/material_effects.h"
#include "game/game.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/materials.h"
#include "game/player_control.h"
#include "game/players.h"
#include "input/controllers.h"
#include "input/input.h"
#include "input/input_xbox.h"
#include "main/console.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "models/render_model_definitions.h"
#include "models/render_models.h"
#include "objects/damage.h"
#include "objects/object_scenario_definitions.h"
#include "objects/objects.h"
#include "physics/collision_bsp.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "physics/physics.h"
#include "physics/physics_constants.h"
#include "physics/physics_definitions.h"
#include "physics/physics_variables.h"
#include "render/old_render_debug.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/unit_control.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\units\\vehicles.cpp"

enum
{
	MAXIMUM_THRUSTERS_PER_VEHICLE = 16
};

/* vehicle_status_meters */
enum
{
	_vehicle_status_meter_turn = 0,
	_vehicle_status_meter_speed,
	_vehicle_status_meter_gamepad,
	_vehicle_status_meter_physics,
	_vehicle_status_meter_angle,
	NUMBER_OF_VEHICLE_STATUS_METERS
};

/* ---------- macros */

#define DEGREES_TO_RADIANS(degrees) ((degrees) * 0.0174532925f)

/* ---------- prototypes */

static void update_hover_physics(long vehicle_index, powered_mass_point_datum *powered_mass_points, mass_point_datum *mass_points);
static void update_human_tank_physics(long vehicle_index, powered_mass_point_datum *powered_mass_points, mass_point_datum *mass_points);
static void update_human_jeep_physics(long vehicle_index, powered_mass_point_datum *powered_mass_points, mass_point_datum *mass_points);
static void update_human_boat_physics(long vehicle_index, powered_mass_point_datum *powered_mass_points, mass_point_datum *mass_points);
static void update_human_plane_physics(long vehicle_index, powered_mass_point_datum *powered_mass_points, mass_point_datum *mass_points);
static void update_alien_scout_physics(long vehicle_index, real steering, powered_mass_point_datum *powered_mass_points, mass_point_datum *mass_points);
static void update_alien_fighter_physics(long vehicle_index, powered_mass_point_datum *powered_mass_points, mass_point_datum *mass_points);
static real_vector3d *compute_acceleration(real_vector3d const *current_velocity, real_vector3d const *desired_velocity, real maximum_acceleration, real maximum_deceleration, real_vector3d *acceleration);
static void update_turret_physics(long vehicle_index, powered_mass_point_datum *powered_mass_points, mass_point_datum *mass_points);
static void slowly_stop_vehicle(long vehicle_index);
static void create_vehicle_specific_effects(long vehicle_index);
static void create_pelican_effect(long vehicle_index);
static void create_ghost_effect(long vehicle_index);
static void create_crashing_effects(long vehicle_index, real_vector3d const *old_velocity, mass_point_datum *mass_points);
static bool update_suspension(long vehicle_index);
static void create_slipping_effects(long vehicle_index, powered_mass_point_datum *powered_mass_points, mass_point_datum *mass_points);
static void compute_airborne_ticks(long vehicle_index, powered_mass_point_datum *powered_mass_points, mass_point_datum *mass_points);

/* ---------- globals */

bool debug_objects_vehicle_powered_mass_points;
status_line vehicle_status_meters[NUMBER_OF_VEHICLE_STATUS_METERS];
bool vehicle_status_display;
real non_linear_turning = 1.5f;

/* ---------- code */

void vehicles_initialize(void)
{
	status_line_initialize(vehicle_status_meters, &vehicle_status_display, NUMBER_OF_VEHICLE_STATUS_METERS);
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
	object_add_scenario_permutation(vehicle_index, &scenario_vehicle->permutation);
}

void vehicle_reset(long vehicle_index)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);

	vehicle->vehicle.flags = 0;
	vehicle->vehicle.stop_time = 0;
	vehicle->vehicle.airborne_ticks = 0;
	vehicle->vehicle.upending_type = _vehicle_not_upending;
	vehicle->vehicle.upending_ticks = 0;
	vehicle->vehicle.on_ground_ticks = 0;
	vehicle->vehicle.speed = 0.0f;
	vehicle->vehicle.slide = 0.0f;
	vehicle->vehicle.turn = 0.0f;
	vehicle->vehicle.wheel = 0.0f;
	vehicle->vehicle.left_tread = 0.0f;
	vehicle->vehicle.right_tread = 0.0f;
	vehicle->vehicle.thrust = 0.0f;
	vehicle->vehicle.hover = 0.0f;
	csmemset(vehicle->vehicle.suspension, 0, sizeof(vehicle->vehicle.suspension));
	set_real_vector3d(&vehicle->vehicle.collision_force, 0.0f, 0.0f, 0.0f);
	set_real_vector3d(&vehicle->vehicle.collision_torque, 0.0f, 0.0f, 0.0f);
	vehicle->vehicle.stuck_mass_point_flags = 0;
	vehicle->vehicle.bipeds_killed = 0;
}

bool vehicle_new(long vehicle_index)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	s_model_definition *model_definition = model_definition_get(vehicle_definition->object.model.index);

	vehicle_reset(vehicle_index);
	vehicle->vehicle.squad_index = NONE;
	vehicle->vehicle.next_vehicle_index = NONE;

	if (model_definition->physics.index != NONE)
	{
		SET_FLAG(vehicle->object.flags, _object_at_rest_bit, false);
		vehicle->object.position.z += 0.5f * vehicle_definition->object.bounding_radius;
	}
	else
	{
		SET_FLAG(vehicle->object.flags, _object_at_rest_bit, true);
	}

	return true;
}

void vehicle_delete(long vehicle_index)
{
}

void vehicle_update_control_classic(long vehicle_index, real *steering_reference)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	real_vector3d left;
	real steering;
	real desired_turn;

	cross_product3d(&vehicle->object.up, &vehicle->object.forward, &left);
	steering = arctangent(dot_product3d(&vehicle->unit.desired_facing_vector, &left), dot_product3d(&vehicle->unit.desired_facing_vector, &vehicle->object.forward));

	if (TEST_FLAG(vehicle->vehicle.flags, _vehicle_control_jump_bit))
	{
		physics_variable_speed_update_seek(&vehicle->vehicle.speed, &vehicle_definition->vehicle.speed, 0.0f, 1.0f);
		physics_variable_speed_update_seek(&vehicle->vehicle.slide, &vehicle_definition->vehicle.slide, 0.0f, 1.0f);
	}
	else
	{
		/* an original bug: the slide takes its fraction of the speed */
		physics_variable_speed_update_seek(&vehicle->vehicle.speed, &vehicle_definition->vehicle.speed, physics_variable_speed_from_fraction(&vehicle_definition->vehicle.speed, vehicle->unit.throttle.i), 1.0f);
		physics_variable_speed_update_seek(&vehicle->vehicle.slide, &vehicle_definition->vehicle.slide, physics_variable_speed_from_fraction(&vehicle_definition->vehicle.speed, vehicle->unit.throttle.j), 1.0f);
	}

	desired_turn = vehicle->vehicle.speed < 0.0f ? -steering : steering;
	physics_variable_position_update_seek_unit_conversion(&vehicle->vehicle.turn, &vehicle_definition->vehicle.turn, _pi / 180.0f, false, desired_turn, (vehicle_definition->vehicle.turn_rate * (_pi / 180.0f)) * SECONDS_PER_TICK);

	*steering_reference = steering;
}

void vehicle_update_control_direct_turn(long vehicle_index)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	real speed = 0.0f;
	real_vector3d left;
	real steering;
	real desired_turn;
	unit_datum *driver_unit;
	player_datum *player;
	bool has_driver;

	speed = dot_product3d(&vehicle->object.forward, &vehicle->object.translational_velocity);
	speed = speed * 1.25f;
	speed = speed / vehicle_definition->vehicle.speed.maximum_forward_speed;
	speed = PIN(speed, 0.0f, 1.0f);

	cross_product3d(&vehicle->object.up, &vehicle->object.forward, &left);
	steering = arctangent(dot_product3d(&vehicle->unit.desired_facing_vector, &left), dot_product3d(&vehicle->unit.desired_facing_vector, &vehicle->object.forward));

	driver_unit = NULL;
	player = NULL;
	has_driver = false;
	if (vehicle->unit.driver_object_index != NONE)
	{
		driver_unit = unit_get(vehicle->unit.driver_object_index);
		if (driver_unit->unit.player_index != NONE)
		{
			player = DATUM_GET(player_data, driver_unit->unit.player_index, player_datum);
		}
		has_driver = true;
	}

	if (player && player->controller_index != k_no_controller && !game_is_networked())
	{
		gamepad_state const *gamepad = input_get_gamepad_state(player->controller_index);

		sprintf(vehicle_status_meters[_vehicle_status_meter_gamepad].text, "gamepad %d", gamepad->sticks[_gamepad_stick_right].x);

		if (gamepad)
		{
			static real const gamepad_stick_scale = 1.0f / SHORT_MAX;
			real stick_x = gamepad->sticks[_gamepad_stick_right].x * gamepad_stick_scale;
			real turn_sign = stick_x >= 0.0f ? 1.0f : -1.0f;
			real new_steering = pow(fabs(stick_x), non_linear_turning) * turn_sign;

			steering = new_steering;
			if (steering < 0.0f)
			{
				match_assert(THIS_FILE, 274, vehicle_definition->vehicle.turn.minimum_position < 0.f);
				steering = 1.0f * vehicle_definition->vehicle.turn.minimum_position * steering;
			}
			else if (steering > 0.0f)
			{
				steering = -1.0f * vehicle_definition->vehicle.turn.maximum_position * steering;
			}
		}

		{
			real_euler_angles2d player_facing;
			real_euler_angles2d vehicle_facing;
			real_vector3d desired_forward;
			real angular_speed;
			real turn_fraction;

			player_facing = *player_control_get_facing_angles(player->user_index);
			euler_angles2d_from_vector3d(&vehicle_facing, &vehicle->object.forward);

			angular_speed = speed;
			angular_speed = MAX(angular_speed, magnitude3d(&vehicle->object.angular_velocity) * 10.0f);
			angular_speed = PIN(angular_speed, 0.0f, 1.0f);
			turn_fraction = pow(angular_speed, 1.2f);

			if (vehicle_facing.yaw < 0.0f)
			{
				vehicle_facing.yaw += 2.0f * _pi;
			}
			if (player_facing.yaw < 0.0f)
			{
				player_facing.yaw += 2.0f * _pi;
			}

			if (fabs(player_facing.yaw - vehicle_facing.yaw) > _pi)
			{
				if (player_facing.yaw > vehicle_facing.yaw)
				{
					vehicle_facing.yaw += 2.0f * _pi;
				}
				else
				{
					player_facing.yaw += 2.0f * _pi;
				}
			}

			player_facing.yaw = vehicle_facing.yaw * turn_fraction + (1.0f - turn_fraction) * player_facing.yaw;
			if (player_facing.yaw > 2.0f * _pi)
			{
				player_facing.yaw -= 2.0f * _pi;
			}

			vector3d_from_euler_angles2d(&desired_forward, &player_facing);
			player_control_set_facing(player->user_index, &desired_forward);
		}
	}

	if (has_driver)
	{
		real speed_fraction = pow(speed, vehicle_definition->vehicle.speed_turn_penalty_power);
		real speed_scale = 1.0f - vehicle_definition->vehicle.speed_turn_penalty;

		match_assert(THIS_FILE, 345, speed_scale >= 0.f);
		match_assert(THIS_FILE, 346, speed_scale <= 1.f);

		steering = ((1.0f - speed_fraction) * 1.0f + speed_scale * speed_fraction) * steering;
	}

	if (TEST_FLAG(vehicle->vehicle.flags, _vehicle_control_jump_bit))
	{
		physics_variable_speed_update_seek(&vehicle->vehicle.speed, &vehicle_definition->vehicle.speed, 0.0f, 1.0f);
		physics_variable_speed_update_seek(&vehicle->vehicle.slide, &vehicle_definition->vehicle.slide, 0.0f, 1.0f);
	}
	else
	{
		physics_variable_speed_update_seek(&vehicle->vehicle.speed, &vehicle_definition->vehicle.speed, physics_variable_speed_from_fraction(&vehicle_definition->vehicle.speed, vehicle->unit.throttle.i), 1.0f);
		physics_variable_speed_update_seek(&vehicle->vehicle.slide, &vehicle_definition->vehicle.slide, physics_variable_speed_from_fraction(&vehicle_definition->vehicle.slide, vehicle->unit.throttle.j), 1.0f);
	}

	desired_turn = vehicle->vehicle.speed < 0.0f ? -steering : steering;

	if (has_driver)
	{
		sprintf(vehicle_status_meters[_vehicle_status_meter_turn].text, "turn %2.2f (%2.2f, %2.2f)", desired_turn, vehicle_definition->vehicle.turn.minimum_position * (_pi / 180.0f), vehicle_definition->vehicle.turn.maximum_position * (_pi / 180.0f));
		sprintf(vehicle_status_meters[_vehicle_status_meter_speed].text, "speed %2.2f", speed);
		sprintf(vehicle_status_meters[_vehicle_status_meter_angle].text, "angle percentage %2.2f", magnitude3d(&vehicle->object.angular_velocity));
	}

	physics_variable_position_update_seek_unit_conversion(&vehicle->vehicle.turn, &vehicle_definition->vehicle.turn, _pi / 180.0f, false, desired_turn, (vehicle_definition->vehicle.turn_rate * (_pi / 180.0f)) * SECONDS_PER_TICK);

	if (has_driver)
	{
		s_model_definition *model_definition = model_definition_get(vehicle_definition->object.model.index);
		physics_definition *physics = physics_definition_get(model_definition->physics.index);

		sprintf(vehicle_status_meters[_vehicle_status_meter_physics].text, "scale %2.2f friction %2.2f", physics->gravity_scale, physics->ground_friction);
	}
}

void vehicle_update_control_tank(long vehicle_index)
{
	real turn_around_threshold = 2.9f;
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	real_vector3d left;
	real_vector3d throttle_direction;
	real angle = 0.0f;

	match_assert(THIS_FILE, 403, vehicle);
	match_assert(THIS_FILE, 404, vehicle_definition);

	cross_product3d(&vehicle->object.up, &vehicle->object.forward, &left);

	{
		real_euler_angles2d facing;

		set_real_euler_angles2d(&facing, 0.0f, 0.0f);
		euler_angles2d_from_vector3d(&facing, &vehicle->unit.desired_facing_vector);
		throttle_direction.i = cos(facing.yaw) * vehicle->unit.throttle.i - sin(facing.yaw) * vehicle->unit.throttle.j;
		throttle_direction.j = sin(facing.yaw) * vehicle->unit.throttle.i + cos(facing.yaw) * vehicle->unit.throttle.j;
		throttle_direction.k = 0.0f;

		angle = arctangent(dot_product3d(&throttle_direction, &left), dot_product3d(&throttle_direction, &vehicle->object.forward));

		if (TEST_FLAG(vehicle->vehicle.flags, _vehicle_control_turning_around_bit))
		{
			if (angle > 0.0f)
			{
				angle -= _pi;
			}
			else
			{
				angle += _pi;
			}
		}

		if (angle > turn_around_threshold || angle < -turn_around_threshold)
		{
			SET_FLAG(vehicle->vehicle.flags, _vehicle_control_turning_around_bit, !TEST_FLAG(vehicle->vehicle.flags, _vehicle_control_turning_around_bit));
		}
	}

	{
		real desired_turn;
		real throttle_magnitude;

		desired_turn = angle * vehicle_definition->vehicle.turn_scale;
		physics_variable_position_update_seek_unit_conversion(&vehicle->vehicle.turn, &vehicle_definition->vehicle.turn, _pi / 180.0f, false, desired_turn, vehicle_definition->vehicle.turn_rate);

		throttle_magnitude = magnitude_squared3d(&vehicle->unit.throttle);
		if (TEST_FLAG(vehicle->vehicle.flags, _vehicle_control_turning_around_bit))
		{
			throttle_magnitude = -throttle_magnitude;
		}
		physics_variable_speed_update_seek(&vehicle->vehicle.speed, &vehicle_definition->vehicle.speed, physics_variable_speed_from_fraction(&vehicle_definition->vehicle.speed, throttle_magnitude), 1.0f);
	}
}

void vehicle_update_control(long vehicle_index, real *steering)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);

	*steering = 0.0f;

	SET_FLAG(vehicle->vehicle.flags, _vehicle_control_crouch_bit, TEST_FLAG(vehicle->unit.control_flags, _unit_control_crouch_modifier_bit));
	SET_FLAG(vehicle->vehicle.flags, _vehicle_control_jump_bit, TEST_FLAG(vehicle->unit.control_flags, _unit_control_jump_bit) ||
		(TEST_FLAG(vehicle_definition->vehicle.flags, _vehicle_control_opposite_speed_sets_brake_bit) &&
			((vehicle->unit.throttle.i > 0.0f && vehicle->vehicle.speed < 0.0f) ||
			(vehicle->unit.throttle.i < 0.0f && vehicle->vehicle.speed > 0.0f))));

	switch (vehicle_definition->vehicle.control)
	{
	case _vehicle_control_direct_turn:
		vehicle_update_control_direct_turn(vehicle_index);
		break;

	case _vehicle_control_tank:
		vehicle_update_control_tank(vehicle_index);
		break;

	default:
		vehicle_update_control_classic(vehicle_index, steering);
		break;
	}
}

void vehicle_update_flipping(long vehicle_index)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);

	if (TEST_FLAG(vehicle->vehicle.flags, _vehicle_upending_bit) &&
		vehicle->vehicle.upending_type != _vehicle_not_upending &&
		vehicle->vehicle.upending_ticks < TICKS_PER_SECOND &&
		vehicle->object.up.k <= 0.9f)
	{
		real scale = vehicle->vehicle.upending_type == _vehicle_upending_along_forward || vehicle->vehicle.upending_type == _vehicle_upending_along_right ? 0.3 : -0.3;
		real_vector3d dummy;
		real_vector3d axis;
		bool toward_up;

		if (vehicle->vehicle.upending_type == _vehicle_upending_along_right || vehicle->vehicle.upending_type == _vehicle_upending_along_left)
		{
			cross_product3d(&vehicle->object.forward, &vehicle->object.up, &axis);
		}
		else
		{
			axis = vehicle->object.forward;
		}

		toward_up = dot_product3d(cross_product3d(&vehicle->object.up, global_up3d, &dummy), &axis) > 0.0f;
		scale *= PIN(-2.0f * vehicle->object.up.k, vehicle_definition->vehicle.flipping_angular_velocity_min, vehicle_definition->vehicle.flipping_angular_velocity_max);
		SET_FLAG(vehicle->object.flags, _object_at_rest_bit, false);

		if (vehicle->vehicle.upending_type == _vehicle_upending_along_forward || vehicle->vehicle.upending_type == _vehicle_upending_along_back)
		{
			real_vector3d object_right;

			cross_product3d(&vehicle->object.forward, &vehicle->object.up, &object_right);
			point_from_line3d((real_point3d *)&axis, &object_right, -vehicle->object.forward.k, (real_point3d *)&axis);
		}

		scale_vector3d(&axis, scale, &vehicle->object.angular_velocity);

		switch (vehicle_definition->vehicle.type)
		{
		case _vehicle_type_human_tank:
			scale_vector3d(&vehicle->object.forward, dot_product3d(&vehicle->object.forward, &vehicle->object.translational_velocity), &vehicle->object.translational_velocity);
			break;

		case _vehicle_type_alien_fighter:
			vehicle->object.translational_velocity.k = MIN(-0.01f, vehicle->object.translational_velocity.k);
			break;
		}

		vehicle->vehicle.upending_ticks++;
	}
	else
	{
		vehicle->vehicle.upending_ticks = 0;
		vehicle->vehicle.upending_type = _vehicle_not_upending;
		SET_FLAG(vehicle->vehicle.flags, _vehicle_upending_bit, false);
	}
}

bool vehicle_update(long vehicle_index)
{
	static profile_section profile_section_vehicle_update = { "vehicle_update", NONE, true };

	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);

	profile_enter(profile_section_vehicle_update);

	if (vehicle->object.parent_object_index != NONE)
	{
		set_real_vector3d(&vehicle->object.angular_velocity, 0.0f, 0.0f, 0.0f);
		set_real_vector3d(&vehicle->object.translational_velocity, 0.0f, 0.0f, 0.0f);
		SET_FLAG(vehicle->object.flags, _object_at_rest_bit, false);
	}
	else
	{
		s_model_definition *model_definition = model_definition_get(vehicle_definition->object.model.index);
		real ghost_steering = 0.0f;

		vehicle_update_control(vehicle_index, &ghost_steering);
		vehicle_update_flipping(vehicle_index);

		if (model_definition->physics.index != NONE &&
			((TEST_FLAG(vehicle_definition->vehicle.flags, _vehicle_speed_wakes_physics_bit) && vehicle->vehicle.speed != 0.0f) ||
			(TEST_FLAG(vehicle_definition->vehicle.flags, _vehicle_turn_wakes_physics_bit) && vehicle->vehicle.turn != 0.0f) ||
			(TEST_FLAG(vehicle_definition->vehicle.flags, _vehicle_driver_power_wakes_physics_bit) && vehicle->unit.seat_power[_powered_seat_driver] != 0.0f) ||
			(TEST_FLAG(vehicle_definition->vehicle.flags, _vehicle_gunner_power_wakes_physics_bit) && vehicle->unit.seat_power[_powered_seat_gunner] != 0.0f) ||
			(TEST_FLAG(vehicle_definition->vehicle.flags, _vehicle_slide_wakes_physics_bit) && vehicle->vehicle.slide != 0.0f)))
		{
			SET_FLAG(vehicle->object.flags, _object_at_rest_bit, false);
		}

		collision_log_begin_user(THIS_FILE, 600, _collision_user_vehicles);

		if (model_definition->physics.index == NONE || TEST_FLAG(vehicle->object.flags, _object_at_rest_bit))
		{
			if (vehicle->vehicle.stop_time > 0)
			{
				slowly_stop_vehicle(vehicle_index);
				update_suspension(vehicle_index);
			}
		}
		else
		{
			powered_mass_point_datum powered_mass_points[MAXIMUM_POWERED_MASS_POINTS_PER_PHYSICS];
			mass_point_datum mass_points[MAXIMUM_MASS_POINTS_PER_PHYSICS];
			real_vector3d old_velocity = vehicle->object.translational_velocity;

			if (TEST_FLAG(vehicle->vehicle.flags, _vehicle_hovering_bit))
			{
				update_hover_physics(vehicle_index, powered_mass_points, mass_points);
			}
			else
			{
				switch (vehicle_definition->vehicle.type)
				{
				case _vehicle_type_human_tank:
					update_human_tank_physics(vehicle_index, powered_mass_points, mass_points);
					break;

				case _vehicle_type_human_jeep:
					update_human_jeep_physics(vehicle_index, powered_mass_points, mass_points);
					break;

				case _vehicle_type_human_boat:
					update_human_boat_physics(vehicle_index, powered_mass_points, mass_points);
					break;

				case _vehicle_type_human_plane:
					update_human_plane_physics(vehicle_index, powered_mass_points, mass_points);
					break;

				case _vehicle_type_alien_scout:
					update_alien_scout_physics(vehicle_index, ghost_steering, powered_mass_points, mass_points);
					break;

				case _vehicle_type_alien_fighter:
					update_alien_fighter_physics(vehicle_index, powered_mass_points, mass_points);
					break;

				case _vehicle_type_turret:
					update_turret_physics(vehicle_index, powered_mass_points, mass_points);
					break;
				}
			}

			create_vehicle_specific_effects(vehicle_index);
			create_slipping_effects(vehicle_index, powered_mass_points, mass_points);
			if (!update_suspension(vehicle_index))
			{
				create_crashing_effects(vehicle_index, &old_velocity, mass_points);
			}
			compute_airborne_ticks(vehicle_index, powered_mass_points, mass_points);

			if (TEST_FLAG(vehicle->object.flags, _object_at_rest_bit))
			{
				vehicle->vehicle.stop_time = 15;
			}

			if (!TEST_FLAG(vehicle->object.flags, _object_no_collisions_bit) && TEST_FLAG(_vehicle_mask_flying, vehicle_definition->vehicle.type))
			{
				real vehicle_floor = global_structure_bsp_get()->vehicle_floor;
				real vehicle_ceiling = global_structure_bsp_get()->vehicle_ceiling;

				if (vehicle_floor != 0.0f && vehicle->object.position.z < vehicle_floor)
				{
					vehicle->object.translational_velocity.k += ((vehicle_floor - vehicle->object.position.z) * (1.0f / 64.0f) - (1.0f / 16.0f) * vehicle->object.translational_velocity.k) * vehicle->unit.seat_power[_powered_seat_driver];
				}
				if (vehicle_ceiling != 0.0f && vehicle->object.position.z > vehicle_ceiling)
				{
					vehicle->object.translational_velocity.k -= ((vehicle->object.position.z - vehicle_ceiling) * (1.0f / 64.0f) + (1.0f / 16.0f) * vehicle->object.translational_velocity.k) * vehicle->unit.seat_power[_powered_seat_driver];
				}
			}
		}

		collision_log_end_user(THIS_FILE, 676);

		if (TEST_FLAG(vehicle_definition->vehicle.flags, _vehicle_kills_riders_at_terminal_velocity_bit))
		{
			s_game_globals_falling_damage *falling_damage = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->falling_damage, 0, s_game_globals_falling_damage);

			if (-falling_damage->runtime_maximum_falling_velocity > vehicle->object.translational_velocity.k)
			{
				long child_object_index;

				for (child_object_index = vehicle->object.first_child_object_index; child_object_index != NONE; )
				{
					object_datum *child_object = object_get(child_object_index);
					damage_data damage_data;

					damage_data_new(&damage_data, falling_damage->maximum_distance_damage.index);
					object_cause_damage_simple(&damage_data, child_object_index);
					child_object_index = child_object->object.next_object_index;
				}
			}
		}
	}

	vehicle->unit.animation_update.state_desired = _string_id_idle;
	vehicle->unit.animation_update.crouching = false;

	{
		bool blurred = fabs(vehicle->vehicle.speed) >= vehicle_definition->vehicle.blur_speed;

		if (blurred != TEST_FLAG(vehicle->vehicle.flags, _vehicle_blurred_bit))
		{
			object_set_model_state(vehicle_index, NONE, blurred ? _model_state_blurred : _model_state_default);
			SET_FLAG(vehicle->vehicle.flags, _vehicle_blurred_bit, blurred);
		}
	}

	profile_exit(profile_section_vehicle_update);

	return true;
}

void vehicle_preprocess_node_orientations(long vehicle_index, real_orientation *node_orientations)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	s_model_definition *model_definition = model_definition_get(vehicle_definition->object.model.index);
	render_model_definition *render_model = render_model_definition_get(model_definition->render_model.index);

	if (render_model && vehicle->object.animation.valid_graph())
	{
		c_animation2_graph_definition *graph;
		c_animation2_rig_definition *rig;
		c_animation2_mode_definition *mode;
		c_animation2_impulse_navigator impulse_navigator;
		long rig_impulse_offset = 0;
		long mode_impulse_offset = 0;
		long impulse_index;
		bool success = false;

		vehicle->object.animation.get_graph_classes(&graph, &rig);
		vehicle->object.animation.get_stage_classes(&mode, NULL, NULL);

		do
		{
			success = false;

			if (rig_impulse_offset < rig->m_fulltime_parallel_impulse_list.m_elements.count)
			{
				impulse_index = *rig->m_fulltime_parallel_impulse_list.get_element(rig_impulse_offset);
				success = true;
				rig_impulse_offset++;
			}

			if (!success && mode && mode_impulse_offset < mode->m_fulltime_parallel_impulse_list.m_elements.count)
			{
				impulse_index = *mode->m_fulltime_parallel_impulse_list.get_element(mode_impulse_offset);
				success = true;
				mode_impulse_offset++;
			}

			if (success)
			{
				animation const *animation;

				impulse_navigator.reset();
				impulse_navigator.set_impulse(&vehicle->object.animation, NULL, impulse_index);
				animation = impulse_navigator.get_animation(&vehicle->object.animation);

				if (animation)
				{
					string_id impulse_name = impulse_navigator.get_impulse_name(&vehicle->object.animation);

					switch (impulse_name)
					{
					case _string_id_steering:
						impulse_navigator.get_blend_screen_node_orientations(&vehicle->object.animation, &vehicle->unit.animation.weapon, vehicle->vehicle.turn, 0.0f, node_orientations);
						break;

					case _string_id_roll:
						{
							real roll = triple_product3d(&vehicle->object.up, &vehicle->object.forward, &vehicle->object.translational_velocity);
							real frame = 0.5f * roll / vehicle_definition->vehicle.speed.maximum_forward_speed + 0.5f;

							impulse_navigator.set_frame_time((animation->frame_count - 1) * PIN(frame, 0.0f, 1.0f));
							impulse_navigator.get_node_orientations(&vehicle->object.animation, render_model, 1.0f, node_orientations);
						}
						break;

					case _string_id_throttle:
						{
							real frame = vehicle->vehicle.speed < 0.0f ?
								0.5f - 0.5f * vehicle->vehicle.speed / vehicle_definition->vehicle.speed.maximum_reverse_speed :
								0.5f * vehicle->vehicle.speed / vehicle_definition->vehicle.speed.maximum_forward_speed + 0.5f;

							impulse_navigator.set_frame_time((animation->frame_count - 1) * frame);
							impulse_navigator.get_node_orientations(&vehicle->object.animation, render_model, 1.0f, node_orientations);
						}
						break;

					case _string_id_velocity:
						{
							real velocity = dot_product3d(&vehicle->object.translational_velocity, &vehicle->object.forward);
							real frame = PIN(velocity, 0.0f, 1.0f) / fabs(vehicle_definition->vehicle.speed.maximum_forward_speed);

							impulse_navigator.set_frame_time((animation->frame_count - 1) * PIN(frame, 0.0f, 1.0f));
							impulse_navigator.get_node_orientations(&vehicle->object.animation, render_model, 1.0f, node_orientations);
						}
						break;

					case _string_id_ground_speed:
						{
							real frame = vehicle_definition->vehicle.wheel_circumference > 0.0f ? vehicle->vehicle.wheel / vehicle_definition->vehicle.wheel_circumference : 0.0f;

							impulse_navigator.set_frame_time(animation->frame_count * frame);
							impulse_navigator.get_node_orientations(&vehicle->object.animation, render_model, 1.0f, node_orientations);
						}
						break;

					case _string_id_suspension_left_front:
					case _string_id_suspension_right_front:
					case _string_id_suspension_left_back:
					case _string_id_suspension_right_back:
						{
							c_animation2_impulse_definition *impulse = impulse_navigator.get_impulse(&vehicle->object.animation);
							real suspension_frame;

							match_assert(THIS_FILE, 849, impulse);
							match_assert(THIS_FILE, 850, impulse->m_type_child == _impulse_child_suspension_type);
							match_assert(THIS_FILE, 851, impulse->m_extension_index < MAXIMUM_NUMBER_OF_SUSPENSION_ANIMATIONS);

							suspension_frame = dequantize_byte_to_real(0.0f, 1.0f, vehicle->vehicle.suspension[impulse->m_extension_index]);
							impulse_navigator.set_frame_time((animation->frame_count - 1) * suspension_frame);
							impulse_navigator.get_node_orientations(&vehicle->object.animation, render_model, 1.0f, node_orientations);
						}
						break;
					}
				}
			}
		}
		while (success);
	}
}

bool vehicle_causes_collision_damage(long vehicle_index)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);

	return TEST_FLAG(vehicle_definition->vehicle.flags, _vehicle_causes_collision_damage_bit);
}

bool vehicle_build_update(long vehicle_index, void *buffer, short *offset, short size)
{
	return true;
}

bool vehicle_parse_update(long vehicle_index, void *buffer, short *offset, short size)
{
	return true;
}

void vehicle_accelerate(long vehicle_index, real_vector3d const *acceleration)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	s_model_definition *model_definition = model_definition_get(vehicle_definition->object.model.index);

	if (model_definition->physics.index != NONE)
	{
		real_vector3d axis;
		real magnitude;

		add_vectors3d(&vehicle->object.translational_velocity, acceleration, &vehicle->object.translational_velocity);
		cross_product3d(global_up3d, acceleration, &axis);
		if ((magnitude = normalize3d(&axis)) > 0.0f)
		{
			scale_vector3d(&axis, magnitude * _pi, &axis);
			add_vectors3d(&axis, &vehicle->object.angular_velocity, &vehicle->object.angular_velocity);
		}

		SET_FLAG(vehicle->object.flags, _object_at_rest_bit, false);
	}
}

void vehicle_hover(long vehicle_index, bool hover_flag)
{
	if (vehicle_index != NONE)
	{
		vehicle_datum *vehicle = vehicle_get(vehicle_index);

		if (hover_flag)
		{
			object_get_origin(vehicle_index, &vehicle->vehicle.hover_position);
		}
		SET_FLAG(vehicle->vehicle.flags, _vehicle_hovering_bit, hover_flag);
	}
}

void vehicle_render_debug(long vehicle_index)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	s_model_definition *model_definition = model_definition_get(vehicle_definition->object.model.index);

	if (false)
	{
		real speed_ratio = magnitude3d(&vehicle->object.translational_velocity) / vehicle_definition->vehicle.speed.maximum_forward_speed;
		real angular_speed_ratio = magnitude3d(&vehicle->object.angular_velocity) / vehicle_definition->vehicle.turn_rate;
		real old_bank_amount = speed_ratio * angular_speed_ratio;
		real new_bank_amount = speed_ratio * vehicle->vehicle.thrust;
		real high_threshold = 0.9f;
		real low_threshold = 0.05f;
		real old_contrail_ratio = PIN((old_bank_amount - low_threshold) / (high_threshold - low_threshold), 0.0f, 1.0f);
		real new_contrail_ratio = PIN((new_bank_amount - low_threshold) / (high_threshold - low_threshold), 0.0f, 1.0f);
		real_point3d text_point;
		char textbuf[512];

		object_get_origin(vehicle_index, &text_point);
		sprintf(textbuf, "speed %.2f angvel %.2f", speed_ratio, angular_speed_ratio);
		OLD_render_debug_string_at_point(&text_point, textbuf, global_real_argb_blue);

		point_from_line3d(&text_point, global_up3d, 0.4f, &text_point);
		sprintf(textbuf, "thrust %.2f", vehicle->vehicle.thrust);
		OLD_render_debug_string_at_point(&text_point, textbuf, global_real_argb_blue);

		point_from_line3d(&text_point, global_up3d, 0.4f, &text_point);
		sprintf(textbuf, "old-bank %.2f contrail %.2f", old_bank_amount, old_contrail_ratio);
		OLD_render_debug_string_at_point(&text_point, textbuf, global_real_argb_blue);

		point_from_line3d(&text_point, global_up3d, 0.4f, &text_point);
		sprintf(textbuf, "new-bank %.2f contrail %.2f", new_bank_amount, new_contrail_ratio);
		OLD_render_debug_string_at_point(&text_point, textbuf, global_real_argb_blue);
	}

	if (model_definition->physics.index != NONE)
	{
		physics_definition *physics = physics_definition_get(model_definition->physics.index);

		if (debug_objects_vehicle_powered_mass_points)
		{
			short mass_point_index;

			for (mass_point_index = 0; mass_point_index < physics->mass_points.count; mass_point_index++)
			{
			}
		}
	}
}

long vehicle_find_pathfinding_surface_index(long vehicle_index, real_point3d *pathfinding_point)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	long surface_index = NONE;

	object_get_origin(vehicle_index, pathfinding_point);

	switch (vehicle_definition->vehicle.type)
	{
	case _vehicle_type_human_tank:
	case _vehicle_type_human_jeep:
	case _vehicle_type_alien_scout:
	case _vehicle_type_turret:
		{
			collision_bsp const *collision_bsp = global_collision_bsp_get();
			collision_bsp_test_vector_result result;
			real_point3d collision_origin;
			real_vector3d collision_vector;

			object_get_origin(vehicle_index, &collision_origin);
			point_from_line3d(&collision_origin, global_up3d, 0.4f, &collision_origin);
			scale_vector3d(global_down3d, 2.0f, &collision_vector);

			if (collision_bsp_test_vector(FLAG(_collision_bsp_test_front_facing_surfaces_bit), collision_bsp, 0, NULL, &collision_origin, &collision_vector, FLT_MAX, &result))
			{
				surface_index = result.surface_index;
				point_from_line3d(&collision_origin, &collision_vector, result.t, pathfinding_point);
			}
		}
		break;
	}

	return surface_index;
}

/* ---------- private code */

static void update_hover_physics(long vehicle_index, powered_mass_point_datum *powered_mass_points, mass_point_datum *mass_points)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	s_model_definition *model_definition = model_definition_get(vehicle_definition->object.model.index);
	physics_definition *physics = physics_definition_get(model_definition->physics.index);

	csmemset(mass_points, 0, physics->mass_points.count * sizeof(mass_point_datum));
}

static void update_human_tank_physics(long vehicle_index, powered_mass_point_datum *powered_mass_points, mass_point_datum *mass_points)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	s_model_definition *model_definition = model_definition_get(vehicle_definition->object.model.index);
	physics_definition *physics = physics_definition_get(model_definition->physics.index);
	real left_tread_speed = vehicle->vehicle.speed - vehicle->vehicle.turn;
	real right_tread_speed = vehicle->vehicle.speed + vehicle->vehicle.turn;

	vehicle->vehicle.left_tread += left_tread_speed;
	vehicle->vehicle.left_tread = fmod(vehicle->vehicle.left_tread, vehicle_definition->vehicle.wheel_circumference);
	if (vehicle->vehicle.left_tread < 0.0f)
	{
		vehicle->vehicle.left_tread += vehicle_definition->vehicle.wheel_circumference;
	}

	vehicle->vehicle.right_tread += right_tread_speed;
	vehicle->vehicle.right_tread = fmod(vehicle->vehicle.right_tread, vehicle_definition->vehicle.wheel_circumference);
	if (vehicle->vehicle.right_tread < 0.0f)
	{
		vehicle->vehicle.right_tread += vehicle_definition->vehicle.wheel_circumference;
	}

	if (physics->powered_mass_points.count == 2)
	{
		powered_mass_points[0].ground_friction_velocity = left_tread_speed;
		set_real_quaternion(&powered_mass_points[0].rotation, 0.0f, 0.0f, 0.0f, 1.0f);
		powered_mass_points[1].ground_friction_velocity = right_tread_speed;
		set_real_quaternion(&powered_mass_points[1].rotation, 0.0f, 0.0f, 0.0f, 1.0f);

		physics_update(vehicle_index, powered_mass_points, mass_points, NULL, NULL);
	}
	else
	{
		physics_update(vehicle_index, NULL, mass_points, NULL, NULL);
	}
}

static void update_human_jeep_physics(long vehicle_index, powered_mass_point_datum *powered_mass_points, mass_point_datum *mass_points)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	s_model_definition *model_definition = model_definition_get(vehicle_definition->object.model.index);
	physics_definition *physics = physics_definition_get(model_definition->physics.index);

	vehicle->vehicle.wheel += vehicle->vehicle.speed;
	vehicle->vehicle.wheel = fmod(vehicle->vehicle.wheel, vehicle_definition->vehicle.wheel_circumference);
	if (vehicle->vehicle.wheel < 0.0f)
	{
		vehicle->vehicle.wheel += vehicle_definition->vehicle.wheel_circumference;
	}

	if (physics->powered_mass_points.count == 2)
	{
		real half_angle = 0.5f * vehicle->vehicle.turn;
		real cosine_half_angle = cosine(half_angle);
		real sine_half_angle = sine(half_angle);

		powered_mass_points[0].ground_friction_velocity = vehicle->vehicle.speed;
		set_real_quaternion(&powered_mass_points[0].rotation, 0.0f, 0.0f, sine_half_angle, cosine_half_angle);
		powered_mass_points[1].ground_friction_velocity = vehicle->vehicle.speed;
		set_real_quaternion(&powered_mass_points[1].rotation, 0.0f, 0.0f, -sine_half_angle, cosine_half_angle);

		physics_update(vehicle_index, powered_mass_points, mass_points, NULL, NULL);
	}
	else
	{
		physics_update(vehicle_index, NULL, mass_points, NULL, NULL);
	}
}

static void update_human_boat_physics(long vehicle_index, powered_mass_point_datum *powered_mass_points, mass_point_datum *mass_points)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	s_model_definition *model_definition = model_definition_get(vehicle_definition->object.model.index);
	physics_definition *physics = physics_definition_get(model_definition->physics.index);

	if (physics->powered_mass_points.count == 3)
	{
		real const fast_speed = 0.4f;
		real speed = fabs(magnitude3d(&vehicle->object.translational_velocity) / fast_speed);
		real half_angle = 0.5f * vehicle->vehicle.turn;
		real_vector3d magic_force;
		real_vector3d magic_torque;

		if (speed > 1.0f)
		{
			speed = 1.0f;
		}
		half_angle = (1.0f - speed) * half_angle;

		powered_mass_points[0].water_friction_velocity = vehicle->vehicle.speed;
		powered_mass_points[0].water_lift_ratio = 0.003f;
		set_real_quaternion(&powered_mass_points[0].rotation, 0.0f, 0.0f, sine(half_angle), cosine(half_angle));
		powered_mass_points[1].water_lift_ratio = 0.003f;
		set_real_quaternion(&powered_mass_points[1].rotation, 0.0f, 0.0f, 0.0f, 1.0f);
		powered_mass_points[2].water_lift_ratio = 0.005f;
		set_real_quaternion(&powered_mass_points[2].rotation, 0.0f, 0.0f, 0.0f, 1.0f);

		set_real_vector3d(&magic_force, 0.0f, 0.0f, 0.0f);

		{
			real_vector3d desired_up;

			point_from_line3d((real_point3d const *)global_up3d, &vehicle->object.forward, (-vehicle->object.forward.k), (real_point3d *)&desired_up);
			if (normalize3d(&desired_up) != 0.0f)
			{
				real const scale = 2.0f * _pi;
				real const max_alpha = 4.0f * _pi / (TICKS_PER_SECOND * TICKS_PER_SECOND);
				real_vector3d left;
				real_vector3d forward_cross_velocity;
				real roll;
				real theta;
				real omega;
				real desired_omega;
				real alpha;
				real torque;

				cross_product3d(&vehicle->object.up, &vehicle->object.forward, &left);
				roll = dot_product3d(cross_product3d(&vehicle->object.forward, &vehicle->object.translational_velocity, &forward_cross_velocity), global_up3d) * scale;
				rotate_vector_about_axis(&desired_up, &vehicle->object.forward, sine(roll), cosine(roll));
				theta = angle_between_vectors3d(&desired_up, &vehicle->object.up);
				if (dot_product3d(&desired_up, &left) > 0.0f)
				{
					theta = -theta;
				}

				omega = dot_product3d(&vehicle->object.angular_velocity, &vehicle->object.forward);
				desired_omega = SGN(theta) * square_root(2.0f * max_alpha * fabs(theta));
				alpha = PIN(desired_omega - omega, -max_alpha, max_alpha);
				torque = physics->xx_moment * alpha;
				scale_vector3d(&vehicle->object.forward, torque, &magic_torque);
			}
			else
			{
				set_real_vector3d(&magic_torque, 0.0f, 0.0f, 0.0f);
			}
		}

		physics_update(vehicle_index, powered_mass_points, mass_points, &magic_force, &magic_torque);
	}
	else
	{
		physics_update(vehicle_index, NULL, mass_points, NULL, NULL);
	}
}

static void update_human_plane_physics(long vehicle_index, powered_mass_point_datum *powered_mass_points, mass_point_datum *mass_points)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	s_model_definition *model_definition = model_definition_get(vehicle_definition->object.model.index);
	physics_definition *physics = physics_definition_get(model_definition->physics.index);
	real_vector3d desired_forward;
	real_vector3d desired_up;
	real_vector3d left;
	real_vector3d magic_force;
	real_vector3d magic_torque;

	{
		real forward_throttle = PIN(vehicle->vehicle.speed, -vehicle_definition->vehicle.speed.maximum_forward_speed, vehicle_definition->vehicle.speed.maximum_forward_speed) / vehicle_definition->vehicle.speed.maximum_forward_speed;
		real desired_hover;

		forward_throttle = forward_throttle * forward_throttle;
		desired_hover = ((!TEST_FLAG(vehicle->vehicle.flags, _vehicle_control_crouch_bit) ? (TEST_FLAG(vehicle->vehicle.flags, _vehicle_control_jump_bit) ? 1.0f : 0.75f) : 0.25f) *
			vehicle->unit.seat_power[_powered_seat_driver] * (1.0f - forward_throttle));
		desired_hover += vehicle->unit.throttle.k;
		interpolate_scalar(&vehicle->vehicle.hover, desired_hover, 0.05f);
		vehicle->vehicle.thrust = vehicle->unit.seat_power[_powered_seat_driver] * forward_throttle;
	}

	desired_forward = vehicle->unit.desired_facing_vector;
	set_real_vector3d(&desired_up, -desired_forward.i * desired_forward.k, -desired_forward.j * desired_forward.k, 1.0f - desired_forward.k * desired_forward.k);
	if (normalize3d(&desired_up) == 0.0f)
	{
		set_real_vector3d(&desired_up, 1.0f, 0.0f, 0.0f);
	}

	cross_product3d(&vehicle->object.up, &vehicle->object.forward, &left);

	{
		real const reference_velocity = 0.7f;
		real const thrust_scale = 0.05f * vehicle_definition->vehicle.speed.maximum_forward_speed / reference_velocity;
		real const hover_scale = 1.3f;
		real const speed_scale = 1.05f;
		real vehicle_speed = dot_product3d(&vehicle->object.translational_velocity, &vehicle->object.forward);
		real forward_force = thrust_scale * vehicle->vehicle.thrust * physics->mass * (vehicle->vehicle.speed - vehicle_speed);
		real speed_fraction = fabs(vehicle_speed / vehicle_definition->vehicle.speed.maximum_forward_speed);
		real slide_speed_fraction;
		real upward_force = (vehicle->vehicle.hover * hover_scale + speed_fraction * speed_scale) * physics->mass * global_gravity;
		real current_slide_speed;
		real left_force;

		magic_force.i = forward_force * vehicle->object.forward.i + upward_force * vehicle->object.up.i;
		magic_force.j = forward_force * vehicle->object.forward.j + upward_force * vehicle->object.up.j;
		magic_force.k = forward_force * vehicle->object.forward.k + upward_force * vehicle->object.up.k;

		slide_speed_fraction = PIN(vehicle->vehicle.slide, -vehicle_definition->vehicle.slide.maximum_reverse_speed, vehicle_definition->vehicle.slide.maximum_forward_speed);
		if (slide_speed_fraction < 0.0f)
		{
			slide_speed_fraction = slide_speed_fraction / -vehicle_definition->vehicle.slide.maximum_reverse_speed;
		}
		else
		{
			slide_speed_fraction = slide_speed_fraction / vehicle_definition->vehicle.slide.maximum_forward_speed;
		}
		slide_speed_fraction = slide_speed_fraction * slide_speed_fraction;
		slide_speed_fraction = slide_speed_fraction * vehicle->unit.seat_power[_powered_seat_driver];
		current_slide_speed = dot_product3d(&vehicle->object.translational_velocity, &left);
		left_force = slide_speed_fraction * thrust_scale * physics->mass * (vehicle->vehicle.slide - current_slide_speed);

		magic_force.i += left_force * left.i;
		magic_force.j += left_force * left.j;
		magic_force.k += left_force * left.k;
	}

	{
		real_matrix4x3 current_matrix;
		real_matrix4x3 desired_matrix;
		real_matrix4x3 rotation_matrix;
		real const heading_scale = 0.5f * _pi;
		real const maximum_turn_rate = _pi / TICKS_PER_SECOND;
		real const torque_scale = 0.05f;
		real_vector2d forward2d;
		real_vector2d velocity2d;
		real yaw;
		real_quaternion rotation_quaternion;
		real_vector3d axis;
		real angle;
		real desired_angular_speed;
		real_vector3d desired_angular_velocity;
		real torque;

		forward2d.i = desired_forward.i;
		forward2d.j = desired_forward.j;
		velocity2d = *(real_vector2d const *)&vehicle->object.translational_velocity;
		yaw = cross_product2d(&forward2d, &velocity2d) * heading_scale / fabs(vehicle_definition->vehicle.speed.maximum_forward_speed);
		yaw_vectors(&desired_up, &desired_forward, (sine(yaw)), (cosine(yaw)));

		matrix4x3_rotation_from_vectors(&current_matrix, &vehicle->object.forward, &vehicle->object.up);
		matrix4x3_rotation_from_vectors(&desired_matrix, &desired_forward, &desired_up);
		matrix4x3_inverse(&desired_matrix, &desired_matrix);
		matrix4x3_multiply(&current_matrix, &desired_matrix, &rotation_matrix);
		matrix4x3_rotation_to_quaternion(&rotation_matrix, &rotation_quaternion);
		rotation_quaternion.w = -rotation_quaternion.w;
		quaternion_to_angle_and_vector(&rotation_quaternion, &angle, &axis);

		desired_angular_speed = 3.0f * angle / _pi * maximum_turn_rate;
		desired_angular_speed = PIN(desired_angular_speed, -maximum_turn_rate, maximum_turn_rate);
		desired_angular_velocity.i = desired_angular_speed * axis.i;
		desired_angular_velocity.j = desired_angular_speed * axis.j;
		desired_angular_velocity.k = desired_angular_speed * axis.k;

		torque = torque_scale * physics->mass * physics->radius * physics->radius;
		magic_torque.i = (desired_angular_velocity.i - vehicle->object.angular_velocity.i) * torque;
		magic_torque.j = (desired_angular_velocity.j - vehicle->object.angular_velocity.j) * torque;
		magic_torque.k = (desired_angular_velocity.k - vehicle->object.angular_velocity.k) * torque;
		magic_torque.i = PIN(magic_torque.i, -60.0f, 60.0f);
		magic_torque.j = PIN(magic_torque.j, -60.0f, 60.0f);
		magic_torque.k = PIN(magic_torque.k, -60.0f, 60.0f);
	}

	scale_vector3d(&magic_force, vehicle->unit.seat_power[_powered_seat_driver], &magic_force);
	scale_vector3d(&magic_torque, vehicle->unit.seat_power[_powered_seat_driver], &magic_torque);

	physics_update(vehicle_index, NULL, mass_points, &magic_force, &magic_torque);
}

static void update_alien_scout_physics(long vehicle_index, real steering, powered_mass_point_datum *powered_mass_points, mass_point_datum *mass_points)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	s_model_definition *model_definition = model_definition_get(vehicle_definition->object.model.index);
	physics_definition *physics = physics_definition_get(model_definition->physics.index);
	real const usable_water_depth = 0.5f;
	real water_depth = scenario_location_water_depth(&vehicle->object.location, &vehicle->object.position);
	real_vector3d magic_force = *global_zero_vector3d;
	real_vector3d magic_torque = *global_zero_vector3d;
	real driver_fraction = vehicle->unit.seat_power[_powered_seat_driver];

	for (short powered_mass_point_index = 0; powered_mass_point_index < physics->powered_mass_points.count; powered_mass_point_index++)
	{
		powered_mass_point_datum *powered_mass_point = &powered_mass_points[powered_mass_point_index];

		powered_mass_point->antigrav_fraction = driver_fraction;
		set_real_quaternion(&powered_mass_point->rotation, 0.0f, 0.0f, 0.0f, 1.0f);
	}

	if (water_depth < usable_water_depth && vehicle->object.up.k > -0.2f)
	{
		real_matrix4x3 vehicle_matrix;
		real_vector3d velocity;

		matrix4x3_from_point_and_vectors(&vehicle_matrix, &vehicle->object.position, &vehicle->object.forward, &vehicle->object.up);
		matrix4x3_inverse_transform_vector(&vehicle_matrix, &vehicle->object.translational_velocity, &velocity);

		if (vehicle->vehicle.hover > 0.0f)
		{
			real_vector3d desired_velocity;
			real_vector3d desired_acceleration;
			real acceleration;
			real maximum_speed = vehicle_definition->vehicle.speed.maximum_forward_speed;

			if (TEST_FLAG(vehicle->vehicle.flags, _vehicle_control_jump_bit))
			{
				real const boost_scale = 0.8f;

				maximum_speed *= boost_scale;
			}

			scale_vector3d(&vehicle->unit.throttle, maximum_speed, &desired_velocity);
			subtract_vectors3d(&desired_velocity, &velocity, &desired_acceleration);
			desired_acceleration.k = 0.0f;
			acceleration = vehicle_definition->vehicle.speed.acceleration;
			if (vehicle->vehicle.on_ground_ticks > 0 && fabs(steering) > _pi / 4.0f)
			{
				real const decay_rate = 0.05f;
				real const decay_max = 0.98f;
				real decay = MIN(vehicle->vehicle.on_ground_ticks * decay_rate, decay_max);

				acceleration *= 1.0f - decay;
			}

			limit3d(&desired_acceleration, acceleration);
			matrix4x3_transform_vector(&vehicle_matrix, &desired_acceleration, &desired_acceleration);
			point_from_line3d((real_point3d *)&magic_force, &desired_acceleration, (physics->mass * vehicle->vehicle.hover), (real_point3d *)&magic_force);
		}

		if (vehicle->vehicle.hover > 0.0f)
		{
			real const max_alpha = _pi / (TICKS_PER_SECOND * TICKS_PER_SECOND);
			real theta = steering;
			real omega = dot_product3d(&vehicle->object.angular_velocity, &vehicle->object.up);
			real alpha;
			real desired_omega = SGN(theta) * square_root(2.0f * max_alpha * fabs(theta));
			real torque;

			if (fabs(desired_omega) > _real_epsilon && theta / desired_omega < 2.0f)
			{
				desired_omega = 0.5f * theta;
			}

			alpha = PIN(desired_omega - omega, -max_alpha, max_alpha);
			torque = physics->zz_moment * alpha;
			point_from_line3d((real_point3d *)&magic_torque, &vehicle->object.up, (torque * vehicle->vehicle.hover), (real_point3d *)&magic_torque);
		}

		if (vehicle->vehicle.hover < 1.0f)
		{
			real const maximum_angular_acceleration = DEGREES_TO_RADIANS(80.0f) / (TICKS_PER_SECOND * TICKS_PER_SECOND);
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
				real_vector2d offset_from_vertical;
				real_vector2d omega;
				real_vector2d desired_alpha;
				real_vector2d alpha_bonus;

				offset_from_vertical.i = dot_product2d((real_vector2d const *)&vehicle->object.up, &vehicle_forward_horizontal);
				offset_from_vertical.j = dot_product2d((real_vector2d const *)&vehicle->object.up, &vehicle_left_horizontal);
				omega.i = dot_product2d((real_vector2d const *)&vehicle->object.angular_velocity, &vehicle_left_horizontal);
				omega.j = -dot_product2d((real_vector2d const *)&vehicle->object.angular_velocity, &vehicle_forward_horizontal);

				desired_alpha = *global_zero_vector2d;
				point_from_line2d((real_point2d *)&desired_alpha, &offset_from_vertical, -1.0f, (real_point2d *)&desired_alpha);
				point_from_line2d((real_point2d *)&desired_alpha, &omega, -15.0f, (real_point2d *)&desired_alpha);

				real const alpha_bonus_scale = 1.0f;

				alpha_bonus.i = SGN(desired_alpha.i * vehicle->unit.throttle.i) * alpha_bonus_scale * fabs(desired_alpha.i);
				alpha_bonus.j = SGN(desired_alpha.j * vehicle->unit.throttle.j) * alpha_bonus_scale * fabs(desired_alpha.j);
				applied_alpha.i += maximum_angular_acceleration * vehicle->unit.throttle.i * PIN(1.0f + alpha_bonus.i, 0.3f, 2.5f);
				applied_alpha.j += maximum_angular_acceleration * vehicle->unit.throttle.j * PIN(1.0f + alpha_bonus.j, 0.3f, 2.5f);

				{
					real const leveling_alpha = DEGREES_TO_RADIANS(200.0f) / (TICKS_PER_SECOND * TICKS_PER_SECOND);

					applied_alpha.i += leveling_alpha * desired_alpha.i * (1.0f - vehicle->object.up.k);
					applied_alpha.j += leveling_alpha * desired_alpha.j * (1.0f - vehicle->object.up.k);
				}
			}
			else
			{
				applied_alpha.i += maximum_angular_acceleration * vehicle->unit.throttle.i;
				applied_alpha.j += maximum_angular_acceleration * vehicle->unit.throttle.j;
			}

			{
				real_vector3d turning_torque = *global_zero_vector3d;

				point_from_line3d((real_point3d *)&turning_torque, &vehicle_left, applied_alpha.i * physics->yy_moment, (real_point3d *)&turning_torque);
				point_from_line3d((real_point3d *)&turning_torque, &vehicle->object.forward, -applied_alpha.j * physics->xx_moment, (real_point3d *)&turning_torque);
				point_from_line3d((real_point3d *)&magic_torque, &turning_torque, 1.0f - vehicle->vehicle.hover, (real_point3d *)&magic_torque);
			}
		}

		if (TEST_FLAG(vehicle->vehicle.flags, _vehicle_control_jump_bit))
		{
			real speed_fraction = dot_product3d(&vehicle->object.translational_velocity, &vehicle->object.forward) / vehicle_definition->vehicle.speed.maximum_forward_speed;
			real_vector3d vehicle_left;

			speed_fraction = PIN(speed_fraction, 0.0f, 1.0f);
			cross_product3d(&vehicle->object.up, &vehicle->object.forward, &vehicle_left);
			if (speed_fraction > 0.0f)
			{
				real const jump_pitch_alpha = DEGREES_TO_RADIANS(300.0f) / (TICKS_PER_SECOND * TICKS_PER_SECOND);
				real const jump_lift_acceleration = 0.004f;

				point_from_line3d((real_point3d *)&magic_torque, &vehicle_left, -jump_pitch_alpha * physics->yy_moment * speed_fraction * vehicle->vehicle.hover, (real_point3d *)&magic_torque);
				point_from_line3d((real_point3d *)&magic_force, global_up3d, jump_lift_acceleration * physics->mass * speed_fraction * vehicle->vehicle.hover, (real_point3d *)&magic_force);
			}

			if (vehicle->vehicle.airborne_ticks > 0)
			{
				real_vector3d vehicle_horizontal_forward;

				cross_product3d(&vehicle_left, global_up3d, &vehicle_horizontal_forward);
				if (normalize3d(&vehicle_horizontal_forward) > 0.0f)
				{
					real const forward_boost = 0.002f;
					real const lift_boost = 0.001f;
					real const maximum_airborne_ticks = 30.0f;
					real scale = PIN(1.0f - vehicle->vehicle.airborne_ticks / maximum_airborne_ticks, 0.0f, 1.0f);

					point_from_line3d((real_point3d *)&magic_force, &vehicle_horizontal_forward, forward_boost * scale * physics->mass * (1.0f - vehicle->vehicle.hover), (real_point3d *)&magic_force);
					point_from_line3d((real_point3d *)&magic_force, global_up3d, lift_boost * scale * physics->mass * (1.0f - vehicle->vehicle.hover), (real_point3d *)&magic_force);
				}
			}
		}

		scale_vector3d(&magic_force, driver_fraction, &magic_force);
		scale_vector3d(&magic_torque, driver_fraction, &magic_torque);
	}

	physics_update(vehicle_index, powered_mass_points, mass_points, &magic_force, &magic_torque);

	{
		real maximum_hover_fraction = MAX(0.4f, vehicle->object.up.k);
		real hover = 0.0f;
		short powered_points = 0;
		short antigrav_points = 0;
		short mass_point_index;
		real desired_hover;

		for (mass_point_index = 0; mass_point_index < physics->mass_points.count; mass_point_index++)
		{
			mass_point_definition *mass_point_definition = TAG_BLOCK_GET_ELEMENT(&physics->mass_points, mass_point_index, struct mass_point_definition);

			if (mass_point_definition->powered_mass_point_index != NONE)
			{
				mass_point_datum *mass_point = &mass_points[mass_point_index];

				powered_points += 1;
				if (TEST_FLAG(mass_point->flags, _point_antigraving_bit))
				{
					antigrav_points += 1;
				}
			}
		}

		if (powered_points > 0)
		{
			hover = (real)antigrav_points / (real)powered_points;
		}

		desired_hover = PIN(maximum_hover_fraction * hover, 0.0f, 1.0f);

		{
			real const maximum_hover_change = 0.1f;
			real hover_change = desired_hover - vehicle->vehicle.hover;

			if (hover_change > maximum_hover_change)
			{
				vehicle->vehicle.hover += maximum_hover_change;
			}
			else if (hover_change < -maximum_hover_change)
			{
				vehicle->vehicle.hover -= maximum_hover_change;
			}
			else
			{
				vehicle->vehicle.hover = desired_hover;
			}
		}
	}

	create_ghost_effect(vehicle_index);
}

static void update_alien_fighter_physics(long vehicle_index, powered_mass_point_datum *powered_mass_points, mass_point_datum *mass_points)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	s_model_definition *model_definition = model_definition_get(vehicle_definition->object.model.index);
	physics_definition *physics = physics_definition_get(model_definition->physics.index);

	if (physics->powered_mass_points.count == 2)
	{
		real_vector3d magic_force;
		real_vector3d magic_torque;

		{
			real_vector3d desired_velocity;
			real_vector3d acceleration;
			real throttle;

			scale_vector3d(&vehicle->object.forward, vehicle->vehicle.speed, &desired_velocity);
			throttle = vehicle->vehicle.speed > 0.0f ?
				vehicle->vehicle.speed / vehicle_definition->vehicle.speed.maximum_forward_speed :
				-vehicle->vehicle.speed / vehicle_definition->vehicle.speed.maximum_reverse_speed;

			compute_acceleration(&vehicle->object.translational_velocity, &desired_velocity, throttle * vehicle_definition->vehicle.speed.acceleration, throttle * vehicle_definition->vehicle.speed.deceleration, &acceleration);
			scale_vector3d(&acceleration, physics->mass, &magic_force);
			scale_vector3d(&magic_force, vehicle->unit.seat_power[_powered_seat_driver], &magic_force);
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
			real yaw;

			matrix3x3_from_forward_and_up(&current_rotation, &vehicle->object.forward, &vehicle->object.up);
			desired_rotation.forward = vehicle->unit.desired_facing_vector;
			point_from_line3d((real_point3d const *)global_up3d, &desired_rotation.forward, (-desired_rotation.forward.k), (real_point3d *)&desired_rotation.up);
			if (normalize3d(&desired_rotation.up) == 0.0f)
			{
				desired_rotation.up = *global_forward3d;
			}

			if (!unit_driven_by_ai(vehicle_index))
			{
				pitch_vectors(&desired_rotation.forward, &desired_rotation.up, sine(vehicle_definition->vehicle.fixed_gun_pitch), cosine(vehicle_definition->vehicle.fixed_gun_pitch));
			}

			yaw = cross_product2d((real_vector2d const *)&desired_rotation.forward, (real_vector2d const *)&vehicle->object.translational_velocity) * vehicle_definition->vehicle.turn.maximum_position / vehicle_definition->vehicle.speed.maximum_forward_speed;
			yaw_vectors(&desired_rotation.up, &desired_rotation.forward, (sine(yaw)), (cosine(yaw)));
			cross_product3d(&desired_rotation.up, &desired_rotation.forward, &desired_rotation.left);

			matrix3x3_transpose(&current_rotation, &current_rotation);
			matrix3x3_multiply(&desired_rotation, &current_rotation, &rotation);
			matrix3x3_rotation_to_quaternion(&rotation, &rotation_quaternion);
			rotation_quaternion.w = -rotation_quaternion.w;
			quaternion_to_angle_and_vector(&rotation_quaternion, &angle, &axis);
			angle = -angle;
			scale_vector3d(&axis, angle * vehicle_definition->vehicle.turn_rate / _pi, &desired_angular_velocity);

			subtract_vectors3d(&desired_angular_velocity, &vehicle->object.angular_velocity, &angular_acceleration);
			scale_vector3d(&angular_acceleration, (physics->xx_moment + physics->yy_moment + physics->zz_moment) / 3.0f, &magic_torque);
			scale_vector3d(&magic_torque, vehicle->unit.seat_power[_powered_seat_driver], &magic_torque);
		}

		{
			real const thrust_decay_scale = 0.05f;
			real const thrust_increase_scale = 0.2f;
			real const minimum_thrust_decay = 0.005f;
			real const minimum_thrust_increase = 0.01f;
			real const maximum_thrust_increase = 0.05f;
			real desired_thrust = magnitude3d(&vehicle->object.angular_velocity) / vehicle_definition->vehicle.turn_rate;
			real thrust_delta;

			if (desired_thrust > vehicle->vehicle.thrust)
			{
				thrust_delta = PIN(SQR(1.0f - vehicle->vehicle.thrust) * thrust_increase_scale, minimum_thrust_increase, maximum_thrust_increase);
				thrust_delta = MIN(desired_thrust - vehicle->vehicle.thrust, thrust_delta);
			}
			else
			{
				thrust_delta = -MAX(SQR(vehicle->vehicle.thrust) * thrust_decay_scale, minimum_thrust_decay);
				thrust_delta = MAX(desired_thrust - vehicle->vehicle.thrust, thrust_delta);
			}
			vehicle->vehicle.thrust += thrust_delta;
		}

		powered_mass_points[0].antigrav_fraction = vehicle->unit.seat_power[_powered_seat_driver];
		powered_mass_points[0].rotation = *global_identity_quaternion;
		powered_mass_points[1].antigrav_fraction = vehicle->unit.seat_power[_powered_seat_driver];
		powered_mass_points[1].rotation = *global_identity_quaternion;

		physics_update(vehicle_index, powered_mass_points, mass_points, &magic_force, &magic_torque);
	}
	else
	{
		physics_update(vehicle_index, NULL, mass_points, NULL, NULL);
	}
}

static real_vector3d *compute_acceleration(real_vector3d const *current_velocity, real_vector3d const *desired_velocity, real maximum_acceleration, real maximum_deceleration, real_vector3d *acceleration)
{
	real dot;

	subtract_vectors3d(desired_velocity, current_velocity, acceleration);
	acceleration->k += global_gravity;

	dot = dot_product3d(acceleration, desired_velocity);
	if (dot > _real_epsilon)
	{
		real fraction = dot * dot / magnitude_squared3d(acceleration) / magnitude_squared3d(desired_velocity);

		maximum_acceleration = (maximum_acceleration - maximum_deceleration) * fraction + maximum_deceleration;
	}
	else
	{
		maximum_acceleration = maximum_deceleration;
	}

	limit3d(acceleration, maximum_acceleration);

	return acceleration;
}

static void update_turret_physics(long vehicle_index, powered_mass_point_datum *powered_mass_points, mass_point_datum *mass_points)
{
	physics_update(vehicle_index, NULL, mass_points, NULL, NULL);
}

bool vehicle_is_flipped(long vehicle_index)
{
	return vehicle_get(vehicle_index)->object.up.k < 0.2f;
}

static void slowly_stop_vehicle(long vehicle_index)
{
	real const slowdown_factor = 0.835f;
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	real_point3d position;
	real_vector3d forward;
	real_vector3d up;

	vehicle->vehicle.stop_time -= 1;
	scale_vector3d(&vehicle->object.translational_velocity, slowdown_factor, &vehicle->object.translational_velocity);
	scale_vector3d(&vehicle->object.angular_velocity, slowdown_factor, &vehicle->object.angular_velocity);
	add_vectors3d((real_vector3d *)&vehicle->object.position, &vehicle->object.translational_velocity, (real_vector3d *)&position);

	{
		real_vector3d axis = vehicle->object.angular_velocity;
		real angle = normalize3d(&axis);

		if (angle != 0.0f)
		{
			real_matrix4x3 rotation;

			matrix4x3_rotation_from_axis_and_angle(&rotation, &axis, sine(angle), cosine(angle));
			matrix4x3_transform_vector(&rotation, &vehicle->object.forward, &forward);
			matrix4x3_transform_vector(&rotation, &vehicle->object.up, &up);
		}
		else
		{
			forward = vehicle->object.forward;
			up = vehicle->object.up;
		}
	}

	if (vehicle->vehicle.stop_time == 0)
	{
		vehicle->object.translational_velocity = *global_zero_vector3d;
		vehicle->object.angular_velocity = *global_zero_vector3d;
	}

	object_set_position(vehicle_index, &position, &forward, &up);
}

static void create_vehicle_specific_effects(long vehicle_index)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);

	switch (vehicle_definition->vehicle.type)
	{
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

	if (vehicle_definition->vehicle.effect.index != NONE)
	{
		object_marker thrusters[MAXIMUM_THRUSTERS_PER_VEHICLE];
		short hover_count = object_get_markers_by_string_id(vehicle_index, _string_id_hover_thrusters, thrusters, MAXIMUM_THRUSTERS_PER_VEHICLE - 1);
		short jet_count = object_get_markers_by_string_id(vehicle_index, _string_id_jet_thrusters, &thrusters[hover_count], MAXIMUM_THRUSTERS_PER_VEHICLE - hover_count);
		short thruster_index;

		for (thruster_index = 0; thruster_index < hover_count + jet_count; thruster_index++)
		{
			object_marker *thruster = &thrusters[thruster_index];
			real_vector3d direction;
			real_vector3d vector;
			collision_result collision;
			real power;

			_random_vector_in_cone3d(get_global_local_random_seed_address(), THIS_FILE, 1972, &thruster->matrix.forward, 0.0f, _pi / 12.0f, &direction);
			power = thruster_index < hover_count ? vehicle->vehicle.hover : vehicle->vehicle.thrust;
			scale_vector3d(&direction, power * 6.0f + 2.0f, &vector);

			if (collision_test_vector(_collision_test_environment_flags, &thruster->matrix.position, &vector, vehicle_index, &collision))
			{
				string_id fake_marker_names[3];
				real_point3d fake_marker_points[3];
				real_vector3d fake_marker_forwards[3];

				fake_marker_names[0] = _string_id_incident;
				fake_marker_points[0] = collision.point;
				negate_vector3d(&direction, &fake_marker_forwards[0]);

				fake_marker_names[1] = _string_id_normal;
				fake_marker_points[1] = collision.point;
				fake_marker_forwards[1] = collision.plane.n;

				fake_marker_names[2] = _string_id_reflected;
				fake_marker_points[2] = collision.point;
				reflect_vector3d(&direction, &collision.plane.n, &fake_marker_forwards[2]);

				effect_new_unattached_from_markers(vehicle_definition->vehicle.effect.index, NONE, NULL, NUMBEROF(fake_marker_names), fake_marker_names, fake_marker_points, fake_marker_forwards, 1.0f - collision.t, 1.0f - collision.t, NULL, NULL, true);
			}
		}
	}
}

static void create_ghost_effect(long vehicle_index)
{
	vehicle_datum const *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);

	if (vehicle_definition->vehicle.effect.index != NONE && vehicle->unit.seat_power[_powered_seat_driver] > 0.0f)
	{
		object_marker thrusters[MAXIMUM_THRUSTERS_PER_VEHICLE];
		short hover_count = object_get_markers_by_string_id(vehicle_index, _string_id_hover_thrusters, thrusters, MAXIMUM_THRUSTERS_PER_VEHICLE - 1);
		short jet_count = 0;
		short thruster_index;

		for (thruster_index = 0; thruster_index < hover_count + jet_count; thruster_index++)
		{
			object_marker *thruster = &thrusters[thruster_index];
			real_vector3d direction;
			real_vector3d vector;
			collision_result collision;

			/* 15.0f is meant in degrees, but the function takes radians */
			_random_vector_in_cone3d(get_global_local_random_seed_address(), THIS_FILE, 2032, &thruster->matrix.forward, 0.0f, 15.0f, &direction);
			scale_vector3d(&direction, 1.0f, &vector);

			if (collision_test_vector(_collision_test_environment_flags, &thruster->matrix.position, &vector, vehicle_index, &collision))
			{
				real effect_intensity = PIN((1.0f - collision.t) * vehicle->unit.seat_power[_powered_seat_driver] * (-thruster->matrix.forward.k), 0.0f, 1.0f);

				if (effect_intensity > 0.0f)
				{
					real_point3d midpoint;
					string_id fake_marker_names[4];
					real_point3d fake_marker_points[4];
					real_vector3d fake_marker_forwards[4];

					midpoint.x = (collision.point.x + thruster->matrix.position.x) * 0.5f;
					midpoint.y = (collision.point.y + thruster->matrix.position.y) * 0.5f;
					midpoint.z = (collision.point.z + thruster->matrix.position.z) * 0.5f;

					fake_marker_names[0] = _string_id_incident;
					fake_marker_points[0] = collision.point;
					negate_vector3d(&direction, &fake_marker_forwards[0]);

					fake_marker_names[1] = _string_id_normal;
					fake_marker_points[1] = collision.point;
					fake_marker_forwards[1] = collision.plane.n;

					fake_marker_names[2] = _string_id_reflected;
					fake_marker_points[2] = collision.point;
					reflect_vector3d(&direction, &collision.plane.n, &fake_marker_forwards[2]);

					fake_marker_names[3] = _string_id_midpoint;
					fake_marker_points[3] = midpoint;
					reflect_vector3d(&direction, &collision.plane.n, &fake_marker_forwards[3]);

					effect_new_unattached_from_markers(vehicle_definition->vehicle.effect.index, NONE, NULL, NUMBEROF(fake_marker_names), fake_marker_names, fake_marker_points, fake_marker_forwards, effect_intensity, effect_intensity, NULL, NULL, true);
				}
			}
		}
	}
}

static void create_crashing_effects(long vehicle_index, real_vector3d const *old_velocity, mass_point_datum *mass_points)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	s_model_definition *model_definition = model_definition_get(vehicle_definition->object.model.index);
	physics_definition *physics = physics_definition_get(model_definition->physics.index);
	s_game_globals_falling_damage *falling_damage = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->falling_damage, 0, s_game_globals_falling_damage);

	if (falling_damage->vehicle_hit_environment_damage_effect.index != NONE || vehicle_definition->vehicle.crash_sound.index != NONE)
	{
		real const minimum_velocity = 0.02f;
		real const maximum_velocity = 0.042f;
		real_vector3d acceleration;
		real acceleration_magnitude;

		subtract_vectors3d(&vehicle->object.translational_velocity, old_velocity, &acceleration);
		acceleration_magnitude = magnitude3d(&acceleration);
		if (acceleration_magnitude > minimum_velocity)
		{
			bool on_ground = false;

			for (short mass_point_index = 0; mass_point_index < physics->mass_points.count; mass_point_index++)
			{
				mass_point_datum *mass_point = &mass_points[mass_point_index];

				if (TEST_FLAG(mass_point->flags, _point_on_ground_bit))
				{
					on_ground = true;
					break;
				}
			}

			if (on_ground)
			{
				real effect_scale = (acceleration_magnitude - minimum_velocity) / (maximum_velocity - minimum_velocity);

				if (falling_damage->vehicle_hit_environment_damage_effect.index != NONE)
				{
					damage_data damage_data;

					damage_data_new(&damage_data, falling_damage->vehicle_hit_environment_damage_effect.index);
					damage_data.scale = PIN(effect_scale, 0.0f, 1.0f);
					damage_data.origin = vehicle->object.bounding_sphere_center;
					damage_data.direction = acceleration;
					object_cause_damage_simple(&damage_data, vehicle_index);
				}

				if (vehicle_definition->vehicle.crash_sound.index != NONE)
				{
					object_impulse_sound_new(vehicle_index, vehicle_definition->vehicle.crash_sound.index, NONE, global_origin3d, global_forward3d, PIN(effect_scale, 0.0f, 1.0f));
				}
			}
		}
	}
}

static bool update_suspension(long vehicle_index)
{
	bool played_sound = false;
	vehicle_datum *vehicle = vehicle_get(vehicle_index);

	if (vehicle)
	{
		vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
		s_model_definition *model_definition = model_definition_get(vehicle_definition->object.model.index);
		physics_definition *physics = physics_definition_get(model_definition->physics.index);
		c_animation2_graph_definition *graph = NULL;
		c_animation2_rig_definition *rig = NULL;

		vehicle->object.animation.get_graph_classes(&graph, &rig);
		if (graph)
		{
			real_matrix4x3 world_matrix;
			long suspension_data_count;
			real max_compression_change;

			matrix4x3_from_point_and_vectors(&world_matrix, &vehicle->object.position, &vehicle->object.forward, &vehicle->object.up);
			suspension_data_count = graph->m_suspensions.count;
			max_compression_change = 0.0f;

			for (long suspension_index = 0; suspension_index < suspension_data_count; suspension_index++)
			{
				c_animation2_suspension_definition *suspension = graph->get_suspension_data(suspension_index);

				if (suspension->m_mass_point_index >= 0 && suspension->m_mass_point_index < physics->mass_points.count && suspension->m_animation_index != NONE)
				{
					real previous_compression;
					real_point3d position;
					real_vector3d up;
					real compression_amount;
					real_point3d start_position;
					mass_point_definition *mass_point = TAG_BLOCK_GET_ELEMENT(&physics->mass_points, suspension->m_mass_point_index, mass_point_definition);
					real_vector3d collision_vector;

					previous_compression = dequantize_byte_to_real(0.0f, 1.0f, vehicle->vehicle.suspension[suspension_index]);
					matrix4x3_transform_point(&world_matrix, &mass_point->position, &position);
					matrix4x3_transform_normal(&world_matrix, &mass_point->up, &up);

					{
						collision_result collision;
						real offset;
						real extension;

						offset = suspension->m_full_compression_ground_depth - physics->center_of_mass.z;
						extension = suspension->m_full_extension_ground_depth - suspension->m_full_compression_ground_depth;
						point_from_line3d(&position, &up, (offset - extension), &start_position);
						scale_vector3d(&up, 2.0f * extension, &collision_vector);
						collision_test_vector(_collision_test_for_vehicles_flags, &start_position, &collision_vector, vehicle_index, &collision);

						compression_amount = 2.0f * (1.0f - collision.t);
					}

					compression_amount = PIN(compression_amount, 0.0f, 1.0f);
					max_compression_change = MAX(compression_amount - previous_compression, max_compression_change);
					compression_amount = 0.5f * compression_amount + 0.5f * previous_compression;
					vehicle->vehicle.suspension[suspension_index] = quantize_real_to_byte_lower_bound(0.0f, 1.0f, compression_amount);
				}
			}

			{
				real const minimum_sound_compression = 0.3f;
				real const maximum_sound_compression = 0.9f;

				if (vehicle_definition->vehicle.suspension_sound.index != NONE && max_compression_change > minimum_sound_compression)
				{
					real scale = (max_compression_change - minimum_sound_compression) / (maximum_sound_compression - minimum_sound_compression);

					object_impulse_sound_new(vehicle_index, vehicle_definition->vehicle.suspension_sound.index, NONE, global_origin3d, global_forward3d, PIN(scale, 0.0f, 1.0f));
					played_sound = true;
				}
			}
		}
	}

	return played_sound;
}

static void create_slipping_effects(long vehicle_index, powered_mass_point_datum *powered_mass_points, mass_point_datum *mass_points)
{
	short mass_point_index;
	real const min_velocity = 0.03f;
	real const max_velocity = 0.25f;
	real const forward_scale = 0.8660254f;
	real const up_amount = 0.5f;
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	s_model_definition *model_definition = model_definition_get(vehicle_definition->object.model.index);
	physics_definition *physics = physics_definition_get(model_definition->physics.index);

	if (vehicle_definition->vehicle.material_effects.index != NONE)
	{
		for (mass_point_index = 0; mass_point_index < physics->mass_points.count; mass_point_index++)
		{
			mass_point_datum *mass_point = &mass_points[mass_point_index];
			mass_point_definition *mass_point_definition = TAG_BLOCK_GET_ELEMENT(&physics->mass_points, mass_point_index, struct mass_point_definition);

			if (TEST_FLAG(mass_point->flags, _point_on_ground_bit))
			{
				real velocity_magnitude = magnitude3d(&mass_point->velocity_relative_to_ground);

				if (velocity_magnitude > min_velocity)
				{
					real const ground_offset = 0.003f;
					real scale = (velocity_magnitude - min_velocity) / (max_velocity - min_velocity);
					real_point3d position;
					real_vector3d direction;

					point_from_line3d(&mass_point->position, &mass_point->ground_plane.n, mass_point->ground_depth - mass_point_definition->radius + ground_offset, &position);
					scale_vector3d(&mass_point->velocity_relative_to_ground, forward_scale / velocity_magnitude, &direction);
					point_from_line3d((real_point3d *)&direction, &mass_point->ground_plane.n, up_amount, (real_point3d *)&direction);

					material_effect_new(
						vehicle_definition->vehicle.material_effects.index,
						TEST_FLAG(mass_point_definition->flags, _mass_point_metallic_bit) ? _material_effect_vehicle_slip_metallic : _material_effect_vehicle_slip_nonmetallic,
						global_material_index_get_old_material_type(mass_point->ground_global_material_index),
						&position,
						&direction,
						&vehicle->object.location,
						PIN(scale, 0.0f, 1.0f));
				}
			}
		}
	}
}

static void compute_airborne_ticks(long vehicle_index, powered_mass_point_datum *powered_mass_points, mass_point_datum *mass_points)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	s_model_definition *model_definition = model_definition_get(vehicle_definition->object.model.index);
	physics_definition *physics = physics_definition_get(model_definition->physics.index);
	bool on_ground = false;

	if (vehicle->vehicle.airborne_ticks < UNSIGNED_CHAR_MAX)
	{
		vehicle->vehicle.airborne_ticks += 1;
	}

	for (short mass_point_index = 0; mass_point_index < physics->mass_points.count; mass_point_index++)
	{
		mass_point_datum *mass_point = &mass_points[mass_point_index];

		if (TEST_FLAG(mass_point->flags, _point_on_ground_bit))
		{
			on_ground = true;
			vehicle->vehicle.airborne_ticks = 0;
			break;
		}
		if (TEST_FLAG(mass_point->flags, _point_antigraving_bit))
		{
			vehicle->vehicle.airborne_ticks = 0;
		}
	}

	if (on_ground)
	{
		if (vehicle->vehicle.on_ground_ticks < UNSIGNED_CHAR_MAX)
		{
			vehicle->vehicle.on_ground_ticks += 1;
		}
	}
	else
	{
		vehicle->vehicle.on_ground_ticks = 0;
	}
}

void vehicle_export_function_values(long vehicle_index)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	real maximum_speed_forward = fabs(vehicle_definition->vehicle.speed.maximum_forward_speed);
	real maximum_speed_reverse = fabs(vehicle_definition->vehicle.speed.maximum_reverse_speed);
	real maximum_speed = MAX(maximum_speed_forward, maximum_speed_reverse);
	real maximum_slide_left = fabs(vehicle_definition->vehicle.slide.maximum_forward_speed);
	real maximum_slide_right = fabs(vehicle_definition->vehicle.slide.maximum_reverse_speed);
	real maximum_slide = MAX(maximum_slide_left, maximum_slide_right);
	real maximum_turn_left = fabs(vehicle_definition->vehicle.turn.maximum_position);
	real maximum_turn_right = fabs(vehicle_definition->vehicle.turn.minimum_position);
	real maximum_turn = MAX(maximum_turn_left, maximum_turn_right);
	short function_index;

	for (function_index = 0; function_index < NUMBER_OF_INCOMING_OBJECT_FUNCTIONS; function_index++)
	{
		if (vehicle_definition->vehicle.function_modes[function_index] != _vehicle_function_none)
		{
			real value = 0.0f;

			switch (vehicle_definition->vehicle.function_modes[function_index])
			{
			case _vehicle_function_speed_absolute:
				value = fabs(vehicle->vehicle.speed) / maximum_speed;
				break;

			case _vehicle_function_speed_forward:
				value = FLOOR(vehicle->vehicle.speed, 0.0f) / maximum_speed_forward;
				break;

			case _vehicle_function_speed_backward:
				value = fabs(MIN(vehicle->vehicle.speed, 0.0f)) / maximum_speed_reverse;
				break;

			case _vehicle_function_slide_absolute:
				value = fabs(vehicle->vehicle.slide) / maximum_slide;
				break;

			case _vehicle_function_slide_left:
				value = fabs(vehicle->vehicle.slide) / maximum_slide_left;
				break;

			case _vehicle_function_slide_right:
				value = fabs(vehicle->vehicle.slide) / maximum_slide_right;
				break;

			case _vehicle_function_speed_slide_maximum:
				value = MAX(fabs(vehicle->vehicle.speed) / maximum_speed, fabs(vehicle->vehicle.slide) / maximum_slide);
				break;

			case _vehicle_function_turn_absolute:
				value = fabs(vehicle->vehicle.turn) / maximum_turn;
				break;

			case _vehicle_function_turn_left:
				value = fabs(vehicle->vehicle.turn) / maximum_turn_left;
				break;

			case _vehicle_function_turn_right:
				value = fabs(vehicle->vehicle.turn) / maximum_turn_right;
				break;

			case _vehicle_function_crouch:
				value = TEST_FLAG(vehicle->vehicle.flags, _vehicle_control_crouch_bit) ? 1.0f : 0.0f;
				break;

			case _vehicle_function_jump:
				value = TEST_FLAG(vehicle->vehicle.flags, _vehicle_control_jump_bit) ? 1.0f : 0.0f;
				break;

			case _vehicle_function_velocity_air:
				value = magnitude3d(&vehicle->object.translational_velocity) / maximum_speed;
				break;

			case _vehicle_function_velocity_water:
				value = (vehicle->object.flags & (FLAG(_object_on_media_bit) | FLAG(_object_partially_under_media_bit) | FLAG(_object_wholly_under_media_bit))) ?
					magnitude3d(&vehicle->object.translational_velocity) / maximum_speed : 0.0f;
				break;

			case _vehicle_function_velocity_ground:
				value = TEST_FLAG(vehicle->object.flags, _object_on_ground_bit) ?
					magnitude3d(&vehicle->object.translational_velocity) / maximum_speed : 0.0f;
				break;

			case _vehicle_function_velocity_forward:
				value = fabs(dot_product3d(&vehicle->object.translational_velocity, &vehicle->object.forward)) / maximum_speed;
				break;

			case _vehicle_function_velocity_left:
				value = fabs(triple_product3d(&vehicle->object.up, &vehicle->object.forward, &vehicle->object.translational_velocity)) / maximum_speed;
				break;

			case _vehicle_function_velocity_up:
				value = fabs(dot_product3d(&vehicle->object.translational_velocity, &vehicle->object.up)) / maximum_speed;
				break;

			case _vehicle_function_left_tread_position:
				value = vehicle->vehicle.left_tread / vehicle_definition->vehicle.wheel_circumference;
				break;

			case _vehicle_function_right_tread_position:
				value = vehicle->vehicle.right_tread / vehicle_definition->vehicle.wheel_circumference;
				break;

			case _vehicle_function_left_tread_velocity:
				value = fabs(vehicle->vehicle.speed - vehicle->vehicle.turn) / maximum_speed;
				break;

			case _vehicle_function_right_tread_velocity:
				value = fabs(vehicle->vehicle.speed + vehicle->vehicle.turn) / maximum_speed;
				break;

			case _vehicle_function_front_left_tire_position:
			case _vehicle_function_front_right_tire_position:
			case _vehicle_function_back_left_tire_position:
			case _vehicle_function_back_right_tire_position:
				value = vehicle->vehicle.wheel / vehicle_definition->vehicle.wheel_circumference;
				break;

			case _vehicle_function_front_left_tire_velocity:
			case _vehicle_function_front_right_tire_velocity:
			case _vehicle_function_back_left_tire_velocity:
			case _vehicle_function_back_right_tire_velocity:
				value = fabs(vehicle->vehicle.speed) / maximum_speed;
				break;

			case _vehicle_function_wingtip_contrail:
				{
					real const maximum_velocity = 0.3f;
					real_vector3d parallel_velocity;
					real_vector3d perpendicular_velocity;

					component_vectors_from_normal3d(&vehicle->object.translational_velocity, &vehicle->object.forward, &parallel_velocity, &perpendicular_velocity);
					value = magnitude3d(&perpendicular_velocity) / maximum_velocity;
					value = value * value;
				}
				break;

			case _vehicle_function_thrust:
				value = vehicle->vehicle.thrust;
				break;

			case _vehicle_function_hover:
				value = vehicle->vehicle.hover;
				break;

			case _vehicle_function_engine_hack:
				{
					real velocity = fabs(dot_product3d(&vehicle->object.translational_velocity, &vehicle->object.forward)) / maximum_speed;
					real speed = fabs(vehicle->vehicle.speed) / maximum_speed_forward;
					real airborne_fraction = (vehicle->vehicle.airborne_ticks / 5.0f) * 0.5f + 0.5f;

					airborne_fraction = PIN(airborne_fraction, 0.0f, 1.0f);
					value = velocity * (1.0f - airborne_fraction) + airborne_fraction * speed;
				}
				break;

			case _vehicle_function_wingtip_contrail_new:
				{
					real const max_bank = 0.9f;
					real const min_bank = 0.05f;
					real velocity = magnitude3d(&vehicle->object.translational_velocity) / vehicle_definition->vehicle.speed.maximum_forward_speed;

					value = (velocity * vehicle->vehicle.thrust - min_bank) / (max_bank - min_bank);
				}
				break;
			}

			vehicle->object.incoming_function_values[function_index] = PIN(value, 0.0f, 1.0f);
		}
	}
}

bool vehicle_moving_near_any_player(void)
{
	long player_count = 0;
	bool safe = true;
	long unit_indices[MAXIMUM_PLAYERS_PER_GAME];
	real_point3d players_centers[MAXIMUM_PLAYERS_PER_GAME];

	{
		c_data_iterator<player_datum> player_iterator;

		player_iterator.begin(player_data);
		while (player_iterator.next() && player_count < MAXIMUM_PLAYERS_PER_GAME)
		{
			player_datum *player = player_iterator.get_datum();

			if (player->unit_index != NONE && unit_get(player->unit_index)->object.parent_object_index == NONE)
			{
				real dummy;

				match_assert(THIS_FILE, 2467, player_count>=0 && player_count<MAXIMUM_PLAYERS_PER_GAME);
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
		while (safe && iterator.next())
		{
			vehicle_datum *vehicle = iterator.get_datum();

			for (short player_index = 0; player_index < player_count; player_index++)
			{
				if (unit_get(unit_indices[player_index])->object.parent_object_index != iterator.get_index()
					&& distance_squared3d(&players_centers[player_index], &vehicle->object.bounding_sphere_center) < 100.0f
					&& magnitude_squared3d(&vehicle->object.translational_velocity) >= (1.0f / 30.0f) * (1.0f / 30.0f))
				{
					safe = false;
					break;
				}
			}
		}
	}

	return !safe;
}

bool vehicle_stuck(long vehicle_index, real_vector3d *approximate_direction)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	bool stuck = false;

	if (vehicle->vehicle.stuck_mass_point_flags)
	{
		physics_instance instance;

		if (physics_instance_new(&instance, vehicle_index))
		{
			short stuck_count = 0;
			real_point3d stuck_centroid = *global_origin3d;
			short mass_point_index;

			for (mass_point_index = 0; mass_point_index < instance.physics->mass_points.count; mass_point_index++)
			{
				if (TEST_FLAG(vehicle->vehicle.stuck_mass_point_flags, mass_point_index))
				{
					mass_point_definition *mass_point = TAG_BLOCK_GET_ELEMENT(&instance.physics->mass_points, mass_point_index, mass_point_definition);

					point_from_line3d(&stuck_centroid, (real_vector3d *)&mass_point->position, 1.0f, &stuck_centroid);
					stuck_count += 1;
				}
			}

			if (stuck_count > 0)
			{
				real_point3d vehicle_origin;
				real_point3d stuck_point;

				scale_vector3d((real_vector3d *)&stuck_centroid, 1.0f / stuck_count, (real_vector3d *)&stuck_centroid);
				matrix4x3_transform_point(&instance.world_matrix, &stuck_centroid, &stuck_point);
				object_get_origin(vehicle_index, &vehicle_origin);
				vector_from_points3d(&vehicle_origin, &stuck_point, approximate_direction);
				if (normalize3d(approximate_direction) != 0.0f)
				{
					stuck = true;
				}
			}
		}
	}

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
