/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_dynamic_firing_position.h"
#include "ai/actor_firing_position.h"
#include "ai/actor_looking.h"
#include "ai/actor_moving.h"
#include "ai/actor_moving_vehicle_directional_flying.h"
#include "ai/actor_moving_vehicle_directional_ground.h"
#include "ai/actor_moving_vehicle_nondirectional_flying.h"
#include "ai/actor_moving_vehicle_nondirectional_ground.h"
#include "ai/actor_perception.h"
#include "ai/actor_structures.h"
#include "ai/actor_type_custom_behavior.h"
#include "ai/actor_types.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_debug.h"
#include "ai/ai_dialogue.h"
#include "ai/ai_hint_definitions.h"
#include "ai/ai_orders.h"
#include "ai/ai_reference_frame.h"
#include "ai/behavior.h"
#include "ai/character_definitions.h"
#include "ai/cl_engine.h"
#include "ai/event_handling.h"
#include "ai/firing_positions.h"
#include "ai/path.h"
#include "ai/path_flying.h"
#include "ai/pathfinding_utilities.h"
#include "ai/props.h"
#include "ai/sector.h"
#include "ai/sector_analysis.h"
#include "ai/sector_geometry.h"
#include "ai/squads.h"
#include "ai/styles.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_time.h"
#include "items/projectiles.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/render_models.h"
#include "objects/object_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "physics/character_physics.h"
#include "physics/character_physics_mode_sentinel.h"
#include "physics/collision_bsp.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "scenario/scenario.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "units/biped_definitions.h"
#include "units/bipeds.h"
#include "units/unit_action_system.h"
#include "units/unit_animation.h"
#include "units/unit_definitions.h"
#include "units/unit_dialogue.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"

/* ---------- constants */

#define THIS_FILE "..\\ai\\actor_moving.cpp"

/* ---------- prototypes */

static void path_step_update(long actor_index);
static bool actor_test_destination_internal(long actor_index, real destination_tolerance);
static bool actor_persistent_override_get_movement(long actor_index, real_vector3d *override_direction);
static void actor_movement_update_posing(long actor_index);
static void reset_destination_orders(actor_destination_orders *orders);
static bool actor_move_to_firing_position_internal(long actor_index, short type, firing_position_ref fp_ref, path_state *cached_path_state, bool keep_moving);
static real climbing_finish_distance(long unit_index);
static bool handle_jump_perch_attach(long actor_index, real_vector3d *desired_facing_vector, short *desired_facing_direction);
static bool actor_moving_handle_object_hint(long actor_index, short hint_type, bool allow_jump, real_vector3d *desired_facing_vector, short *desired_facing_direction, real_vector3d *desired_throttle);
static real actor_get_max_jump_speed(long actor_index, bool *infinite_jump);
static void path_result_reset(long actor_index, bool reset_error_stage);
static void path_finish(long actor_index, bool allow_attach);
static void path_fail(long actor_index);

/* ---------- globals */

obstacles g_obstacles_cache;

static profile_section ai_moving_section = { "ai_moving", NONE, true };
static profile_section ai_moving_ground_section = { "ai_moving_ground", NONE, true };
static profile_section ai_path_flying_section = { "ai_path_flying", NONE, true };

static real const k_pose_blend_time = 0.2f;
static real const k_stuck_distance = 0.03f;
static real const k_path_input_extra_radius = 5.0f;
static real const k_vault_dot_threshold = 0.95f;
static real const k_hoist_dot_threshold = 0.8660254f;

/* ---------- code */

bool actor_advance_path(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	actor_path_control_data *path_control = &actor->control.path;
	path_result *path = &path_control->path;
	bool result = false;

	if (path_control->status == _path_status_executing && path->valid)
	{
		if (path->step_index < path->step_count - 1)
		{
			path->step_index = path->step_index + 1;
			path_step_update(actor_index);
			result = true;
		}
		else
		{
			if (actor->control.path.path.steps_finish_path)
			{
				path_finish(actor_index, true);
			}
			else
			{
				path_control->status = _path_status_pending;
			}
			actor->control.moving = false;
		}
	}

	return result;
}

static void path_step_update(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	path_result *path = &actor->control.path.path;
	real_point3d position;

	actor->control.movement_complete = false;
	actor->control.moving = true;

	if (actor->state.flying)
	{
		if (actor->input.root_vehicle_index != NONE)
		{
			ai_get_center_of_mass(actor->input.root_vehicle_index, &position);
		}
		else
		{
			ai_get_center_of_mass(actor->meta.unit_index, &position);
		}
	}
	else
	{
		position = actor->input.position.body_position;
	}

	match_assert(THIS_FILE, 123, (path->step_index >= 0) && (path->step_index < path->step_count));
	ai_vector_from_points3d(&position, &path->steps[path->step_index].point, &actor->control.moving_towards_vector);
}

void actor_destination_update(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);

	if (actor->meta.pathfinding_timeslice && !actor->control.path.refreshed_this_tick)
	{
		if (actor_path_executing(actor_index) || actor_path_failed(actor_index))
		{
			actor_path_refresh(actor_index, false, NULL);
		}
	}

	actor_test_destination(actor_index);

	if (actor_path_executing(actor_index))
	{
		path_step_update(actor_index);
	}
	else
	{
		actor->control.moving = false;
		actor->control.movement_complete = false;
		actor->control.path.path.valid = false;
	}
}

bool actor_test_destination(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	bool finished_path = false;

	if (!actor_path_executing(actor_index))
	{
	}
	else if (actor->control.path.path.step_index >= actor->control.path.path.step_count)
	{
		finished_path = true;
	}
	else
	{
		real destination_tolerance = actor_destination_tolerance(actor_index);
		finished_path = actor_test_destination_internal(actor_index, destination_tolerance);
	}

	if (finished_path)
	{
		path_finish(actor_index, true);
	}

	return finished_path;
}

static bool actor_test_destination_internal(long actor_index, real destination_tolerance)
{
	actor_datum *actor = actor_get(actor_index);
	real dist_squared = ai_distance_squared3d(&actor->control.path.destination.point, &actor->input.position.body_position);
	bool finished_path = false;

	if (actor->input.root_vehicle_index == NONE && actor->control.path.destination_orders.keep_moving)
	{
		if (actor->control.path.path.step_index == actor->control.path.path.step_count - 1)
		{
			real_vector3d vector_to_destination;
			real_vector3d actor_to_destination;

			if (actor->control.path.path.step_index - 1 >= 0)
			{
				ai_vector_from_points3d(&actor->control.path.path.steps[actor->control.path.path.step_index - 1].point, &actor->control.path.destination.point, &vector_to_destination);
			}
			else
			{
				ai_vector_from_points3d(&actor->control.path.path.start_point, &actor->control.path.destination.point, &vector_to_destination);
			}
			ai_vector_from_points3d(&actor->input.position.body_position, &actor->control.path.destination.point, &actor_to_destination);
			finished_path = dot_product3d(&vector_to_destination, &actor_to_destination) < 0.0f;
		}
	}
	else if (dist_squared < destination_tolerance * destination_tolerance)
	{
		finished_path = true;
	}
	else if (actor->control.path.destination_orders.keep_moving && dist_squared < (destination_tolerance + 0.5f) * (destination_tolerance + 0.5f))
	{
		unit_datum *unit = unit_get(actor->meta.unit_index);
		real_vector3d vector_to_destination;

		ai_vector_from_points3d(&actor->input.position.body_position, &actor->control.path.destination.point, &vector_to_destination);
		if (dot_product3d(&unit->object.translational_velocity, &vector_to_destination) < 0.0f)
		{
			finished_path = true;
		}
	}

	return finished_path;
}

bool actor_set_persistent_movement_override(
	long actor_index,
	real_point3d *position,
	real_vector3d *direction,
	real distance,
	short ticks)
{
	actor_datum *actor = actor_get(actor_index);

	plane3d_from_point_and_normal(&actor->control.persistent_movement_plane, position, direction);
	actor->control.persistent_movement_distance = distance;
	actor->control.persistent_movement_ticks = ticks;
	actor->control.persistent_movement_override_valid = true;
	actor->control.stuck = false;
	return true;
}

bool actor_move_freeze(long actor_index, short ticks)
{
	actor_datum *actor = actor_get(actor_index);

	if (actor->control.freeze_ticks < ticks)
	{
		actor->control.freeze_ticks = ticks;
	}
	return true;
}

static bool actor_persistent_override_get_movement(long actor_index, real_vector3d *override_direction)
{
	actor_datum *actor = actor_get(actor_index);
	bool result = false;

	if (actor->control.persistent_movement_override_valid)
	{
		result = true;
		if (plane3d_distance_to_point(&actor->control.persistent_movement_plane, &actor->input.position.body_position) > actor->control.persistent_movement_distance)
		{
			result = false;
		}
		else if (actor->control.persistent_movement_ticks == 0)
		{
			result = false;
		}
		else if (actor->control.stuck)
		{
			result = false;
		}
		else
		{
			*override_direction = actor->control.persistent_movement_plane.n;
			if (actor->control.persistent_movement_ticks > 0)
			{
				actor->control.persistent_movement_ticks--;
			}
		}

		if (!result)
		{
			actor->control.persistent_movement_override_valid = false;
			actor->control.persistent_movement_ticks = 0;
		}
	}

	return result;
}

static void actor_movement_update_posing(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	bool allow_posing = false;
	bool is_posing = false;
	character_idle_properties *idle_properties = character_definition_idle_multi_properties_get(actor_index);

	if (!actor->meta.swarm && idle_properties != NULL)
	{
		if (actor->control.posing)
		{
			string_id mode;
			string_id state;
			if (unit_animation_get_seat_and_state(actor->meta.unit_index, &mode, &state))
			{
				is_posing = (state == _string_id_posing);
			}
		}

		if (actor->commands.first_command_script_index != NONE)
		{
			allow_posing = false;
		}
		else if ((actor->output.movement_type == _string_id_combat && unit_animation_weapon_raised(actor->meta.unit_index)) || actor->state.combat_status >= _actor_combat_status_certain)
		{
			allow_posing = false;
		}
		else if (!is_posing && unit_is_busy(actor->meta.unit_index))
		{
			allow_posing = false;
		}
		else if (actor->control.pending_impulse != 0)
		{
			allow_posing = false;
		}
		else if (!is_posing && actor->control.glance_timer > 0)
		{
			allow_posing = false;
		}
		else
		{
			allow_posing = (actor->control.moving && actor->orders.move.allow_moving_poses) || ((!actor->control.moving || is_posing) && actor->orders.move.allow_poses);
		}

		if (is_posing && !allow_posing)
		{
			unit_animation_set_seat_and_state(actor->meta.unit_index, _string_id_current, _string_id_idle, k_pose_blend_time, 0);
		}
		else if (!actor->control.posing && allow_posing)
		{
			real pose_time = _real_random_range(get_random_seed_address(), "ai-pose-timer", THIS_FILE, 429, idle_properties->min_pose_delay_time, idle_properties->max_pose_delay_time);
			actor->control.pose_timer = game_seconds_to_ticks_round(pose_time);
		}

		if (allow_posing && !is_posing)
		{
			actor->control.pose_timer--;
			if (actor->control.pose_timer <= 0)
			{
				real pose_time = _real_random_range(get_random_seed_address(), "ai-pose-timer", THIS_FILE, 443, idle_properties->min_pose_delay_time, idle_properties->max_pose_delay_time);
				actor_impulse_submit(actor_index, _string_id_posing, NULL);
				actor->control.pose_timer = game_seconds_to_ticks_round(pose_time);
			}
		}
	}

	actor->control.posing = allow_posing;
}

void actor_move_update(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	short iteration_index = 0;

	profile_enter(ai_moving_section);
	actor_look_affect_movement(actor_index);
	match_assert_valid_real_normal3d(THIS_FILE, 470, &actor->input.facing_vector);
	actor->control.face_exactly = false;
	actor->control.free_facing_vector = true;
	actor->control.desired_facing_vector = actor->input.facing_vector;

	if (actor->control.persistent_movement_override_valid)
	{
		real_vector3d override_direction;
		if (actor_persistent_override_get_movement(actor_index, &override_direction))
		{
			actor->orders.move.override_movement_direction = true;
			actor->orders.move.override_movement_direction_vector = override_direction;
		}
	}

	if (actor->orders.move.override_movement_direction)
	{
		actor->control.moving_towards_vector = actor->orders.move.override_movement_direction_vector;
		actor->control.moving = true;
		actor->control.free_facing_vector = false;
	}

	if (actor->control.freeze_ticks > 0)
	{
		actor->control.freeze_ticks--;
		actor->orders.move.scripted_disallow_movement = true;
	}

	if (actor->orders.move.scripted_disallow_movement)
	{
		actor->control.moving = false;
	}
	else
	{
		long weapon_index = actor_get_weapon(actor_index);
		if (weapon_index != NONE)
		{
			object_datum *weapon = (object_datum *)object_get_and_verify_type(weapon_index, _object_mask_weapon);
			character_weapon_properties *weapon_properties = character_weapon_properties_get(actor_index, weapon->definition_index);
			if (weapon_properties != NULL && TEST_BIT(weapon_properties->flags, _character_weapon_burst_inhibits_movement_bit) && actor->control.fire_state == _actor_fire_state_bursting)
			{
				actor->control.moving = false;
			}
		}
	}

	do
	{
		switch (actor->input.vehicle_driver_type)
		{
		case _actor_vehicle_driver_directional_ground:
			actor_move_calculate_directional_ground_movement(
				actor_index,
				actor->input.root_vehicle_index,
				&actor->control.moving_towards_vector,
				&actor->control.desired_facing_vector,
				&actor->control.moving_facing_direction,
				&actor->output.throttle,
				&actor->control.movement_thwarted,
				&actor->control.movement_complete,
				iteration_index);
			break;
		case _actor_vehicle_driver_directional_flying:
			actor_move_calculate_directional_flying_movement(
				actor_index,
				actor->input.root_vehicle_index,
				&actor->control.moving_towards_vector,
				&actor->control.desired_facing_vector,
				&actor->control.moving_facing_direction,
				&actor->output.throttle,
				&actor->control.movement_thwarted,
				&actor->control.movement_complete,
				iteration_index);
			break;
		case _actor_vehicle_driver_nondirectional_flying:
			actor_move_calculate_nondirectional_flying_movement(
				actor_index,
				actor->input.root_vehicle_index,
				&actor->control.moving_towards_vector,
				&actor->control.desired_facing_vector,
				&actor->control.moving_facing_direction,
				&actor->output.throttle,
				&actor->control.movement_thwarted,
				&actor->control.movement_complete,
				iteration_index);
			break;
		case _actor_vehicle_driver_nondirectional_ground:
			actor_move_calculate_nondirectional_ground_movement(
				actor_index,
				actor->input.root_vehicle_index,
				&actor->control.moving_towards_vector,
				&actor->control.desired_facing_vector,
				&actor->control.moving_facing_direction,
				&actor->output.throttle,
				&actor->control.movement_thwarted,
				&actor->control.movement_complete,
				iteration_index);
			break;
		case _actor_vehicle_driver_none:
			if (actor->state.flying)
			{
				actor_move_calculate_nondirectional_flying_movement(
					actor_index,
					actor->meta.unit_index,
					&actor->control.moving_towards_vector,
					&actor->control.desired_facing_vector,
					&actor->control.moving_facing_direction,
					&actor->output.throttle,
					&actor->control.movement_thwarted,
					&actor->control.movement_complete,
					iteration_index);
			}
			else if (((unit_datum *)object_get_and_verify_type(actor->meta.unit_index, _object_mask_all))->object.object_identifier.get_type() == _object_type_biped)
			{
				match_assert(THIS_FILE, 605, actor->meta.unit_index != NONE);
				switch (biped_get_movement_type(actor->meta.unit_index))
				{
				case c_character_physics_component::_mode_flying:
					actor_move_calculate_nondirectional_flying_movement(
						actor_index,
						actor->meta.unit_index,
						&actor->control.moving_towards_vector,
						&actor->control.desired_facing_vector,
						&actor->control.moving_facing_direction,
						&actor->output.throttle,
						&actor->control.movement_thwarted,
						&actor->control.movement_complete,
						iteration_index);
					break;
				case c_character_physics_component::_mode_climbing:
					actor_move_calculate_climbing_movement(
						actor_index,
						&actor->control.moving_towards_vector,
						&actor->control.desired_facing_vector,
						&actor->control.moving_facing_direction,
						&actor->output.throttle,
						&actor->control.movement_thwarted,
						&actor->control.movement_complete,
						iteration_index);
					break;
				default:
					actor_move_calculate_ground_movement(
						actor_index,
						&actor->control.moving_towards_vector,
						&actor->control.desired_facing_vector,
						&actor->control.moving_facing_direction,
						&actor->output.throttle,
						&actor->control.movement_thwarted,
						&actor->control.movement_complete,
						iteration_index);
					break;
				}
			}
			break;
		default:
			actor->control.moving = false;
			actor->control.movement_complete = false;
			actor->control.moving_facing_direction = _actor_facing_forward;
			break;
		}
		iteration_index++;
	} while (!actor->orders.move.override_movement_direction && actor->control.movement_complete && actor_advance_path(actor_index) && actor->control.moving);

	match_assert_valid_real_normal3d(THIS_FILE, 667, &actor->control.desired_facing_vector);

	if (actor->control.movement_complete)
	{
		actor->control.moving = false;
	}

	if (actor->control.moving)
	{
		real distance_squared = distance_squared3d(&actor->input.position.body_position, &actor->control.stuck_point);
		if (distance_squared < k_stuck_distance * k_stuck_distance)
		{
			actor->control.stuck_ticks++;
		}
		else
		{
			actor->control.stuck_ticks = 0;
			actor->control.stuck_point = actor->input.position.body_position;
		}

		if (game_ticks_to_seconds((real)actor->control.stuck_ticks) > 2.0f)
		{
			actor->control.stuck = true;
			if (actor_path_executing(actor_index))
			{
				path_error_stage_advance(&actor->control.path.path.error_info);
				actor->control.stuck_ticks = 0;
			}
		}
	}
	else
	{
		actor->control.stuck = false;
		actor->control.stuck_ticks = 0;
		actor->control.stuck_point = actor->input.position.body_position;
	}

	if (actor->control.isolation_count > 5)
	{
		behavior_stimulus_register(actor_index, _cure_isolation_behavior, (short)game_seconds_to_ticks_round(1.0f), _desire_important, _root_behavior, _dive_impulse, _custom_entry_type_after);
		actor->control.isolation_count = 0;
	}

	if (actor->control.moving)
	{
		actor->control.free_facing_vector = false;
	}

	{
		character_movement_properties *movement_properties = character_definition_movement_properties_get(actor->meta.character_definition_index);
		bool crouch = false;

		if ((movement_properties == NULL || !TEST_BIT(movement_properties->flags, _character_movement_disallow_crouch_bit)) && !actor->input.passenger)
		{
			if (actor_path_has_path(actor_index) && actor->control.moving)
			{
				crouch = actor->orders.move.moving_crouch;
			}
			else
			{
				crouch = actor->orders.move.stationary_crouch;
			}
		}
		actor_unit_control_crouch(actor_index, crouch);
	}

	actor_movement_update_posing(actor_index);
	profile_exit(ai_moving_section);
}

void actor_moving_fix_throttle(long object_index, real_vector3d *desired_facing_vector, real_vector3d *throttle)
{
	real_vector3d left_vector;
	real_vector3d up_vector;
	real_vector3d object_forward;
	real_vector3d object_left;
	real_vector3d object_up;
	real_vector3d world_throttle;
	real_vector3d new_throttle;

	real_vector3d_build_axes_from_forward(desired_facing_vector, &left_vector, &up_vector);
	object_get_orientation(object_index, &object_forward, NULL);
	real_vector3d_build_axes_from_forward(&object_forward, &object_left, &object_up);

	/* the parentheses are needed for the match */
	point_from_line3d((real_point3d const *)global_zero_vector3d, &object_forward, throttle->i, (real_point3d *)&world_throttle);
	point_from_line3d((real_point3d const *)&world_throttle, &object_left, (throttle->j), (real_point3d *)&world_throttle);
	point_from_line3d((real_point3d const *)&world_throttle, &object_up, (throttle->k), (real_point3d *)&world_throttle);

	new_throttle.i = dot_product3d(desired_facing_vector, &world_throttle);
	new_throttle.j = dot_product3d(&left_vector, &world_throttle);
	new_throttle.k = dot_product3d(&up_vector, &world_throttle);

	*throttle = new_throttle;
}

void actor_get_stopping_distances(
	long actor_index,
	real *current_stopping_distance_reference,
	real *maximum_stopping_distance_reference)
{
	actor_datum *actor = actor_get(actor_index);
	real maximum_velocity;
	real acceleration_delta;
	real deceleration_delta;
	real current_velocity;

	current_velocity = 0.0f;
	maximum_velocity = 2.5f;
	acceleration_delta = 15.0f;
	deceleration_delta = 24.0f;

	if (actor->input.root_vehicle_index != NONE)
	{
		switch (actor->input.vehicle_driver_type)
		{
		case _actor_vehicle_driver_nondirectional_ground:
			{
				unit_datum *vehicle = (unit_datum *)object_get_and_verify_type(actor->input.root_vehicle_index, _object_mask_vehicle);
				vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
				match_assert(THIS_FILE, 799, vehicle_definition);
				current_velocity = dot_product3d(&vehicle->object.translational_velocity, &vehicle->object.forward);
				maximum_velocity = vehicle_definition->vehicle.speed.maximum_forward_speed;
				acceleration_delta = vehicle_definition->vehicle.speed.acceleration;
				deceleration_delta = acceleration_delta;
			}
			break;
		}
	}
	else if (actor->meta.unit_index != NONE)
	{
		biped_datum *biped = biped_try_and_get(actor->meta.unit_index);
		if (biped != NULL)
		{
			struct biped_definition *biped_definition = biped_definition_get(biped->definition_index);
			current_velocity = dot_product3d(&biped->object.translational_velocity, &biped->object.forward);
			if (biped->biped.physics.get_mode() == c_character_physics_component::_mode_flying)
			{
				maximum_velocity = match_assert_return(THIS_FILE, 821, biped_definition)->biped.physics.flying.flying_velocity;
				acceleration_delta = biped_definition->biped.physics.flying.flying_acceleration;
				deceleration_delta = biped_definition->biped.physics.flying.flying_deceleration;
				if (actor->control.crouching && biped_definition->biped.physics.flying.flying_crouch_velocity_modifier > 0.0f)
				{
					maximum_velocity *= biped_definition->biped.physics.flying.flying_crouch_velocity_modifier;
					acceleration_delta *= biped_definition->biped.physics.flying.flying_crouch_velocity_modifier;
					deceleration_delta *= biped_definition->biped.physics.flying.flying_crouch_velocity_modifier;
				}
			}
		}
	}

	if (current_stopping_distance_reference != NULL)
	{
		*current_stopping_distance_reference = (current_velocity * current_velocity) / (2.0f * deceleration_delta);
	}

	if (maximum_stopping_distance_reference != NULL)
	{
		maximum_velocity = (current_velocity > maximum_velocity) ? current_velocity : maximum_velocity;
		*maximum_stopping_distance_reference =
			((maximum_velocity * maximum_velocity) - (current_velocity * current_velocity)) / (2.0f * acceleration_delta) +
			(maximum_velocity * maximum_velocity) / (2.0f * deceleration_delta);
	}
}

bool actor_move_halt(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	bool success;

	if (actor->input.vehicle_driver_type == _actor_vehicle_driver_directional_flying && actor->control.moving)
	{
		success = actor_move_to_point(actor_index, &actor->input.position.body_position, NONE, NONE, true);
	}
	else
	{
		actor_set_current_firing_position(actor_index, FP_REF_NONE);
		if (actor->control.path.destination_orders.destination_type != _destination_halt)
		{
			actor->control.path.destination_orders.destination_type = _destination_halt;
		}
		success = actor_path_refresh(actor_index, true, NULL);
	}

	return success;
}

bool actor_move_to_point(
	long actor_index,
	real_point3d *destination,
	long sector_index,
	long ignore_target_object_index,
	bool keep_moving)
{
	ai_point3d ai_destination;

	ai_destination.point = *destination;
	ai_destination.reference_frame = NONE;
	return actor_move_to_point(actor_index, &ai_destination, sector_index, ignore_target_object_index, keep_moving);
}

bool actor_move_to_point(
	long actor_index,
	ai_point3d *destination,
	long sector_index,
	long ignore_target_object_index,
	bool keep_moving)
{
	actor_datum *actor = actor_get(actor_index);
	bool result = true;

	match_assert(THIS_FILE, 930, destination);

	if (actor->state.flying || sector_index != NONE)
	{
		actor_set_current_firing_position(actor_index, FP_REF_NONE);
		if (actor->control.path.destination_orders.destination_type != _destination_raw_location ||
			actor->control.path.destination_orders.raw.sector_index != sector_index ||
			ai_distance_squared3d(destination, &actor->control.path.destination_orders.raw.point) > (0.1f * 0.1f))
		{
			actor_path_clear(actor_index);
			reset_destination_orders(&actor->control.path.destination_orders);
			actor->control.path.destination_orders.destination_type = _destination_raw_location;
			actor->control.path.destination_orders.keep_moving = keep_moving;
			actor->control.path.destination_orders.raw.point = *destination;
			actor->control.path.destination_orders.raw.sector_index = sector_index;
			actor->control.path.destination_orders.ignore_target_object_index = ignore_target_object_index;
			if (actor->state.flying)
			{
				actor->control.flying_turn.movement_mode = _movement_mode_none;
			}
			result = actor_path_refresh(actor_index, true, NULL);
		}
		else if (actor->meta.pathfinding_timeslice && !actor->control.path.refreshed_this_tick)
		{
			result = actor_path_refresh(actor_index, false, NULL);
		}
	}
	else
	{
		actor_path_clear(actor_index);
		result = false;
	}

	return result;
}

static void reset_destination_orders(actor_destination_orders *orders)
{
	orders->destination_type = _destination_none;
	orders->keep_moving = false;
	orders->scripted_goal_throttle = 0.0f;
	orders->scripted_speed = 0.0f;
	orders->destination_tolerance = 0.0f;
	orders->path_destination_tolerance = 0.0f;
	orders->desired_facing_go_by = false;
	orders->desired_facing_valid = false;
	orders->ignore_target_object_index = NONE;
	orders->arrive_at_cover = false;
}

bool actor_fly_to_point(
	long actor_index,
	ai_point3d *destination,
	long ignore_target_object_index,
	bool keep_moving)
{
	actor_datum *actor = actor_get(actor_index);
	bool result = true;

	match_assert(THIS_FILE, 980, destination);
	actor_set_current_firing_position(actor_index, FP_REF_NONE);

	if (actor->control.path.destination_orders.destination_type != _destination_raw_airborne_location ||
		ai_distance_squared3d(destination, &actor->control.path.destination_orders.raw.point) > (0.1f * 0.1f))
	{
		actor_path_clear(actor_index);
		reset_destination_orders(&actor->control.path.destination_orders);
		actor->control.path.destination_orders.destination_type = _destination_raw_airborne_location;
		actor->control.path.destination_orders.keep_moving = keep_moving;
		actor->control.path.destination_orders.raw.point = *destination;
		actor->control.path.destination_orders.raw.sector_index = NONE;
		actor->control.path.destination_orders.ignore_target_object_index = ignore_target_object_index;
		actor->control.flying_turn.movement_mode = _movement_mode_none;
		result = actor_path_refresh(actor_index, true, NULL);
	}
	else if (actor->meta.pathfinding_timeslice && !actor->control.path.refreshed_this_tick)
	{
		result = actor_path_refresh(actor_index, false, NULL);
	}

	return result;
}

static bool actor_move_to_firing_position_internal(
	long actor_index,
	short type,
	firing_position_ref fp_ref,
	path_state *cached_path_state,
	bool keep_moving)
{
	bool result = true;
	actor_datum *actor = actor_get(actor_index);

	if (actor->control.path.destination_orders.destination_type != type ||
		*(long *)&actor->control.path.destination_orders.firing_position.firing_position_index != *(long *)&fp_ref)
	{
		actor_path_clear(actor_index);
		if (cached_path_state != NULL)
		{
			actor->control.path.path.error_info = cached_path_state->error_info;
		}
		reset_destination_orders(&actor->control.path.destination_orders);
		actor->control.path.destination_orders.destination_type = type;
		actor->control.path.destination_orders.firing_position.firing_position_index = fp_ref;
		actor->control.path.destination_orders.firing_position.hit_waypoint = false;
		actor->firing_positions.moved_away_from_firing_position = false;
		actor->control.path.destination_orders.keep_moving = keep_moving;
		result = actor_path_refresh(actor_index, true, cached_path_state);
	}
	else if (actor->meta.pathfinding_timeslice && !actor->control.path.refreshed_this_tick)
	{
		if (actor->control.path.path.error_info.error_stage > 0)
		{
			cached_path_state = NULL;
		}
		result = actor_path_refresh(actor_index, false, cached_path_state);
	}

	return result;
}

bool actor_move_to_perch(
	long actor_index,
	firing_position_ref fp_ref,
	path_state *cached_path_state)
{
	return actor_move_to_firing_position_internal(actor_index, _destination_perch, fp_ref, cached_path_state, false);
}

bool actor_move_to_air_position(
	long actor_index,
	firing_position_ref fp_ref,
	path_state *cached_path_state,
	bool keep_moving)
{
	return actor_move_to_firing_position_internal(actor_index, _destination_airborne_firing_position, fp_ref, cached_path_state, keep_moving);
}

bool actor_move_to_firing_position(
	long actor_index,
	firing_position_ref fp_ref,
	path_state *cached_path_state,
	bool keep_moving)
{
	return actor_move_to_firing_position_internal(actor_index, _destination_firing_position, fp_ref, cached_path_state, keep_moving);
}

bool actor_move_to_prop(
	long actor_index,
	long prop_ref_index,
	real distance,
	bool keep_moving)
{
	bool result = false;
	actor_datum *actor = actor_get(actor_index);
	bool rebuild = false;

	actor_set_current_firing_position(actor_index, FP_REF_NONE);
	actor->control.path.destination_orders.keep_moving = keep_moving;

	if (actor->control.path.destination_orders.destination_type != _destination_prop ||
		actor->control.path.destination_orders.prop.prop_index != prop_ref_index ||
		actor->control.path.destination_orders.path_destination_tolerance != distance)
	{
		rebuild = true;
	}
	else
	{
		real accept_radius = 0.0f;
		prop_state *state = prop_state_get(prop_ref_index);
		prop_find_pathfinding_location(prop_ref_index);
		if (actor->state.flying)
		{
			accept_radius = ai_distance3d(&actor->control.path.destination.point, &state->center_of_mass);
		}
		else
		{
			actor->control.path.destination.point = state->pathfinding_point;
			if (actor->control.path.path.endpoint.point.reference_frame != state->pathfinding_point.reference_frame ||
				actor->control.path.path.endpoint.sector_index != state->pathfinding_sector_index)
			{
				rebuild = true;
			}
			else
			{
				accept_radius = ai_distance3d(&actor->control.path.path.endpoint.point, &state->pathfinding_point);
			}
		}

		if (accept_radius > distance)
		{
			rebuild = true;
		}
	}

	if (rebuild)
	{
		prop_ref_datum *prop_ref = prop_ref_get(prop_ref_index);
		prop_state *state = prop_state_get(prop_ref);

		actor_path_clear(actor_index);
		reset_destination_orders(&actor->control.path.destination_orders);
		actor->control.path.destination_orders.destination_type = _destination_prop;
		actor->control.path.destination_orders.prop.prop_index = prop_ref_index;
		actor->control.path.destination_orders.path_destination_tolerance = distance;
		actor->control.path.destination_orders.ignore_target_object_index =
			(state->vehicle_index == NONE) ? prop_ref->object_index : state->vehicle_index;
		if (actor->state.flying)
		{
			actor->control.flying_turn.movement_mode = _movement_mode_none;
		}
	}
	result = actor_path_refresh(actor_index, rebuild, NULL);
	actor_perception_unreachable(actor_index, prop_ref_index, !result);

	return result;
}

bool actor_move_to_cover_point(
	long actor_index,
	firing_position_ref new_firing_position_index,
	firing_position *runtime_firing_position,
	object_marker *markers,
	bool aiming_at_target,
	ai_point3d *marker_point_ref,
	real_vector3d *marker_alignment_ref,
	char *corner_type_ref,
	bool *found_ref)
{
	actor_datum *actor = actor_get(actor_index);
	bool success = false;
	bool entry_point_valid = false;
	char corner_type;
	firing_position_definition *firing_position;
	ai_point3d destination_point;
	long entry_sector;
	ai_point3d cover_marker_position;
	real_vector3d cover_marker_alignment;

	actor_find_pathfinding_location(actor_index);
	firing_position = firing_position_ref_get_definition(new_firing_position_index);

	if (!FIRING_POSITION_REF_DYNAMIC(new_firing_position_index))
	{
		if (match_assert_return(THIS_FILE, 1179, runtime_firing_position)->cornering_type != _action_corner_none &&
			runtime_cornering_get_entry(actor_index, &match_assert_return(THIS_FILE, 1183, firing_position)->position, firing_position->sector_index, &runtime_firing_position->marker_point, &runtime_firing_position->marker_alignment, runtime_firing_position->cornering_type, aiming_at_target, &destination_point, &entry_sector))
		{
			cover_marker_position.point = runtime_firing_position->marker_point;
			cover_marker_position.reference_frame = firing_position->position.reference_frame;
			corner_type = (char)runtime_firing_position->cornering_type;
			if (ai_reference_frame_transform_vector(firing_position->position.reference_frame, &runtime_firing_position->marker_alignment, &cover_marker_alignment))
			{
				entry_point_valid = true;
			}
		}
	}
	else if (markers != NULL)
	{
		short position_index = new_firing_position_index.firing_position_index;
		dynamic_firing_set_datum *firing_set;
		match_assert(THIS_FILE, 1204, FIRING_POSITION_REF_DYNAMIC(new_firing_position_index));
		firing_set = DATUM_GET_ABSOLUTE(dynamic_firing_set_data, FIRING_POSITION_REF_SET_INDEX(new_firing_position_index), dynamic_firing_set_datum);
		if (firing_set->type == _dynamic_set_cover_markers)
		{
			match_assert(THIS_FILE, 1216, (position_index >= 0) && (position_index < firing_set->position_count));
			ai_reference_frame_inverse_transform_point(firing_set->position.reference_frame, &markers[position_index].matrix.position, &cover_marker_position.point);
			cover_marker_position.reference_frame = firing_set->position.reference_frame;
			if (runtime_firing_position->cornering_type == _action_corner_left || runtime_firing_position->cornering_type == _action_corner_right || runtime_firing_position->cornering_type == _action_bunker)
			{
				corner_type = (char)runtime_firing_position->cornering_type;
				scale_vector3d(&markers[position_index].matrix.up, -1.0f, &cover_marker_alignment);
				cover_marker_alignment.k = 0.0f;
				if (normalize3d(&cover_marker_alignment) > 0.0f)
				{
					long mode_name = NONE;
					real_point3d entry_point;
					switch (corner_type)
					{
					case _action_corner_left:
						mode_name = aiming_at_target ? _string_id_corner_open_left : _string_id_corner_cover_left;
						break;
					case _action_corner_right:
						mode_name = aiming_at_target ? _string_id_corner_open_right : _string_id_corner_cover_right;
						break;
					case _action_bunker:
						mode_name = aiming_at_target ? _string_id_bunker_open : _string_id_bunker_cover;
						break;
					}
					if (ai_hint_find_root_entry_point(actor_index, (string_id)mode_name, _string_id_enter, &markers[position_index].matrix.position, &cover_marker_alignment, &entry_point, NULL, NULL, NULL))
					{
						ai_reference_frame_inverse_transform_point(firing_set->position.reference_frame, &entry_point, &destination_point.point);
						destination_point.reference_frame = firing_set->position.reference_frame;
						if (sector_index_from_point_and_sector(&firing_set->position.point, firing_set->sector_index, &destination_point.point, &entry_sector))
						{
							entry_point_valid = true;
						}
					}
				}
			}
		}
	}

	if (entry_point_valid)
	{
		*found_ref = true;
		if (actor->input.pathfinding_point.reference_frame == firing_position->position.reference_frame)
		{
			c_enum<e_unit_posture, short, _unit_posture_none, k_unit_posture_count> posture = unit_action_get_current_posture(actor->meta.unit_index);
			if (posture == _unit_posture_wall_lean || posture == _unit_posture_wall_lean_open)
			{
				real_point3d world_marker;
				real_point3d origin;
				real_vector3d forward;

				ai_point_get_position(&cover_marker_position, &world_marker);
				object_get_origin(actor->meta.unit_index, &origin);
				object_get_orientation(actor->meta.unit_index, &forward, NULL);
				if (distance_squared3d(&origin, &world_marker) < (0.1f * 0.1f) && dot_product3d(&forward, &cover_marker_alignment) > 0.99f)
				{
					destination_point = actor->input.pathfinding_point;
				}
			}
		}

		if (actor_move_to_point(actor_index, &destination_point, entry_sector, NONE, false))
		{
			success = true;
			actor->control.path.destination_orders.arrive_at_cover = true;
			*marker_point_ref = cover_marker_position;
			*marker_alignment_ref = cover_marker_alignment;
			*corner_type_ref = corner_type;
			actor_set_current_firing_position(actor_index, new_firing_position_index);
		}
	}

	return success;
}

bool actor_moving_attempt_wall_open_attach(
	long actor_index,
	short corner_type,
	ai_point3d *marker_point,
	real_vector3d *marker_alignment,
	bool aiming_at_target)
{
	actor_datum *actor = actor_get(actor_index);
	bool result = false;

	if (!unit_is_busy(actor->meta.unit_index))
	{
		bool allow = true;
		real_point3d world_marker_point;

		ai_point_get_position(marker_point, &world_marker_point);
		if (distance_squared3d(&world_marker_point, &actor->input.position.body_position) > 0.5f)
		{
			allow = false;
		}

		if (allow && aiming_at_target)
		{
			prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
			prop_state *state = prop_state_get(pref);
			real_vector3d vector_to_target;

			vector_from_points3d(&actor->input.position.body_position, &state->body_position, &vector_to_target);
			vector_to_target.k = 0.0f;
			if (normalize3d(&vector_to_target) > 0.0f)
			{
				real dot = dot_product3d(&vector_to_target, marker_alignment);
				if (dot < 0.707106769f)
				{
					allow = false;
				}
			}
			else
			{
				allow = false;
			}
		}

		if (allow)
		{
			unit_action_request request;

			request.type = _unit_action_wall_lean_open;
			request.wall_lean.point = world_marker_point;
			request.wall_lean.alignment = *marker_alignment;
			request.wall_lean.corner_type = corner_type;
			result = unit_action_submit(actor->meta.unit_index, &request);
		}
	}

	return result;
}

bool actor_move_animation_busy(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	bool busy = actor->meta.unit_index != NONE && unit_is_busy(actor->meta.unit_index);
	return busy;
}

bool actor_move_try_evasion_vector(
	long actor_index,
	real_vector2d *evasion_vector,
	real evade_distance,
	real maximum_ledge_height,
	bool *evasion_is_ledge_reference,
	path_collision_result *result)
{
	actor_datum *actor = actor_get(actor_index);
	bool found_evasion = false;
	bool evasion_is_ledge = false;

	match_assert(THIS_FILE, 1417, evasion_vector && result);

	if (actor->state.flying)
	{
	}
	else
	{
		pathfinding_data *pf_data = global_pathfinding_data_get();
		real_point2d evasion_point;
		real_vector3d evasion_vector3d;

		point_from_line2d((real_point2d *)&actor->input.position.body_position, evasion_vector, evade_distance, &evasion_point);
		actor_find_pathfinding_location(actor_index);
		evasion_vector3d.i = evasion_vector->i;
		evasion_vector3d.j = evasion_vector->j;
		evasion_vector3d.k = 0.0f;

		if (pf_data != NULL)
		{
			real_vector3d local_evasion_vector;
			bool collision;
			ai_reference_frame_inverse_transform_vector(actor->input.pathfinding_point.reference_frame, &evasion_vector3d, &local_evasion_vector);
			collision = pathfinding_test_ray2d(pf_data, &actor->input.pathfinding_point.point, actor->input.pathfinding_sector_index, NONE, &local_evasion_vector, evade_distance, result);
			if (!collision && result->sector_index != NONE)
			{
				found_evasion = true;
			}
		}

		if (!found_evasion && maximum_ledge_height > 0.0f)
		{
			real_point3d actor_midpoint;
			collision_bsp_test_vector_result result;
			real_vector3d collision_vector;
			collision_bsp *collision_bsp = global_collision_bsp_get();

			midpoint3d(&actor->input.position.body_position, &actor->input.position.head_position, &actor_midpoint);
			scale_vector2d(evasion_vector, evade_distance, (real_vector2d *)&collision_vector);
			collision_vector.k = 0.0f;
			if (!collision_bsp_test_vector(k_movement_collision_flags, collision_bsp, 0, NULL, &actor_midpoint, &collision_vector, k_real_max, &result))
			{
				found_evasion = true;
				evasion_is_ledge = true;
				if (maximum_ledge_height < k_real_max)
				{
					real_point3d down_ray_start;
					real_vector3d down_ray_vector;
					point_from_line3d(&actor_midpoint, &collision_vector, 1.0f, &down_ray_start);
					scale_vector3d(global_down3d, maximum_ledge_height, &down_ray_vector);
					if (!collision_bsp_test_vector(k_movement_collision_flags, collision_bsp, 0, NULL, &down_ray_start, &down_ray_vector, k_real_max, &result))
					{
						found_evasion = false;
					}
				}
			}
		}
	}

	if (evasion_is_ledge_reference != NULL)
	{
		*evasion_is_ledge_reference = evasion_is_ledge;
	}

	return found_evasion;
}

bool actor_move_try_evasion_direction(
	long actor_index,
	real_vector2d *alignment_vector,
	real evade_distance,
	short *evade_direction_reference,
	real maximum_ledge_height,
	bool *evasion_is_ledge_reference,
	path_collision_result *result)
{
	bool success = false;
	short attempt_count = 1;
	real_vector2d evasion_vector;
	short evade_direction;

	match_assert(THIS_FILE, 1538, alignment_vector && evade_direction_reference && result);
	evade_direction = *evade_direction_reference;

	switch (evade_direction)
	{
	case _actor_evade_left:
		set_real_vector2d(&evasion_vector, -alignment_vector->j, alignment_vector->i);
		break;
	case _actor_evade_right:
		set_real_vector2d(&evasion_vector, alignment_vector->j, -alignment_vector->i);
		break;
	case _actor_evade_forward:
		set_real_vector2d(&evasion_vector, alignment_vector->i, alignment_vector->j);
		break;
	case _actor_evade_back:
		set_real_vector2d(&evasion_vector, -alignment_vector->i, -alignment_vector->j);
		break;
	case _actor_evade_random_side:
		{
			actor_datum *actor = actor_get(actor_index);
			attempt_count = 2;
			if (actor->control.moving)
			{
				real_vector2d left_vector;
				real dot;
				set_real_vector2d(&left_vector, -alignment_vector->j, alignment_vector->i);
				dot = dot_product2d((real_vector2d *)&actor->control.moving_towards_vector, &left_vector);
				if (dot > 0.5f)
				{
					evade_direction = _actor_evade_left;
					set_real_vector2d(&evasion_vector, -alignment_vector->j, alignment_vector->i);
				}
				else if (dot < -0.5f)
				{
					evade_direction = _actor_evade_right;
					set_real_vector2d(&evasion_vector, alignment_vector->j, -alignment_vector->i);
				}
				else
				{
					attempt_count = 0;
				}
			}
			else if (_random_boolean(get_random_seed_address(), "ai-evade-direction", THIS_FILE, 1591))
			{
				evade_direction = _actor_evade_left;
				set_real_vector2d(&evasion_vector, -alignment_vector->j, alignment_vector->i);
			}
			else
			{
				evade_direction = _actor_evade_right;
				set_real_vector2d(&evasion_vector, alignment_vector->j, -alignment_vector->i);
			}
		}
		break;
	default:
		match_halt(THIS_FILE, 1606);
		break;
	}

	for (short attempt_index = 0; attempt_index < attempt_count; )
	{
		if (actor_move_try_evasion_vector(actor_index, &evasion_vector, evade_distance, maximum_ledge_height, evasion_is_ledge_reference, result))
		{
			success = true;
			break;
		}
		negate_vector2d(&evasion_vector, &evasion_vector);
		attempt_index++;
		evade_direction ^= 1;
	}

	*evade_direction_reference = success ? evade_direction : NONE;
	return success;
}

bool actor_aim_jump(
	long actor_index,
	long unit_index,
	bool leap,
	real jump_magnitude,
	real_vector3d *jump_velocity)
{
	actor_datum *actor = actor_get(actor_index);

	match_assert(THIS_FILE, 1642, !actor->meta.swarm);

	if (actor->input.root_vehicle_index != NONE)
	{
	}
	else if (actor->control.jumping_targeted)
	{
		if (global_behavior_list[actor->state.behavior_states[actor->state.leaf_layer].behavior_index]->index == _melee_leaping_charge_behavior)
		{
			leap = true;
		}
		set_real_vector3d(
			jump_velocity,
			actor->control.jump_target_horizontal_vel * actor->control.jump_alignment_vector.i,
			actor->control.jump_target_horizontal_vel * actor->control.jump_alignment_vector.j,
			actor->control.jump_target_vertical_vel);
	}
	actor->control.jumping_targeted = false;

	return true;
}

bool actor_get_movement_ground_direction(
	long actor_index,
	real_point3d *position,
	real_vector3d *direction)
{
	bool result = false;
	actor_datum *actor = actor_get(actor_index);
	unit_datum *unit = unit_get(actor->meta.unit_index);

	if (unit->object.object_identifier.get_type() == _object_type_biped)
	{
		biped_datum *biped = (biped_datum *)unit;
		c_enum<e_unit_posture, short, _unit_posture_none, k_unit_posture_count> posture = unit_action_get_current_posture(actor->meta.unit_index);
		if (posture == _unit_posture_wall_lean || posture == _unit_posture_wall_lean_open)
		{
			if (biped->biped.physics.get_mode() == c_character_physics_component::_mode_posture)
			{
				c_character_physics_mode_sentinel_datum *sentinel = biped->biped.physics.get_mode_sentinel();
				if (sentinel != NULL)
				{
					real_point3d const *sentinel_position = sentinel->get_sentinel_physics_position();
					/* an original bug: result stays false, so the caller does not use this direction and may replace the position */
					*position = *sentinel_position;
					*direction = *global_down3d;
				}
			}
		}
		else
		{
			string_id mode;
			string_id state;
			unit_animation_get_seat_and_state(actor->meta.unit_index, &mode, &state);
			if (biped->biped.physics.get_mode() == c_character_physics_component::_mode_climbing ||
				posture == _unit_posture_perch ||
				mode == _string_id_climb)
			{
				scale_vector3d(&biped->object.forward, -1.0f, direction);
				result = true;
			}
			else if (actor->input.in_midair && game_time_get() < actor->control.perch_attach_time)
			{
				real_point3d attach_point;
				ai_point_get_position(&actor->control.perch_attach_point, &attach_point);
				vector_from_points3d(&actor->input.position.body_position, &attach_point, direction);
				if (normalize3d(direction) > 0.0f)
				{
					result = true;
				}
			}
		}
	}

	return result;
}

bool actor_impulse_available(long actor_index, long animation)
{
	actor_datum *actor = actor_get(actor_index);
	bool success = false;

	if (actor->input.root_vehicle_index == NONE)
	{
		bool combat_only = false;
		success = unit_action_validate_animation(actor->meta.unit_index, (string_id)animation, &combat_only);
	}

	return success;
}

bool actor_impulse_submit(long actor_index, long animation, real_vector2d const *alignment)
{
	actor_datum *actor = actor_get(actor_index);
	bool result = false;

	if (actor->input.root_vehicle_index == NONE)
	{
		unit_action_request request;

		csmemset(&request, 0, sizeof(request));
		request.type = _unit_action_ai_impulse;
		request.ai_impulse.animation = (string_id)animation;
		if (alignment != NULL)
		{
			request.ai_impulse.alignment = *alignment;
			request.ai_impulse.valid_alignment = true;
		}

		switch (animation)
		{
		case _string_id_dive_back:
		case _string_id_dive_left:
		case _string_id_dive_front:
		case _string_id_dive_right:
		case _string_id_surprise_back:
		case _string_id_surprise_front:
			request.ai_impulse.interpolation_type = _ai_impulse_interpolation_short;
			break;
		default:
			request.ai_impulse.interpolation_type = _ai_impulse_interpolation_long;
			break;
		}

		result = unit_action_submit(actor->meta.unit_index, &request);
	}

	return result;
}

void actor_move_calculate_climbing_movement(
	long actor_index,
	real_vector3d const *desired_movement_vector,
	real_vector3d *desired_facing_vector,
	short *desired_facing_direction,
	real_vector3d *desired_throttle,
	bool *movement_thwarted,
	bool *at_destination,
	short iteration_index)
{
	actor_datum *actor = actor_get(actor_index);
	real destination_distance = k_real_max;
	path_step *current_step = NULL;
	pathfinding_hint_data *hint = NULL;
	real_vector3d move_direction;
	long hint_index = NONE;
	real_vector3d alignment2d = actor->input.facing_vector;
	real_vector3d throttle = *global_zero_vector3d;
	real_point3d position;

	actor->control.free_facing_vector = false;
	position = actor->input.position.body_position;
	if (actor->meta.unit_index != NONE)
	{
		real_matrix4x3 *root_node_matrix_ref = object_get_node_matrix(actor->meta.unit_index, 0);
		position.z = root_node_matrix_ref->position.z;
	}

	match_assert(THIS_FILE, 1892, biped_get_movement_type(actor->meta.unit_index)==c_character_physics_component::_mode_climbing);

	if (!(actor->control.moving && !actor->control.movement_complete &&
		actor->control.path.path.step_index >= 0 && actor->control.path.path.step_index < actor->control.path.path.step_count))
	{
	}
	else
	{
		if (actor_path_executing(actor_index))
		{
			current_step = &actor->control.path.path.steps[actor->control.path.path.step_index];
			hint_index = current_step->hint_index;
			if (hint_index != NONE)
			{
				hint = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1906, global_pathfinding_data_get())->hints, hint_index, pathfinding_hint_data);
			}
			destination_distance = ai_distance3d(&current_step->point, &position);
		}

		move_direction = *desired_movement_vector;
		if (normalize3d(&move_direction) == 0.0f)
		{
			move_direction = *global_up3d;
		}

		if (hint != NULL)
		{
			alignment2d = *TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1920, global_pathfinding_data_get())->sector_vertices, hint->climb.normal_index, real_vector3d);
			alignment2d.k = 0.0f;
			if (normalize3d(&alignment2d) == 0.0f)
			{
				alignment2d = actor->input.facing_vector;
				alignment2d.k = 0.0f;
				if (normalize3d(&alignment2d) == 0.0f)
				{
					alignment2d = *global_forward3d;
				}
			}
		}
		else
		{
			object_get_orientation(actor->meta.unit_index, &alignment2d, NULL);
			alignment2d.k = 0.0f;
			if (normalize3d(&alignment2d) == 0.0f)
			{
				alignment2d = actor->input.facing_vector;
				alignment2d.k = 0.0f;
				if (normalize3d(&alignment2d) == 0.0f)
				{
					alignment2d = *global_forward3d;
				}
			}
		}

		if (actor->control.moving)
		{
			if (hint != NULL && hint->type == _hint_type_climb)
			{
				if (hint->climb.mode == _climb_hint_mode_out && destination_distance < climbing_finish_distance(actor->meta.unit_index))
				{
					unit_action_request request;
					real_point3d target_point;
					ai_point_get_position(&current_step->point, &target_point);
					request.type = _unit_action_climb_detach;
					request.climb_detach.point = target_point;
					request.climb_detach.alignment = alignment2d;
					unit_action_submit(actor->meta.unit_index, &request);
					*at_destination = true;
				}
				else if (destination_distance < actor_destination_tolerance(actor_index))
				{
					*at_destination = true;
				}
			}
			else
			{
				unit_action_request request;
				request.type = _unit_action_perch;
				request.perch.perch_type = _perch_action_perch_center;
				request.perch.point = position;
				request.perch.alignment = alignment2d;
				unit_action_submit(actor->meta.unit_index, &request);
			}
		}

		if (!*at_destination)
		{
			if (move_direction.k > 0.0f)
			{
				set_real_vector3d(&throttle, 0.0f, 0.0f, 1.0f);
			}
			else if (move_direction.k < 0.0f)
			{
				set_real_vector3d(&throttle, 0.0f, 0.0f, -1.0f);
			}
		}
	}

	if (desired_facing_vector != NULL)
	{
		*desired_facing_vector = alignment2d;
	}
	if (desired_facing_direction != NULL)
	{
		*desired_facing_direction = _actor_facing_forward;
	}
	if (desired_throttle != NULL)
	{
		*desired_throttle = throttle;
	}
}

static bool handle_jump_perch_attach(long actor_index, real_vector3d *desired_facing_vector, short *desired_facing_direction)
{
	actor_datum *actor = actor_get(actor_index);
	bool result = false;

	if (!unit_is_busy(actor->meta.unit_index) && game_time_get() < actor->control.perch_attach_time)
	{
		real_point3d position;
		real_vector3d direction;

		result = true;
		ai_point_get_position(&actor->control.perch_attach_point, &position);
		vector_from_points3d(&actor->input.position.body_position, &position, &direction);
		if (normalize3d(&direction) > 0.0f)
		{
			*desired_facing_vector = direction;
			*desired_facing_direction = _actor_facing_forward;
			actor->control.free_facing_vector = false;
		}

		if (distance3d(&actor->input.position.body_position, &position) < 0.5f)
		{
			unit_action_request request;

			request.type = _unit_action_perch;
			request.perch.perch_type = _perch_action_perch_center;
			request.perch.point = position;
			if (!ai_reference_frame_transform_vector(actor->control.perch_attach_point.reference_frame, &actor->control.perch_attach_normal, &request.perch.alignment))
			{
				request.perch.alignment = actor->control.perch_attach_normal;
			}
			if (unit_action_submit(actor->meta.unit_index, &request))
			{
				actor->control.perch_attach_time = NONE;
			}
		}
	}

	return result;
}

static real climbing_finish_distance(long unit_index)
{
	real result = 0.92f;
	real_matrix4x3 matrix;

	if (unit_animation_build_root_matrix_by_seat_and_state(unit_index, _string_id_climb, _string_id_detach, false, FLAG(_allow_weapon_change_bit) | FLAG(_allow_default_state_bit), &matrix))
	{
		result = -matrix.position.z;
	}
	return result;
}

bool actor_test_movement_type(long actor_index, long movement_type)
{
	bool result = false;
	actor_datum *actor = actor_get(actor_index);

	if (actor->meta.unit_index != NONE)
	{
		result = unit_animation_test_seat_and_state(actor->meta.unit_index, (string_id)movement_type, _string_id_idle);
	}
	return result;
}

long actor_get_movement_type(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	long result = _string_id_patrol;

	if (actor->orders.move.override_movement_type != NONE)
	{
		result = actor->orders.move.override_movement_type;
	}
	else
	{
		result = _string_id_combat;
		if (actor->orders.move.flaming)
		{
			result = _string_id_flaming;
		}
		else if (actor->orders.move.panicked)
		{
			result = _string_id_flee;
		}
		else if (actor->state.berserk && (actor->output.movement_type == _string_id_berserk || actor_test_movement_type(actor_index, _string_id_berserk)))
		{
			result = _string_id_berserk;
		}
		else
		{
			switch (actor->state.mode)
			{
			case _actor_mode_asleep:
				result = _string_id_asleep;
				break;
			case _actor_mode_alert:
				result = _string_id_patrol;
				break;
			case _actor_mode_combat:
				result = _string_id_combat;
				break;
			case _actor_mode_retreat:
				result = _string_id_flee;
				break;
			}
		}
	}

	if (result == _string_id_flee && !actor->control.moving && actor->meta.team_index != _campaign_team_player && game_team_is_enemy(actor->meta.team_index, _campaign_team_player))
	{
		result = _string_id_combat;
	}

	return result;
}

void actor_move_calculate_ground_movement(
	long actor_index,
	real_vector3d const *desired_movement_vector,
	real_vector3d *desired_facing_vector,
	short *desired_facing_direction,
	real_vector3d *desired_throttle,
	bool *movement_thwarted,
	bool *at_destination,
	short iteration_index)
{
	actor_datum *actor = actor_get(actor_index);
	character_movement_properties *movement_properties = character_definition_movement_properties_get(actor->meta.character_definition_index);
	real maximum_throttle = 1.0f;
	real minimum_facing_dot = 0.8660254f;
	short facing_direction = NONE;
	short override_facing = actor->orders.move.override_movement_facing;
	bool last_step = false;
	bool movement_handled = false;
	path_step *step = NULL;
	real_vector3d facing_vector;
	real_vector3d throttle;
	real_vector3d movement_vector;
	real_vector3d horizontal_facing_vector;
	real distance;
	real movement_tolerance;

	profile_enter(ai_moving_ground_section);
	match_vassert(THIS_FILE, 2112, (unit_get(actor->meta.unit_index))->object.object_identifier.get_type() == _object_type_biped, "Attempting to run biped moving code on a non-biped.");
	match_assert(THIS_FILE, 2113, actor->input.vehicle_driver_type == _actor_vehicle_driver_none);
	match_assert(THIS_FILE, 2114, actor->meta.unit_index != NONE);

	facing_direction = actor->control.moving_facing_direction;
	facing_vector = actor->input.facing_vector;
	throttle = *global_zero_vector3d;
	movement_vector = *desired_movement_vector;
	movement_vector.k = 0.0f;
	distance = normalize3d(&movement_vector);
	if (distance == 0.0f)
	{
		movement_vector = actor->input.facing_vector;
	}

	horizontal_facing_vector = actor->input.facing_vector;
	horizontal_facing_vector.k = 0.0f;
	if (normalize3d(&horizontal_facing_vector) == 0.0f)
	{
		horizontal_facing_vector = *global_forward3d;
	}

	if (movement_properties != NULL)
	{
		movement_tolerance = MAX(movement_properties->destination_radius, 0.05f);
	}
	else
	{
		movement_tolerance = 0.2f;
	}

	if (actor_path_executing(actor_index))
	{
		step = &actor->control.path.path.steps[actor->control.path.path.step_index];
		last_step = (actor->control.path.path.step_index == actor->control.path.path.step_count - 1);
		if (step->type != _hint_type_climb)
		{
			*at_destination = (distance < movement_tolerance);
		}
	}
	else
	{
		*at_destination = false;
	}

	if (actor->state.berserk && !actor->state.played_berserk_animation && !unit_is_busy(actor->meta.unit_index) && !actor->input.in_midair && !actor->state.flying)
	{
		if (unit_action_get_current_posture(actor->meta.unit_index) == _unit_posture_none)
		{
			if (unit_action_submit(actor->meta.unit_index, _unit_action_berserk))
			{
				unit_scream(actor->meta.unit_index, _vocalization_roar_berserk, NONE, NULL);
			}
			actor->state.played_berserk_animation = true;
		}
	}

	if (!*at_destination && movement_properties != NULL && !unit_is_busy(actor->meta.unit_index) && actor_path_executing(actor_index))
	{
		bool transition_handled = false;
		c_enum<e_unit_posture, short, _unit_posture_none, k_unit_posture_count> posture = unit_action_get_current_posture(actor->meta.unit_index);
		if (posture == _unit_posture_wall_lean || posture == _unit_posture_wall_lean_open)
		{
			unit_action_submit(actor->meta.unit_index, _unit_action_posture_exit);
			transition_handled = true;
		}

		if (!transition_handled)
		{
			if ((actor->control.path.destination_orders.destination_type == _destination_perch ||
				actor->control.path.destination_orders.destination_type == _destination_airborne_firing_position ||
				actor->control.path.destination_orders.destination_type == _destination_raw_airborne_location) &&
				!actor->state.flying && TEST_BIT(movement_properties->flags, _character_movement_has_flying_mode_bit))
			{
				if (posture == _unit_posture_perch)
				{
					unit_action_submit(actor->meta.unit_index, _unit_action_flight_posture_exit);
				}
				else if (!actor->input.in_midair)
				{
					unit_action_submit(actor->meta.unit_index, _unit_action_takeoff);
				}
				actor->control.moving = false;
				transition_handled = true;
			}
		}

		if (!transition_handled)
		{
			if (step->type == _hint_type_climb)
			{
				long hint_index = step->hint_index;
				if (hint_index != NONE && !actor->input.in_midair)
				{
					if (posture == _unit_posture_perch)
					{
						real_point3d origin;
						real_vector3d forward;
						unit_action_request request;

						object_get_origin(actor->meta.unit_index, &origin);
						object_get_orientation(actor->meta.unit_index, &forward, NULL);
						request.type = _unit_action_climb_attach;
						request.climb_attach.position = origin;
						request.climb_attach.alignment = *(real_vector2d const *)&forward;
						request.climb_attach.immediate = true;
						unit_action_submit(actor->meta.unit_index, &request);
					}
					else if (posture == _unit_posture_none)
					{
						pathfinding_hint_data *hint = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2247, global_pathfinding_data_get())->hints, hint_index, pathfinding_hint_data);
						if (hint->climb.mode == _climb_hint_mode_out)
						{
							*at_destination = true;
						}
						else
						{
							pathfinding_data *pf_data = global_pathfinding_data_get();
							pathfinding_hint_data *climb_hint = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2257, pf_data)->hints, step->hint_index, pathfinding_hint_data);
							real_point3d *climb_point = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2258, pf_data)->sector_vertices, climb_hint->climb.point_index, real_point3d);
							real_vector3d *climb_normal = (real_vector3d *)TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2259, pf_data)->sector_vertices, climb_hint->climb.normal_index, real_point3d);
							unit_action_request request;

							request.type = _unit_action_climb_attach;
							request.climb_attach.position = *climb_point;
							request.climb_attach.alignment = *(real_vector2d const *)climb_normal;
							request.climb_attach.immediate = false;
							unit_action_submit(actor->meta.unit_index, &request);
						}
					}
					else
					{
						unit_action_submit(actor->meta.unit_index, _unit_action_posture_exit);
					}
				}
				actor->control.moving = false;
			}
			else if (step->type == NONE && posture == _unit_posture_perch)
			{
				character_general_properties *general_properties = character_definition_general_properties_get(actor->meta.character_definition_index);
				if (TEST_BIT(movement_properties->flags, _character_movement_has_flying_mode_bit) || (general_properties != NULL && TEST_BIT(general_properties->flags, _character_general_flying_bit)))
				{
					unit_action_submit(actor->meta.unit_index, _unit_action_flight_posture_exit);
				}
				else
				{
					unit_action_submit(actor->meta.unit_index, _unit_action_posture_exit);
				}
			}
		}
	}

	{
		long desired_movement_type = actor_get_movement_type(actor_index);
		if (desired_movement_type == _string_id_flee && actor->input.root_vehicle_index == NONE)
		{
			string_id mode_name;
			string_id state_name;
			if (unit_animation_get_seat_and_state(actor->meta.unit_index, &mode_name, &state_name) && mode_name != _string_id_flee)
			{
				bool successful = unit_animation_test_weapon(actor->meta.unit_index, _string_id_flee, _string_id_current, _string_id_current);
				if (!successful)
				{
					long weapon_index = unit_get_current_primary_weapon(actor->meta.unit_index);
					if (weapon_index != NONE)
					{
						character_retreat_properties *retreat_properties = character_definition_retreat_multi_properties_get(actor_index);
						if (retreat_properties != NULL && retreat_properties->backup_weapon_reference.index != NONE)
						{
							object_datum *weapon = (object_datum *)object_get_and_verify_type(weapon_index, _object_mask_weapon);
							if (weapon->definition_index != retreat_properties->backup_weapon_reference.index)
							{
								object_placement_data placement_data;
								long new_weapon_index;
								object_placement_data_new(&placement_data, retreat_properties->backup_weapon_reference.index, actor->meta.unit_index, NULL);
								new_weapon_index = object_new(&placement_data);
								if (new_weapon_index != NONE)
								{
									successful = unit_add_weapon_to_inventory(actor->meta.unit_index, new_weapon_index, _unit_add_weapon_swap_for_primary_weapon);
								}
							}
						}
					}
					if (!successful)
					{
						desired_movement_type = _string_id_combat;
					}
				}
			}
		}
		if (desired_movement_type != NONE)
		{
			actor->output.movement_type = desired_movement_type;
		}
	}

	if (actor->input.passenger)
	{
		actor->control.moving = false;
		actor->control.moving_facing_direction = _actor_facing_forward;
		actor->control.free_facing_vector = (actor->meta.type == _actor_mounted_weapon || actor->input.gunning_unit_index != NONE);
	}
	else if (actor_move_animation_busy(actor_index))
	{
		actor->control.moving = false;
		actor->control.free_facing_vector = false;
	}
	else if (actor->control.pending_impulse != 0)
	{
		bool should_submit = true;
		bool should_cancel = false;

		actor->control.free_facing_vector = true;
		actor->control.moving = false;
		actor->control.suppress_shooting_ticks = (short)game_seconds_to_ticks_round(2.0f);

		if (actor->control.pending_impulse_turn)
		{
			if (actor->control.glance_timer > 0 && actor->control.glance_priority >= _glance_priority_aim)
			{
				real_vector3d glance_vector;
				if (actor_look_decode_direction(actor_index, &actor->control.glance_direction, false, &glance_vector, NULL, NULL))
				{
					glance_vector.k = 0.0f;
					if (normalize3d(&glance_vector) > 0.0f)
					{
						should_submit = dot_product3d(&actor->input.facing_vector, &glance_vector) > 0.98f;
					}
					else
					{
						should_cancel = true;
					}
				}
				else
				{
					should_cancel = true;
				}
			}
			else
			{
				should_cancel = true;
			}
		}

		if (should_cancel)
		{
			actor->control.pending_impulse = 0;
			actor->control.pending_impulse_turn = false;
		}
		else if (should_submit)
		{
			actor_impulse_submit(actor_index, actor->control.pending_impulse, NULL);
			actor->control.pending_impulse = 0;
			actor->control.pending_impulse_turn = false;
		}
		else if (actor->control.pending_impulse_turn)
		{
			actor->orders.move.move_face_exactly = true;
		}
	}
	else if (unit_action_get_current_posture(actor->meta.unit_index) != _unit_posture_none)
	{
		actor->control.moving = false;
		actor->control.free_facing_vector = false;
	}
	else if (actor->output.movement_type == _string_id_asleep)
	{
		actor->control.moving = false;
		actor->control.free_facing_vector = false;
	}
	else if (actor->input.in_midair && !actor->state.flying)
	{
		actor->control.moving = false;
		actor->control.free_facing_vector = true;
	}
	else if (actor->emotions.moving_into_player_line_of_fire_timer > 0)
	{
		actor->control.moving = false;
	}
	else if (actor->output.movement_type != _string_id_combat || (movement_properties != NULL && TEST_BIT(movement_properties->flags, _character_movement_disallow_sidestep_bit)))
	{
		actor->control.moving_forced_by_aiming = false;
	}

	if (actor->emotions.crouch_timer > 0)
	{
		actor->orders.move.stationary_crouch = true;
		actor->orders.move.moving_crouch = true;
	}

	if (actor->orders.move.move_face_exactly)
	{
		actor->control.face_exactly = true;
	}

	if (actor->control.moving && !actor->control.movement_complete)
	{
		if (actor->orders.move.zig_zag && distance > 0.8f)
		{
			character_retreat_properties *retreat_properties = character_definition_retreat_multi_properties_get(actor_index);
			if (retreat_properties != NULL && retreat_properties->zig_zag_period > 0.0f && retreat_properties->zig_zag_angle > 0.0f)
			{
				actor_find_pathfinding_location(actor_index);
				if (actor->input.pathfinding_sector_index != NONE)
				{
					real angle = retreat_properties->zig_zag_angle;
					real_vector3d perturbed_vector = movement_vector;
					short zig_zag_period = (short)game_seconds_to_ticks_round(retreat_properties->zig_zag_period);
					short ratio;
					real_vector3d local_direction;
					path_collision_result collision_result;

					if (distance < 1.6f)
					{
						angle *= (distance - 0.8f) / 0.8f;
					}
					ratio = (short)((actor->control.zig_zag_ticks * 2) / zig_zag_period);
					if (ratio == 1)
					{
						angle = -angle;
					}
					else if (ratio > 1)
					{
						actor->control.zig_zag_ticks = 0;
					}

					rotate_vector_about_axis(&perturbed_vector, global_up3d, sine(angle), cosine(angle));
					ai_reference_frame_inverse_transform_vector(actor->input.pathfinding_point.reference_frame, &perturbed_vector, &local_direction);
					pathfinding_test_ray2d(global_pathfinding_data_get(), &actor->input.pathfinding_point.point, actor->input.pathfinding_sector_index, NONE, &local_direction, 0.5f, &collision_result);
					if (collision_result.collision)
					{
						actor->control.zig_zag_ticks = 0;
					}
					else
					{
						movement_vector = perturbed_vector;
						actor->control.zig_zag_ticks++;
						minimum_facing_dot = -0.2f;
					}
				}
				else
				{
					actor->control.zig_zag_ticks = 0;
				}
			}
			else
			{
				actor->control.zig_zag_ticks = 0;
			}
		}
		else
		{
			actor->control.zig_zag_ticks = 0;
		}

		if (override_facing >= _actor_facing_forward && override_facing <= _actor_facing_right)
		{
			facing_direction = override_facing;
			switch (facing_direction)
			{
			case _actor_facing_forward:
				set_real_vector3d(&facing_vector, movement_vector.i, movement_vector.j, movement_vector.k);
				break;
			case _actor_facing_backward:
				set_real_vector3d(&facing_vector, -movement_vector.i, -movement_vector.j, movement_vector.k);
				break;
			case _actor_facing_left:
				set_real_vector3d(&facing_vector, -movement_vector.j, movement_vector.i, movement_vector.k);
				break;
			case _actor_facing_right:
				set_real_vector3d(&facing_vector, movement_vector.j, -movement_vector.i, movement_vector.k);
				break;
			default:
				match_unreachable(THIS_FILE, 2579);
				break;
			}
		}
		else
		{
			if (distance > 0.8f)
			{
				minimum_facing_dot = MIN(minimum_facing_dot, 0.0f);
			}
			if (actor->control.moving_forced_by_aiming)
			{
				biped_move_calculate_controlled_by_aiming(desired_movement_vector, &actor->control.moving_forced_aim_direction, &actor->input.facing_vector, actor->control.moving_facing_direction, false, &facing_vector, &facing_direction);
			}
			else
			{
				facing_vector = movement_vector;
				facing_direction = _actor_facing_forward;
			}
		}

		match_assert_valid_real_normal3d(THIS_FILE, 2605, &facing_vector);
		{
			real facing_projection = dot_product3d(&facing_vector, &actor->input.facing_vector);
			bool begin_movement = false;
			if (actor->control.exact_movement)
			{
				minimum_facing_dot = MAX(minimum_facing_dot, 0.99f);
			}
			begin_movement = facing_projection > minimum_facing_dot;

			if (begin_movement && object_pathfinding_immediate(actor->meta.unit_index))
			{
				actor_find_pathfinding_location(actor_index);
				if (actor->input.pathfinding_sector_index != NONE)
				{
					real_vector3d current_movement_vector;
					switch (facing_direction)
					{
					case _actor_facing_forward:
						set_real_vector3d(&current_movement_vector, actor->input.facing_vector.i, actor->input.facing_vector.j, actor->input.facing_vector.k);
						break;
					case _actor_facing_backward:
						set_real_vector3d(&current_movement_vector, -actor->input.facing_vector.i, -actor->input.facing_vector.j, actor->input.facing_vector.k);
						break;
					case _actor_facing_left:
						set_real_vector3d(&current_movement_vector, actor->input.facing_vector.j, -actor->input.facing_vector.i, actor->input.facing_vector.k);
						break;
					case _actor_facing_right:
						set_real_vector3d(&current_movement_vector, -actor->input.facing_vector.j, actor->input.facing_vector.i, actor->input.facing_vector.k);
						break;
					default:
						match_vassert(THIS_FILE, 2638, false, "AI ERROR: can't have free throttle vector for ground-based actors");
						break;
					}

					if (normalize2d((real_vector2d *)&current_movement_vector) > 0.0f)
					{
						real_vector3d local_perturbed_vector;
						path_collision_result result;
						ai_reference_frame_inverse_transform_vector(actor->input.pathfinding_point.reference_frame, &current_movement_vector, &local_perturbed_vector);
						current_movement_vector.k = 0.0f;
						if (pathfinding_test_ray2d(global_pathfinding_data_get(), &actor->input.pathfinding_point.point, actor->input.pathfinding_sector_index, NONE, &local_perturbed_vector, 0.4f, &result))
						{
							minimum_facing_dot = MAX(minimum_facing_dot, 0.95f);
							begin_movement = facing_projection > minimum_facing_dot;
						}
						if (result.step_collision && result.step_t < movement_properties->pathfinding_radius * 1.5f && result.step_t > 0.0f)
						{
							actor->orders.move.jump = true;
							actor->orders.move.jump_targeted = false;
							actor->orders.move.jump_targeted = true;
							actor->orders.move.jump_alignment_vector = *(real_vector2d const *)&current_movement_vector;
							actor->orders.move.jump_target_horizontal_vel = 0.75f;
							actor->orders.move.jump_target_vertical_vel = 0.75f;
						}
					}
				}
			}

			{
				real current_stopping;
				real maximum_stopping;
				actor_get_stopping_distances(actor_index, &current_stopping, &maximum_stopping);
				if (!actor->control.path.destination_orders.keep_moving && distance < current_stopping)
				{
					if (maximum_stopping + 0.05f < distance && current_stopping > maximum_stopping)
					{
						real stopping_throttle = (distance - maximum_stopping) / (current_stopping - maximum_stopping);
						maximum_throttle = MIN(maximum_throttle, stopping_throttle);
					}
					else
					{
						maximum_throttle = 0.0f;
					}
					match_assert(THIS_FILE, 2712, (maximum_throttle >= 0.0f) && (maximum_throttle <= 1.0f));
				}
			}

			if (begin_movement)
			{
				switch (facing_direction)
				{
				case _actor_facing_forward:
					throttle.i = 1.0f;
					break;
				case _actor_facing_backward:
					throttle.i = -1.0f;
					break;
				case _actor_facing_left:
					throttle.j = -1.0f;
					break;
				case _actor_facing_right:
					throttle.j = 1.0f;
					break;
				default:
					match_halt(THIS_FILE, 2725);
				}

				if (actor->orders.move.walk)
				{
					maximum_throttle = 0.5f;
				}
				if (movement_properties != NULL && movement_properties->throttle_scale > 0.0f)
				{
					maximum_throttle = MIN(maximum_throttle, movement_properties->throttle_scale);
				}
				scale_vector3d(&throttle, maximum_throttle, &throttle);
				actor->control.exact_movement = false;
				*movement_thwarted = false;
			}
			else
			{
				actor->control.exact_movement = true;
				actor->control.face_exactly = true;
				*movement_thwarted = true;
			}
		}
	}
	else
	{
		actor->control.exact_movement = false;
	}

	*desired_facing_direction = facing_direction;
	*desired_facing_vector = facing_vector;
	*desired_throttle = throttle;

	movement_handled = handle_jump_perch_attach(actor_index, desired_facing_vector, desired_facing_direction);

	if (actor_path_executing(actor_index) && !unit_is_busy(actor->meta.unit_index) && !movement_handled && step->type != NONE)
	{
		pathfinding_data *pf_data = global_pathfinding_data_get();
		pathfinding_hint_data *hint = NULL;
		movement_handled = true;

		if (step->hint_index != NONE && pf_data != NULL)
		{
			hint = TAG_BLOCK_GET_ELEMENT(&pf_data->hints, step->hint_index, pathfinding_hint_data);
		}

		switch (step->type)
		{
		case _hint_type_jump:
		case _hint_type_wall_jump:
			{
				bool jumped = false;
				actor_find_pathfinding_location(actor_index);
				*desired_facing_vector = movement_vector;
				*desired_facing_direction = _actor_facing_forward;
				*desired_throttle = *global_zero_vector3d;
				actor->control.face_exactly = true;
				actor->control.free_facing_vector = false;
				if (actor->input.pathfinding_sector_index == step->sector_index)
				{
					*at_destination = true;
				}
				else
				{
					bool try_to_jump = false;
					if (actor->control.moving)
					{
						try_to_jump = (dot_product2d((real_vector2d *)&actor->input.facing_vector, (real_vector2d *)&movement_vector) > 0.95);
					}
					else if (unit_action_get_current_posture(actor->meta.unit_index) == _unit_posture_perch)
					{
						try_to_jump = true;
					}

					if (try_to_jump && hint != NULL && hint->type == _hint_type_jump && TEST_BIT(hint->jump.control_flags, _jump_control_magic_lift_bit))
					{
						try_to_jump = false;
					}

					if (try_to_jump)
					{
						bool forced_jump = false;
						real_point3d target_point;
						real_point3d jump_target;

						ai_point_get_position(&step->point, &target_point);
						jump_target = target_point;
						forced_jump = hint != NULL && hint->jump.reference_frame0 != hint->jump.reference_frame1;

						if (step->type == _hint_type_wall_jump)
						{
							if (ai_hint_find_pill_entry_point(actor_index, _string_id_perch_wall_center, _string_id_enter, _string_id_combat, _string_id_airborne, &target_point, global_forward3d, &jump_target, NULL, NULL, NULL))
							{
								jump_target.x = target_point.x;
								jump_target.y = target_point.y;
							}
							else
							{
								jump_target = target_point;
							}
						}

						jumped = actor_moving_jump(actor_index, hint != NULL ? &hint->jump.flags : NULL, &jump_target, !forced_jump);
						if (jumped)
						{
							*desired_throttle = *global_forward3d;
						}
						else if (forced_jump)
						{
							*desired_throttle = *global_zero_vector3d;
							actor->control.moving = false;
						}
						else
						{
							actor->orders.move.jump = true;
							actor->orders.move.jump_targeted = true;
							actor->orders.move.jump_alignment_vector = *(real_vector2d const *)&movement_vector;
							actor->orders.move.jump_target_horizontal_vel = 1.5f;
							actor->orders.move.jump_target_vertical_vel = 1.5f;
							jumped = true;
						}
					}
					else
					{
						actor->control.moving = false;
					}
				}

				if (jumped && step->type == _hint_type_wall_jump && !actor->input.in_midair)
				{
					sector *jump_sector = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2900, pf_data)->sectors, step->sector_index, sector);
					collision_result collision;
					real_point3d step_position;
					real_vector3d sector_normal;

					ai_point_get_position(&step->point, &step_position);
					get_sector_normal(jump_sector, &sector_normal);
					if (sector_index_from_point(pf_data, &step_position, &sector_normal, NULL, collision) != NONE)
					{
						real_vector3d local_normal;
						if (!ai_reference_frame_inverse_transform_vector(step->point.reference_frame, &collision.plane.n, &local_normal))
						{
							local_normal = collision.plane.n;
						}
						actor->control.perch_attach_time = game_time_get() + game_seconds_integer_to_ticks(4);
						actor->control.perch_attach_point = step->point;
						actor->control.perch_attach_normal = local_normal;
					}
				}
			}
			break;
		case _hint_type_hoist:
			if (actor->control.moving)
			{
				actor_find_pathfinding_location(actor_index);
				*desired_facing_vector = movement_vector;
				*desired_facing_direction = _actor_facing_forward;
				*desired_throttle = *global_zero_vector3d;
				actor->control.face_exactly = true;
				actor->control.free_facing_vector = false;
				*at_destination = false;
				match_assert(THIS_FILE, 2936, hint != NULL);

				if (dot_product2d((real_vector2d *)&actor->input.facing_vector, (real_vector2d *)&movement_vector) > 0.95)
				{
					special_movement movement;
					real_point3d *hoist_point;
					actor_special_movement_new(actor_index, &movement);
					hoist_point = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2942, pf_data)->sector_vertices, hint->hoist.point_index1, real_point3d);
					if (ai_hint_hoist_range_valid(&actor->input.position.body_position, hoist_point, &movement))
					{
						unit_action_request request;

						request.type = _unit_action_hoist;
						request.hoist.point = *hoist_point;
						scale_vector3d(TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2950, pf_data)->sector_vertices, hint->hoist.normal_index, real_vector3d), -1.0f, &request.hoist.alignment);
						if (unit_action_submit(actor->meta.unit_index, &request))
						{
							*at_destination = true;
						}
					}
					else if (actor_moving_jump(actor_index, NULL, hoist_point, true))
					{
						*at_destination = true;
					}
				}
				else
				{
					actor->control.moving = false;
				}
			}
			break;
		}
	}

	if (movement_properties != NULL && actor->control.path.path.ignorable_object_index != NONE)
	{
		path_result *path = &actor->control.path.path;

		if ((movement_properties->movement_hint_flags & (FLAG(_movement_hint_vault_step_bit) | FLAG(_movement_hint_vault_crouch_bit) | FLAG(_movement_hint_hoist_crouch_bit) | FLAG(_movement_hint_hoist_stand_bit))) &&
			path->ignorable_object_index != NONE && !unit_is_busy(actor->meta.unit_index) && actor->control.moving)
		{
			if (path->ignorable_object_type == _obstacle_vaultable_bit)
			{
				movement_handled = actor_moving_handle_object_hint(actor_index, _hint_type_vault, true, desired_facing_vector, desired_facing_direction, desired_throttle);
			}
			else if (path->ignorable_object_type == _obstacle_hoistable_bit)
			{
				movement_handled = actor_moving_handle_object_hint(actor_index, _hint_type_hoist, false, desired_facing_vector, desired_facing_direction, desired_throttle);
			}
		}

		if (!movement_handled && path->ignorable_object_type == _obstacle_leapable_bit && !unit_is_busy(actor->meta.unit_index) && actor->control.moving)
		{
			object_datum const *object = (object_datum const *)object_get_and_verify_type(path->ignorable_object_index, _object_mask_all);
			real radius;
			real distance;
			real_vector3d actor_to_object;

			vector_from_points3d(&actor->input.position.body_position, &object->object.bounding_sphere_center, &actor_to_object);
			radius = 2.0f * movement_properties->pathfinding_radius + object->object.bounding_sphere_radius;
			distance = normalize3d(&actor_to_object);
			if (distance > 0.0f && distance < radius)
			{
				real forward_distance = dot_product3d(&actor_to_object, &movement_vector) * distance;
				if (forward_distance > 0.0f)
				{
					if (dot_product3d(&actor->input.facing_vector, &movement_vector) > 0.99f)
					{
						short jump_height = _jump_height_step_bit;
						object_definition const *object_definition = (::object_definition const *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
						char flags;
						real_point3d target_point;

						if (object_definition->object.ai_properties.count > 0)
						{
							object_ai_properties *ai_properties = TAG_BLOCK_GET_ELEMENT(&object_definition->object.ai_properties, 0, object_ai_properties);
							if (ai_properties->leap_jump_speed > 0)
							{
								short object_height = MIN(ai_properties->leap_jump_speed, _character_jump_tower) - 1;
								if (object_height > jump_height)
								{
									jump_height = object_height;
								}
							}
						}
						flags = (char)FLAG(jump_height);
						point_from_line3d(&actor->input.position.body_position, &movement_vector, 2.0f * forward_distance, &target_point);
						if (actor_moving_jump(actor_index, &flags, &target_point, true))
						{
							ignored_obstacle_register(actor_index, actor->control.path.path.ignorable_object_index, _hint_type_jump);
							actor->control.path.path.ignorable_object_index = NONE;
							actor->control.path.path.ignorable_object_type = NONE;
						}
					}
					else
					{
						*desired_facing_vector = movement_vector;
						*desired_facing_direction = _actor_facing_forward;
						*desired_throttle = *global_zero_vector3d;
						actor->control.face_exactly = true;
						actor->control.free_facing_vector = false;
						actor->control.moving = false;
					}
					movement_handled = true;
				}
			}
		}

		if (!movement_handled && (movement_properties->movement_hint_flags & (FLAG(_movement_hint_mount_step_bit) | FLAG(_movement_hint_mount_crouch_bit) | FLAG(_movement_hint_mount_stand_bit))) && path->ignorable_object_type == _obstacle_mountable_bit && !unit_is_busy(actor->meta.unit_index) && actor->control.moving)
		{
			object_marker mount_marker;
			real_point3d mount_point;
			if (ai_hint_find_mount_marker(actor_index, path->ignorable_object_index, movement_properties->pathfinding_radius, &mount_marker, &mount_point))
			{
				real_vector3d actor_to_mount_point;
				real distance;
				vector_from_points3d(&actor->input.position.body_position, &mount_point, &actor_to_mount_point);
				distance = magnitude3d(&actor_to_mount_point);
				if (distance > 0.0f)
				{
					object_datum const *object = (object_datum const *)object_get_and_verify_type(path->ignorable_object_index, _object_mask_all);
					real radius = 2.0f * movement_properties->pathfinding_radius + object->object.bounding_sphere_radius;
					if (distance < radius && actor_moving_jump(actor_index, NULL, &mount_point, true))
					{
						ignored_obstacle_register(actor_index, actor->control.path.path.ignorable_object_index, _hint_type_mount);
						actor->control.path.path.ignorable_object_index = NONE;
						actor->control.path.path.ignorable_object_type = NONE;
						movement_handled = true;
					}
				}
			}
		}
	}

	if (actor->control.moving && last_step && actor->control.path.path.ignorable_object_index == NONE && !actor->orders.move.jump &&
		movement_properties != NULL && TEST_BIT(movement_properties->flags, _character_movement_path_segment_hop_bit) && actor->state.combat_status >= _actor_combat_status_active && distance > 2.0f)
	{
		if (game_time_get() - actor->control.last_hop_time > game_seconds_integer_to_ticks(3))
		{
			real_point3d target_point;
			point_from_line3d(&actor->input.position.body_position, desired_movement_vector, 1.0f, &target_point);
			actor_moving_jump(actor_index, NULL, &target_point, false);
			actor->control.last_hop_time = game_time_get();
		}
	}

	if (actor->input.in_midair || actor->input.root_vehicle_index != NONE)
	{
		actor->control.jumping_targeted = false;
	}
	else if (actor->orders.move.jump && !actor_move_animation_busy(actor_index))
	{
		bool leap = false;
		if (actor->orders.move.jump_leap)
		{
			unit_action_request request;

			csmemset(&request, 0, sizeof(request));
			request.type = _unit_action_leap;
			request.leap.align_facing = true;
			if (actor->orders.move.jump_targeted)
			{
				request.leap.alignment_vector = actor->orders.move.jump_alignment_vector;
			}
			else
			{
				request.leap.alignment_vector = *(real_vector2d const *)&actor->input.facing_vector;
				if (normalize2d(&request.leap.alignment_vector) == 0.0f)
				{
					request.leap.alignment_vector = *global_forward2d;
				}
			}
			leap = unit_action_submit(actor->meta.unit_index, &request);
		}

		if (leap)
		{
			actor_say(_dialogue_leap, actor_index, NONE, NONE, NULL);
		}
		else
		{
			actor_unit_control_jump(actor_index);
		}

		if (actor->orders.move.jump_targeted)
		{
			actor->control.jumping_targeted = true;
			actor->control.jump_alignment_vector = actor->orders.move.jump_alignment_vector;
			actor->control.jump_target_horizontal_vel = actor->orders.move.jump_target_horizontal_vel;
			actor->control.jump_target_vertical_vel = actor->orders.move.jump_target_vertical_vel;
		}
	}

	profile_exit(ai_moving_ground_section);
}

static bool actor_moving_handle_object_hint(
	long actor_index,
	short hint_type,
	bool allow_jump,
	real_vector3d *desired_facing_vector,
	short *desired_facing_direction,
	real_vector3d *desired_throttle)
{
	actor_datum *actor = actor_get(actor_index);
	real_matrix4x3 root_animation_matrix;
	real_point3d hint_point;
	bool handled = false;
	path_result *path = &actor->control.path.path;
	long object_index = path->ignorable_object_index;
	character_movement_properties *movement_properties = character_definition_movement_properties_get(actor->meta.character_definition_index);
	bool found_marker = false;
	real required_facing_dot = 0.5f;
	bool allow_jump_backup = false;
#ifdef DEBUG
	actor_debug_info *actor_debug = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];
#endif
	object_marker hint_marker;
	real distance_to_marker;
	real_vector3d to_marker;

	switch (hint_type)
	{
	case _hint_type_vault:
		if (unit_animation_build_root_matrix_by_seat_and_state(actor->meta.unit_index, _string_id_vault, _string_id_enter, false, FLAG(_allow_weapon_change_bit) | FLAG(_allow_default_state_bit), &root_animation_matrix) &&
			ai_hint_find_vault_marker(actor_index, object_index, movement_properties->pathfinding_radius, &hint_marker, &hint_point))
		{
			found_marker = true;
			required_facing_dot = k_vault_dot_threshold;
		}
		break;
	case _hint_type_hoist:
		if (unit_animation_build_root_matrix_by_seat_and_state(actor->meta.unit_index, _string_id_hoist, _string_id_enter, false, FLAG(_allow_weapon_change_bit) | FLAG(_allow_default_state_bit), &root_animation_matrix) &&
			ai_hint_find_hoist_marker(actor_index, object_index, movement_properties->pathfinding_radius, &hint_marker, &hint_point))
		{
			found_marker = true;
			required_facing_dot = k_hoist_dot_threshold;
		}
		break;
	}

	if (found_marker)
	{
		real obstacle_distance = -1.3f * root_animation_matrix.position.x;

		vector_from_points3d(&actor->input.position.body_position, &hint_point, &to_marker);
		to_marker.k = 0.0f;
		distance_to_marker = normalize3d(&to_marker);

		ACTOR_DEBUG_SET(actor_debug, dynamic_hint_valid, true);
		ACTOR_DEBUG_SET(actor_debug, dynamic_hint_marker_point, hint_point);
		ACTOR_DEBUG_SET(actor_debug, dynamic_hint_marker_alignment, to_marker);
		ACTOR_DEBUG_SET(actor_debug, dynamic_hint_radius, obstacle_distance);
		ACTOR_DEBUG_SET(actor_debug, dynamic_hint_type, hint_type);
		ACTOR_DEBUG_SET(actor_debug, dynamic_hint_object_index, object_index);

		if (distance_to_marker > 0.0f && distance_to_marker < obstacle_distance && dot_product3d(&to_marker, &actor->input.facing_vector) > 0.0f)
		{
			if (fabs(dot_product3d(&to_marker, &hint_marker.matrix.left)) < required_facing_dot)
			{
				allow_jump_backup = true;
			}
			else
			{
				if (dot_product3d(&actor->input.facing_vector, &to_marker) > 0.99f)
				{
					bool success = false;
					special_movement movement;
					unit_action_request request;

					ignored_obstacle_register(actor_index, object_index, hint_type);
					actor_special_movement_new(actor_index, &movement);

					switch (hint_type)
					{
					case _hint_type_vault:
						if (ai_hint_vault_range_valid(&actor->input.position.body_position, &hint_point, &movement))
						{
							request.type = _unit_action_vault;
							request.vault.alignment = to_marker;
							request.vault.point = hint_point;
							success = true;
						}
						break;
					case _hint_type_hoist:
						if (ai_hint_hoist_range_valid(&actor->input.position.body_position, &hint_point, &movement))
						{
							request.type = _unit_action_hoist;
							request.hoist.alignment = to_marker;
							request.hoist.point = hint_point;
							success = true;
						}
						break;
					}

					if (success)
					{
						success = unit_action_submit(actor->meta.unit_index, &request);
						if (success)
						{
							actor->control.path.path.ignorable_object_index = NONE;
							actor->control.path.path.ignorable_object_type = NONE;
						}
					}

					if (!success && allow_jump && actor_moving_jump(actor_index, NULL, &hint_point, true))
					{
						actor->control.path.path.ignorable_object_index = NONE;
						actor->control.path.path.ignorable_object_type = NONE;
					}

					if (!success)
					{
						allow_jump_backup = true;
					}
				}
				else
				{
					*desired_facing_vector = to_marker;
					*desired_facing_direction = _actor_facing_forward;
					*desired_throttle = *global_zero_vector3d;
					actor->control.face_exactly = true;
					actor->control.free_facing_vector = false;
					actor->control.moving = false;
				}
				handled = true;
			}
		}
	}
	else
	{
		allow_jump_backup = true;
	}

	if (allow_jump_backup)
	{
		*desired_throttle = *global_zero_vector3d;
		ignored_obstacle_register(actor_index, object_index, hint_type);
	}

	return handled;
}

static real actor_get_max_jump_speed(long actor_index, bool *infinite_jump)
{
	actor_datum *actor = actor_get(actor_index);
	unit_datum *unit = unit_get(actor->meta.unit_index);
	character_movement_properties *movement_properties = character_definition_movement_properties_get(actor->meta.character_definition_index);
	real max_jump_velocity = 1.5f;

	if (infinite_jump != NULL)
	{
		*infinite_jump = false;
	}

	if (movement_properties != NULL && movement_properties->jump_height > 0)
	{
		max_jump_velocity = ai_hint_get_jump_velocity(((movement_properties->jump_height < _character_jump_tower) ? movement_properties->jump_height : _character_jump_tower) - 1);
		if (infinite_jump != NULL)
		{
			*infinite_jump = (movement_properties->jump_height >= _character_jump_infinite);
		}
	}
	else if (unit->object.object_identifier.get_type() == _object_type_biped)
	{
		struct biped_definition *biped_definition = biped_definition_get(unit->definition_index);
		max_jump_velocity = match_assert_return(THIS_FILE, 3432, biped_definition)->biped.jump_velocity;
	}

	return max_jump_velocity;
}

bool actor_test_jump(long actor_index, real_point3d *departure_point, real_point3d *target_point)
{
	bool infinite_jump;
	real max_jump_velocity = actor_get_max_jump_speed(actor_index, &infinite_jump);
	bool result = false;

	if (infinite_jump)
	{
		result = true;
	}
	else
	{
		real_vector3d aim_vector;
		result = projectile_aim_ballistic(max_jump_velocity, 1.0f, departure_point, target_point, NULL, NULL, NULL, false, &aim_vector, NULL, NULL, NULL, NULL, NULL);
	}

	return result;
}

bool actor_test_jump(long actor_index, real_point3d *target_point)
{
	actor_datum *actor = actor_get(actor_index);
	return actor_test_jump(actor_index, &actor->input.position.body_position, target_point);
}

bool actor_moving_jump(
	long actor_index,
	char *jump_flags,
	real_point3d *target_point,
	bool force_any_velocity)
{
	actor_datum *actor = actor_get(actor_index);
	real_vector3d aim_vector;
	real vertical_vel;
	real horizontal_vel;
	real max_jump_velocity = 1.5f;
	real minimum_velocity = 0.0f;
	bool infinite_jump = false;
	bool success = false;
	bool down = false;

	max_jump_velocity = actor_get_max_jump_speed(actor_index, &infinite_jump);

	if (jump_flags != NULL)
	{
		character_movement_properties *movement_properties = character_definition_movement_properties_get(actor->meta.character_definition_index);
		if (movement_properties != NULL)
		{
			short max_jump_height = (movement_properties->jump_height < _character_jump_tower ? movement_properties->jump_height : _character_jump_tower) - 1;
			if (force_any_velocity)
			{
				short jump_abilities = (short)FLAG_RANGE(0, max_jump_height);
				if ((jump_abilities | *jump_flags) != 0)
				{
					success = true;
					down = TEST_BIT(*jump_flags, _jump_height_down_bit);
				}
			}
			else
			{
				for (short height_index = 0; height_index < k_jump_height_count; height_index++)
				{
					if (*jump_flags & FLAG(height_index))
					{
						max_jump_height = (height_index > max_jump_height) ? max_jump_height : height_index;
						max_jump_velocity = ai_hint_get_jump_velocity(max_jump_height);
						down = (height_index == _jump_height_down_bit);
						success = true;
						break;
					}
				}
			}
		}
	}
	else
	{
		success = true;
	}

	if (infinite_jump)
	{
		force_any_velocity = true;
	}

	if (success)
	{
		real chosen_velocity = max_jump_velocity;

		success = projectile_aim_ballistic(max_jump_velocity, 1.0f, &actor->input.position.body_position, target_point, &minimum_velocity, NULL, NULL, true, &aim_vector, NULL, NULL, NULL, &vertical_vel, &horizontal_vel);
		if (force_any_velocity || minimum_velocity < 1.25f * max_jump_velocity)
		{
			bool local_success;
			real local_velocity = minimum_velocity + 0.03f;
			real local_vertical_vel;
			real local_horizontal_vel;
			local_success = projectile_aim_ballistic(local_velocity, 1.0f, &actor->input.position.body_position, target_point, &minimum_velocity, NULL, NULL, true, &aim_vector, NULL, NULL, NULL, &local_vertical_vel, &local_horizontal_vel);
			if (local_success)
			{
				horizontal_vel = local_horizontal_vel;
				vertical_vel = local_vertical_vel;
				chosen_velocity = local_velocity;
				success = true;
			}
		}

		if (success)
		{
			if (unit_action_get_current_posture(actor->meta.unit_index) == _unit_posture_perch)
			{
				unit_action_request request;
				request.type = _unit_action_perch_jump;
				request.perch_jump.target_point = *target_point;
				success = unit_action_submit(actor->meta.unit_index, &request);
			}
			else if (down || chosen_velocity <= 1.2f * ai_hint_get_jump_velocity(_jump_height_down_bit))
			{
				// A short drop needs no jump impulse.
			}
			else
			{
				actor->orders.move.jump = true;
				actor->orders.move.jump_targeted = true;
				actor->orders.move.jump_target_horizontal_vel = horizontal_vel;
				actor->orders.move.jump_target_vertical_vel = MAX(vertical_vel, 1.2f);
				aim_vector.k = 0.0f;
				if (normalize2d((real_vector2d *)&aim_vector) > 0.0f)
				{
					actor->orders.move.jump_alignment_vector = *(real_vector2d *)&aim_vector;
				}
				else
				{
					aim_vector = actor->input.facing_vector;
					if (aim_vector.k != 0.0f)
					{
						aim_vector.k = 0.0f;
						if (normalize2d((real_vector2d *)&aim_vector) <= 0.0f)
						{
							aim_vector = *global_forward3d;
						}
					}
					actor->orders.move.jump_alignment_vector = *(real_vector2d *)&aim_vector;
				}
			}
		}
	}

	return success;
}

void actor_move_calculate_free(
	long actor_index,
	bool move_in_3d,
	real_vector3d const *movement_direction,
	real_vector3d const *facing_direction,
	real_vector3d *throttle)
{
	if (move_in_3d)
	{
		real_vector3d facing_left_direction;
		real_vector3d facing_up_direction;

		match_assert_valid_real_normal3d(THIS_FILE, 3667, movement_direction);
		match_assert_valid_real_normal3d(THIS_FILE, 3668, facing_direction);

		real_vector3d_build_axes_from_forward(facing_direction, &facing_left_direction, &facing_up_direction);
		throttle->i = dot_product3d(movement_direction, facing_direction);
		throttle->j = dot_product3d(movement_direction, &facing_left_direction);
		throttle->k = dot_product3d(movement_direction, &facing_up_direction);
		normalize3d(throttle);
	}
	else
	{
		real_vector3d facing_left_direction;

		match_assert_valid_real_normal2d(THIS_FILE, 3683, (real_vector2d *) movement_direction);
		match_assert_valid_real_normal2d(THIS_FILE, 3684, (real_vector2d *) facing_direction);
		match_assert_valid_realcmp(THIS_FILE, 3685, movement_direction->k, 0.0f);
		match_assert_valid_realcmp(THIS_FILE, 3686, facing_direction->k, 0.0f);

		set_real_vector3d(&facing_left_direction, -facing_direction->j, facing_direction->i, 0.0f);
		throttle->i = dot_product2d((real_vector2d *)movement_direction, (real_vector2d *)facing_direction);
		throttle->j = dot_product2d((real_vector2d *)movement_direction, (real_vector2d *)&facing_left_direction);
		throttle->k = 0.0f;
		normalize3d(throttle);
	}
}

bool actor_path_has_path(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	return actor->control.path.path.valid;
}

bool actor_path_executing(long actor_index)
{
	bool result = false;
	actor_datum *actor = actor_get(actor_index);

	if (actor->control.path.path.valid && actor->control.path.status == _path_status_executing)
	{
		result = true;
	}
	return result;
}

static void path_result_reset(long actor_index, bool reset_error_stage)
{
	actor_datum *actor = actor_get(actor_index);

	actor->control.path.path.valid = false;
	actor->control.path.path.ignorable_object_index = NONE;
	actor->control.path.path.ignorable_object_type = NONE;
	if (reset_error_stage)
	{
		actor->control.path.path.error_info.error_stage = 0;
		actor->control.path.path.error_info.num_thresholds = 0;
	}
}

void actor_path_clear(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);

	path_result_reset(actor_index, true);
	actor->control.path.destination_orders.destination_type = _destination_none;
	actor->control.path.status = _path_status_undefined;
}

bool actor_path_finished(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	return actor->control.path.status == _path_status_finished;
}

bool actor_path_failed(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	return actor->control.path.status == _path_status_failed;
}

static void path_fail(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);

	actor->control.path.path.valid = false;
	actor->control.path.status = _path_status_failed;
	actor->control.path.failure_count += 1;
}

static void path_finish(long actor_index, bool allow_attach)
{
	actor_datum *actor = actor_get(actor_index);
	actor_destination_orders *destination_orders = &actor->control.path.destination_orders;
	long physics_mode = 0;

	actor->control.path.path.valid = true;
	actor->control.path.status = _path_status_finished;

	if (!actor->state.arrived)
	{
		if ((destination_orders->destination_type == _destination_firing_position ||
			destination_orders->destination_type == _destination_perch ||
			destination_orders->destination_type == _destination_airborne_firing_position) &&
			firing_position_valid(actor_index, destination_orders->firing_position.firing_position_index, false))
		{
			real destination_tolerance = actor_destination_tolerance(actor_index);
			firing_position_definition *firing_position = firing_position_ref_get_definition(destination_orders->firing_position.firing_position_index);
			if (ai_distance3d(&match_assert_return(THIS_FILE, 3795, firing_position)->position, &actor->input.position.body_position) <= destination_tolerance + 0.2)
			{
				actor->state.arrived = true;
			}
			else if (AI_DEBUG_ENABLED(naimad_spew))
			{
				error(_error_silent, "AI WARNING: Path to firing position finished TOO SOON");
			}
		}
		else if (destination_orders->arrive_at_cover)
		{
			actor->state.arrived = true;
		}
	}

	if (allow_attach)
	{
		if (object_get_type(actor->meta.unit_index) == _object_type_biped)
		{
			physics_mode = biped_get_movement_type(actor->meta.unit_index);
		}
		switch (physics_mode)
		{
		case c_character_physics_component::_mode_flying:
			if (destination_orders->destination_type == _destination_perch)
			{
				bool success = false;
				unit_action_request request;

				request.type = _unit_action_perch;
				request.perch.perch_type = _perch_action_perch_left;
				if (firing_position_get_perch_entry(destination_orders->firing_position.firing_position_index, &request.perch.point, &request.perch.alignment))
				{
					success = unit_action_submit(actor->meta.unit_index, &request);
				}

				if (success)
				{
					actor->state.arrived = true;
				}
				else
				{
					actor->control.path.path.valid = false;
					actor->control.path.status = _path_status_failed;
				}
			}
			else if (destination_orders->destination_type == _destination_firing_position)
			{
				character_general_properties *general = character_definition_general_properties_get(actor->meta.character_definition_index);
				if (general != NULL && !TEST_BIT(general->flags, _character_general_flying_bit))
				{
					firing_position_definition *firing_position = firing_position_ref_get_definition(destination_orders->firing_position.firing_position_index);
					if (TEST_BIT(firing_position->flags, _firing_position_ground_bit))
					{
						bool success = false;
						unit_action_request request;

						request.type = _unit_action_land;
						if (firing_position_get_landing_point(destination_orders->firing_position.firing_position_index, &request.land.point, &request.land.alignment))
						{
							request.land.alignment = actor->input.facing_vector;
							success = unit_action_submit(actor->meta.unit_index, &request);
						}

						if (success)
						{
							actor->state.arrived = true;
						}
						else
						{
							actor->control.path.path.valid = false;
							actor->control.path.status = _path_status_failed;
						}
					}
				}
			}
			break;
		}
	}
}

real actor_path_distance_remaining(long actor_index)
{
	real distance = 0.0f;

	if (actor_path_executing(actor_index))
	{
		actor_datum *actor = actor_get(actor_index);
		real_point3d previous_point;
		distance = 0.0f;
		previous_point = actor->input.position.body_position;

		for (unsigned long step_index = actor->control.path.path.step_index; step_index < (unsigned long)actor->control.path.path.step_count; step_index++)
		{
			real_point3d step_point;
			match_assert(THIS_FILE, 3907, step_index < _countof( actor->control.path.path.steps ));
			ai_point_get_position(&actor->control.path.path.steps[step_index].point, &step_point);
			distance += distance3d(&step_point, &previous_point);
			previous_point = step_point;
		}
	}

	return distance;
}

bool actor_path_refresh(long actor_index, bool new_destination, path_state *cached_path_state)
{
	actor_datum *actor = actor_get(actor_index);
	bool reached_destination_exactly = true;

	if (actor->input.passenger)
	{
		reached_destination_exactly = false;
		actor_path_clear(actor_index);
	}
	else if (actor->orders.move.scripted_disallow_movement)
	{
		reached_destination_exactly = true;
	}
	else if (actor_path_finished(actor_index) && actor_test_destination_internal(actor_index, actor_destination_tolerance(actor_index) * 3.0f))
	{
		path_finish(actor_index, false);
		reached_destination_exactly = true;
	}
	else if (actor->control.path.destination_orders.destination_type == _destination_none ||
		actor->control.path.destination_orders.destination_type == _destination_halt)
	{
		actor_path_clear(actor_index);
	}
	else
	{
		bool had_previous_destination = false;
		ai_point3d previous_destination_point;
		short pathfinding_mode = actor->state.flying ? _pathfinding_mode_flying : _pathfinding_mode_sectors;

		if (unit_action_get_current_posture(actor->meta.unit_index) == _unit_posture_perch)
		{
			character_general_properties *general = character_definition_general_properties_get(actor->meta.character_definition_index);
			character_movement_properties *movement_properties = character_definition_movement_properties_get(actor->meta.character_definition_index);
			if (general != NULL && !TEST_BIT(general->flags, _character_general_flying_bit) &&
				movement_properties != NULL && TEST_BIT(movement_properties->flags, _character_movement_has_flying_mode_bit))
			{
				pathfinding_mode = _pathfinding_mode_flying;
			}
		}

		if (actor->control.path.destination_orders.destination_type != _destination_none &&
			actor->control.path.destination_orders.destination_type != _destination_halt)
		{
			had_previous_destination = true;
			previous_destination_point = actor->control.path.destination.point;
		}

		path_result_reset(actor_index, false);
		actor->control.path.status = _path_status_undefined;
		actor->control.movement_complete = false;

		switch (actor->control.path.destination_orders.destination_type)
		{
		case _destination_raw_location:
			actor->control.path.destination.point = actor->control.path.destination_orders.raw.point;
			actor->control.path.destination.sector_index = actor->control.path.destination_orders.raw.sector_index;
			actor->control.path.destination.target_radius = 0.0f;
			break;
		case _destination_raw_airborne_location:
			actor->control.path.destination.point = actor->control.path.destination_orders.raw.point;
			actor->control.path.destination.sector_index = NONE;
			actor->control.path.destination.target_radius = 0.0f;
			pathfinding_mode = _pathfinding_mode_flying;
			break;
		case _destination_firing_position:
			{
				firing_position_definition *firing_position = firing_position_ref_get_definition(actor->control.path.destination_orders.firing_position.firing_position_index);
				if (firing_position != NULL)
				{
					actor->control.path.destination.point = firing_position->position;
					actor->control.path.destination.sector_index = firing_position->sector_index;
					actor->control.path.destination.target_radius = 0.0f;
				}
				else
				{
					reached_destination_exactly = false;
				}
			}
			break;
		case _destination_airborne_firing_position:
			{
				firing_position_definition *firing_position = firing_position_ref_get_definition(actor->control.path.destination_orders.firing_position.firing_position_index);
				if (firing_position != NULL)
				{
					actor->control.path.destination.point = firing_position->position;
					actor->control.path.destination.sector_index = NONE;
					actor->control.path.destination.target_radius = 0.0f;
					pathfinding_mode = _pathfinding_mode_flying;
				}
				else
				{
					reached_destination_exactly = false;
				}
			}
			break;
		case _destination_perch:
			{
				firing_position_definition *firing_position = firing_position_ref_get_definition(actor->control.path.destination_orders.firing_position.firing_position_index);
				if (firing_position != NULL)
				{
					character_movement_properties *movement_properties = character_definition_movement_properties_get(actor->meta.character_definition_index);
					if (movement_properties != NULL)
					{
						if (TEST_BIT(movement_properties->flags, _character_movement_perch_bit))
						{
							actor->control.path.destination.point = firing_position->position;
							actor->control.path.destination.sector_index = firing_position->sector_index;
							actor->control.path.destination.target_radius = 0.0f;
							if (TEST_BIT(movement_properties->flags, _character_movement_has_flying_mode_bit))
							{
								pathfinding_mode = _pathfinding_mode_flying;
							}
							else if (pathfinding_mode == _pathfinding_mode_sectors && actor_perch_jump_available(actor_index, actor->control.path.destination_orders.firing_position.firing_position_index))
							{
								pathfinding_mode = _pathfinding_mode_perch_jump;
							}
						}
					}
					else
					{
						reached_destination_exactly = false;
					}
				}
				else
				{
					reached_destination_exactly = false;
				}
			}
			break;
		case _destination_prop:
			{
				prop_ref_datum *pref = prop_ref_get(actor->control.path.destination_orders.prop.prop_index);
				prop_state *state;
				prop_find_pathfinding_location(actor->control.path.destination_orders.prop.prop_index);
				state = prop_state_get(pref);
				if (pathfinding_mode == _pathfinding_mode_flying)
				{
					actor->control.path.destination.point.point = state->center_of_mass;
					actor->control.path.destination.point.reference_frame = NONE;
				}
				else
				{
					actor->control.path.destination.point = state->pathfinding_point;
				}
				actor->control.path.destination.sector_index = state->pathfinding_sector_index;
				actor->control.path.destination.target_radius = actor->control.path.destination_orders.path_destination_tolerance;
			}
			break;
		default:
			reached_destination_exactly = false;
			match_halt(THIS_FILE, 4106);
			break;
		}

		if (reached_destination_exactly)
		{
			bool valid_destination = true;
			switch (pathfinding_mode)
			{
			case _pathfinding_mode_flying:
			case _pathfinding_mode_perch_jump:
				valid_destination = true;
				break;
			case _pathfinding_mode_sectors:
				if (actor->control.path.destination.target_radius == 0.0f)
				{
					valid_destination = actor->control.path.destination.sector_index != NONE;
				}
				break;
			default:
				valid_destination = false;
				break;
			}

			if (!valid_destination)
			{
				reached_destination_exactly = false;
			}
			else
			{
#ifdef DEBUG
				actor_debug_info *actor_debug = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];
				actor_debug->last_path_refresh = game_time_get();
				if (ai_globals->built_path_this_tick && ai_debug.naimad_spew)
				{
					error(_error_silent, "AI WARNING: Built path TWICE in one game tick!");
				}
				ai_globals->built_path_this_tick = true;
#endif

				switch (pathfinding_mode)
				{
				case _pathfinding_mode_flying:
					{
						profile_enter(ai_path_flying_section);

						firing_position_ref firing_position_index = FP_REF_NONE;
						long ignore_object_index = NONE;
						real_point3d world_point;

						if (actor->control.path.destination_orders.destination_type == _destination_firing_position ||
							actor->control.path.destination_orders.destination_type == _destination_airborne_firing_position ||
							actor->control.path.destination_orders.destination_type == _destination_perch)
						{
							firing_position_index = actor->control.path.destination_orders.firing_position.firing_position_index;
						}
						else if (actor->control.path.destination_orders.destination_type == _destination_prop)
						{
							prop_ref_datum *pref = prop_ref_get(actor->control.path.destination_orders.prop.prop_index);
							ignore_object_index = object_get_ultimate_parent(pref->object_index);
						}

						if (actor->control.path.destination_orders.ignore_target_object_index != NONE)
						{
							ignore_object_index = actor->control.path.destination_orders.ignore_target_object_index;
						}

						if (actor->input.root_vehicle_index != NONE)
						{
							ai_get_center_of_mass(actor->input.root_vehicle_index, &world_point);
						}
						else
						{
							ai_get_center_of_mass(actor->meta.unit_index, &world_point);
						}

						reached_destination_exactly = path_3d_build_path(actor_index, &actor->control.path.destination_orders, &world_point, &actor->control.path.destination.point, firing_position_index,
							cached_path_state != NULL ? &cached_path_state->flight_cache : NULL, ignore_object_index, &actor->control.path.path);
						profile_exit(ai_path_flying_section);
					}
					break;
				case _pathfinding_mode_perch_jump:
					reached_destination_exactly = actor_perch_jump_build_path(actor_index, actor->control.path.destination_orders.firing_position.firing_position_index, &actor->control.path.path);
					break;
				case _pathfinding_mode_sectors:
					if (cached_path_state != NULL)
					{
						match_assert(THIS_FILE, 4231, actor->control.path.destination_orders.ignore_target_object_index == NONE);
						path_state_destination(cached_path_state, &actor->control.path.destination.point, actor->control.path.destination.sector_index, actor->control.path.destination.target_radius);
						reached_destination_exactly = path_state_build_path(actor_index, cached_path_state, &actor->control.path.path);
					}
					else
					{
						path_input input;
						special_movement special_movement;

						reached_destination_exactly = false;
						actor_path_input_new(actor_index, &input);
						if (actor->control.path.destination_orders.ignore_target_object_index != NONE)
						{
							path_input_set_target_object(&input, actor->control.path.destination_orders.ignore_target_object_index);
						}
						if (actor->danger_zone.danger_type > _actor_danger_zone_none && !actor->danger_zone.attached_to_us)
						{
							path_input_set_attractor(&input, &actor->danger_zone.position, actor->danger_zone.danger_radius, actor->danger_zone.object_index, 10.0f, true);
						}
						actor_special_movement_new(actor_index, &special_movement);

						{
							c_path_state state;

							path_state_new(&input, state.m_path_state, &actor->control.path.path.error_info, ai_debug_get_path_storage(actor_index), &special_movement);
							path_state_destination(state.m_path_state, &actor->control.path.destination.point, actor->control.path.destination.sector_index, actor->control.path.destination.target_radius);
							if (path_state_find(state.m_path_state))
							{
								reached_destination_exactly = path_state_build_path(actor_index, state.m_path_state, &actor->control.path.path);
								if (!reached_destination_exactly && actor->control.path.path.obstacle_on_goal && actor->control.path.destination_orders.destination_type == _destination_firing_position)
								{
									actor_discard_firing_position(actor_index, actor->control.path.destination_orders.firing_position.firing_position_index, false);
								}
							}
							else
							{
								actor->control.path.path.error_info = state.m_path_state->error_info;
							}
						}
					}
					break;
				default:
					reached_destination_exactly = false;
					break;
				}

				actor->control.path.refreshed_this_tick = true;
			}
		}

		if (reached_destination_exactly)
		{
			actor->control.path.status = _path_status_executing;
			actor->control.isolation_count = 0;
		}
		else
		{
			path_fail(actor_index);
		}
	}

	return reached_destination_exactly;
}

void actor_path_input_new(long actor_index, path_input *input)
{
	actor_datum *actor = actor_get(actor_index);
	character_movement_properties *movement_properties = character_definition_movement_properties_get(actor->meta.character_definition_index);
	real pathfinding_radius = match_assert_return(THIS_FILE, 4329, movement_properties)->pathfinding_radius;
	real penalty = 0.0f;
	long ignore_object_index = actor->meta.unit_index;

	if (actor->input.driver)
	{
		object_datum *vehicle = (object_datum *)object_get_and_verify_type(actor->input.root_vehicle_index, _object_mask_vehicle);
		character_vehicle_properties *vehicle_properties = character_vehicle_properties_get(actor_index, vehicle->definition_index);
		ignore_object_index = actor->input.root_vehicle_index;
		if (vehicle_properties != NULL && vehicle_properties->ai_pathfinding_radius > 0.0f)
		{
			pathfinding_radius = vehicle_properties->ai_pathfinding_radius;
		}
	}

	if (actor->state.combat_status >= _actor_combat_status_active && actor->situation.highest_prop_class >= _prop_class_inspected_orphan)
	{
		penalty = 1.0f;
	}
	else
	{
		penalty = k_path_input_extra_radius;
	}

	path_input_new(input, pathfinding_radius, actor->emotions.ignorant_of_broken_surfaces, ignore_object_index, penalty);

	if (actor->state.flying)
	{
		ai_point3d origin;
		origin.point = actor->input.position.body_position;
		origin.reference_frame = NONE;
		path_input_set_start(input, &origin, NONE);
	}
	else
	{
		actor_find_pathfinding_location(actor_index);
		path_input_set_start(input, &actor->input.pathfinding_point, actor->input.pathfinding_sector_index);
	}
}

bool actor_special_movement_new(long actor_index, special_movement *special_movement)
{
	bool result = true;
	bool finished = false;
	actor_datum *actor = actor_get(actor_index);
	character_definition *character = character_definition_get(actor->meta.character_definition_index);
	style_definition *inherent_style = NULL;

	match_assert(THIS_FILE, 4378, k_hint_type_count < 32);

	if (match_assert_return(THIS_FILE, 4396, character)->style_reference.index != NONE)
	{
		inherent_style = (style_definition *)tag_get(STYLE_DEFINITION_TAG, character->style_reference.index);
	}

	if (inherent_style != NULL)
	{
		if (inherent_style->special_movement.count > 0)
		{
			special_movement->flags = TAG_BLOCK_GET_ELEMENT(&inherent_style->special_movement, 0, special_movement_definition)->flags << 1;
		}
		else
		{
			special_movement->flags = 0;
		}
	}
	else
	{
		special_movement->flags = FLAG(k_hint_type_count) - 1;
	}

	if (actor->commands.first_command_script_index != NONE)
	{
		command_script_datum *cs = DATUM_GET(command_script_data, actor->commands.first_command_script_index, command_script_datum);
		if (cs->style_index_valid)
		{
			style_definition *script_style = (style_definition *)tag_get(STYLE_DEFINITION_TAG, cs->style_index);
			if (script_style->special_movement.count > 0)
			{
				special_movement->flags &= TAG_BLOCK_GET_ELEMENT(&script_style->special_movement, 0, special_movement_definition)->flags << 1;
				finished = true;
			}
		}
	}

	if (!finished && actor->meta.squad_index != NONE)
	{
		squad_datum *squad = DATUM_GET_ABSOLUTE(squad_data, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.squad_index), squad_datum);
		orders_definition *orders = squad_get_orders(squad);
		if (orders != NULL)
		{
			dword *flags = NULL;
			if (orders->special_movement.count > 0)
			{
				flags = &TAG_BLOCK_GET_ELEMENT(&orders->special_movement, 0, special_movement_definition)->flags;
			}
			else
			{
				style_definition *orders_style = orders_get_style(orders);
				if (orders_style != NULL && orders_style->special_movement.count > 0)
				{
					flags = &TAG_BLOCK_GET_ELEMENT(&orders_style->special_movement, 0, special_movement_definition)->flags;
				}
			}

			if (flags != NULL)
			{
				special_movement->flags &= (*flags << 1);
			}
		}
	}

	special_movement->flags |= FLAG(_hint_type_intersection);

	{
		character_movement_properties *movement_properties = character_definition_movement_properties_get(actor->meta.character_definition_index);
		match_assert(THIS_FILE, 4450, k_character_jump_count == k_jump_height_count + 2);

		special_movement->jump_infinite = false;
		special_movement->jump_height_flags = 0;
		special_movement->hint_type_flags = 0;
		special_movement->ignore_size = 0;
		special_movement->swipable_size = 0;
		special_movement->leapable_size_min = 0;
		special_movement->leapable_size_max = 0;

		if (actor->input.driver)
		{
			object_datum *vehicle = (object_datum *)object_get_and_verify_type(actor->input.root_vehicle_index, _object_mask_vehicle);
			character_vehicle_properties *vehicle_properties = character_vehicle_properties_get(actor_index, vehicle->definition_index);
			if (vehicle_properties != NULL)
			{
				special_movement->ignore_size = vehicle_properties->object_ignore_size;
			}
			special_movement->jump_height_flags = FLAG(_jump_height_down_bit);
		}
		else if (movement_properties != NULL)
		{
			if (movement_properties->jump_height > 0)
			{
				special_movement->jump_height_flags = FLAG_RANGE(0, MIN(movement_properties->jump_height, _character_jump_tower) - 1);
				if (movement_properties->jump_height >= _character_jump_infinite)
				{
					special_movement->jump_infinite = true;
				}
			}
			special_movement->hint_type_flags = movement_properties->movement_hint_flags;
			special_movement->ignore_size = movement_properties->obstacle_ignore_size;
			special_movement->swipable_size = movement_properties->obstacle_smashable_size;
			special_movement->leapable_size_min = movement_properties->obstacle_leap_size_min;
			special_movement->leapable_size_max = movement_properties->obstacle_leap_size_max;
		}
	}

	special_movement->ignored_obstacle_object_index = actor->memory.ignored_obstacle_object_index;
	return result;
}

void ignored_obstacle_register(long actor_index, long object_index, short hint_type)
{
	actor_datum *actor = actor_get(actor_index);

	actor->memory.ignored_obstacle_object_index = object_index;
	actor->memory.ignored_obstacle_ticks = (short)game_seconds_integer_to_ticks(5);
}

bool actor_perch_jump_build_path(long actor_index, firing_position_ref fp_ref, path_result *result)
{
	actor_datum *actor = actor_get(actor_index);
	firing_position_definition *firing_position = firing_position_ref_get_definition(fp_ref);
	bool success = false;

	if (firing_position != NULL)
	{
		actor_find_pathfinding_location(actor_index);
		csmemset(result, 0, sizeof(path_result));
		result->start_point = actor->input.pathfinding_point;
		result->endpoint.point = firing_position->position;
		result->endpoint.sector_index = firing_position->sector_index;
		result->endpoint.target_radius = 0.0f;
		result->steps_finish_path = true;
		result->step_count = 1;
		result->step_index = 0;
		result->steps[0].flags = 0;
		result->steps[0].hint_index = NONE;
		result->steps[0].point = firing_position->position;
		result->steps[0].sector_index = firing_position->sector_index;
		result->steps[0].type = _hint_type_wall_jump;
		result->ignorable_object_index = NONE;
		result->ignorable_object_type = NONE;
		result->valid = true;
		success = true;
	}

	return success;
}

bool actor_perch_jump_available(long actor_index, firing_position_ref fp_ref)
{
	actor_datum *actor = actor_get(actor_index);
	firing_position_definition *firing_position = firing_position_ref_get_definition(fp_ref);
	bool available = false;

	if (firing_position != NULL && TEST_BIT(firing_position->flags, _firing_position_perch_bit) && actor->meta.unit_index != NONE)
	{
		real_point3d body_position;
		real_point3d firing_position_point;
		real distance_squared;

		unit_get_body_position(actor->meta.unit_index, &body_position);
		ai_point_get_position(&firing_position->position, &firing_position_point);
		distance_squared = distance_squared3d(&firing_position_point, &body_position);
		if (distance_squared < 12.25f)
		{
			real_vector3d normal;
			real_vector2d normal2d;

			firing_position_get_normal(fp_ref, &normal);
			normal2d.i = normal.i;
			normal2d.j = normal.j;
			if (normalize2d(&normal2d) > 0.0f)
			{
				real_vector2d vector_to_body;
				real normal_distance;

				vector_from_points2d((real_point2d *)&firing_position_point, (real_point2d *)&body_position, &vector_to_body);
				normal_distance = dot_product2d(&vector_to_body, &normal2d);
				if (normal_distance > 1.2f && actor->meta.unit_index != NONE)
				{
					collision_result col_result;
					bool blocked = false;
					bool collision_detected;
					real_vector3d jump_vector;

					vector_from_points3d(&body_position, &firing_position_point, &jump_vector);
					collision_log_begin_user(THIS_FILE, 4619, _collision_user_ai_move);
					collision_detected = collision_test_vector(k_movement_collision_flags, &body_position, &jump_vector, object_get_ultimate_parent(actor->meta.unit_index), NONE, &col_result);
					collision_log_end_user(THIS_FILE, 4627);

					if (collision_detected)
					{
						if (col_result.t >= 1.0f || SQR(1.0f - col_result.t) * distance_squared < 0.1f)
						{
							// A hit at the perch does not block the jump.
						}
						else
						{
							blocked = true;
						}
					}

					if (!blocked)
					{
						available = true;
					}
				}
			}
		}
	}

	return available;
}

bool actor_moving_vehicle_test_destination(
	long actor_index,
	long unit_index,
	real_point3d *position,
	real distance,
	bool *last_step_ref,
	bool *next_step_valid_ref,
	real_vector3d *next_step_direction_ref)
{
	unit_datum *unit;
	bool result = false;
	actor_datum *actor = actor_get(actor_index);
	path_result *path = &actor->control.path.path;
	path_result *path_copy = path;
	unit = unit_get(unit_index);
	real prev_to_next_distance;
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	bool last_step = (path->step_index + 1 >= path->step_count);
	bool next_step_valid = false;
	real_vector3d next_step_direction;

	match_assert(THIS_FILE, 4675, last_step_ref);
	match_assert(THIS_FILE, 4676, next_step_valid_ref);
	match_assert(THIS_FILE, 4677, next_step_direction_ref);

	if (actor->orders.move.override_movement_direction)
	{
		next_step_valid = false;
		last_step = true;
	}
	else if (!last_step)
	{
		ai_vector_from_points3d(&path->steps[path->step_index].point, &path->steps[path->step_index + 1].point, &next_step_direction);
		if (normalize3d(&next_step_direction) > 0.0001f)
		{
			next_step_valid = true;
		}
	}
	else
	{
		if (actor->control.path.destination_orders.desired_facing_valid || actor->control.path.destination_orders.desired_facing_go_by)
		{
			next_step_direction = actor->control.path.destination_orders.desired_facing;
			if (normalize3d(&next_step_direction) != 0.0f)
			{
				next_step_valid = true;
			}
		}

		if (distance < actor_destination_tolerance(actor_index))
		{
			result = true;
		}
	}

	if (!result && next_step_valid)
	{
		if (!last_step || actor->control.path.destination_orders.desired_facing_go_by)
		{
			real_vector3d *decision_vector = NULL;
			real_vector3d prev_to_next;

			if (!last_step)
			{
				ai_point3d const *prev_point;
				if (path->step_index > 0)
				{
					prev_point = &path->steps[path->step_index - 1].point;
				}
				else
				{
					prev_point = &path->start_point;
				}

				ai_vector_from_points3d(prev_point, &path->steps[path->step_index].point, &prev_to_next);
				prev_to_next_distance = normalize3d(&prev_to_next);
				if (prev_to_next_distance > 0.0f)
				{
					decision_vector = &prev_to_next;
				}
			}
			else
			{
				match_assert(THIS_FILE, 4720, next_step_valid);
				decision_vector = &next_step_direction;
			}

			if (decision_vector != NULL)
			{
				real d_next_point = dot_product3d((real_vector3d const *)&path->steps[path->step_index].point.point, decision_vector);
				real d_position = dot_product3d((real_vector3d const *)position, decision_vector);
				if (d_next_point - d_position < 1.2f * unit_definition->object.bounding_radius)
				{
					result = true;
				}
			}
		}
	}

	*last_step_ref = last_step;
	if (last_step && !actor->control.path.destination_orders.desired_facing_valid)
	{
		*next_step_valid_ref = false;
	}
	else
	{
		*next_step_valid_ref = next_step_valid;
		if (next_step_valid)
		{
			*next_step_direction_ref = next_step_direction;
		}
	}

	return result;
}

real actor_moving_vehicle_round_turn(
	long actor_index,
	long unit_index,
	short type,
	real_point2d *position,
	real_point2d *target_point,
	real_vector2d *next_step_direction,
	obstacles *obstacles)
{
	bool found_aim_point;
	actor_datum *actor = actor_get(actor_index);
	unit_datum *unit = unit_get(unit_index);
	character_vehicle_properties *vehicle_properties = character_vehicle_properties_get(actor_index, unit->definition_index);
	real rounding_correction;
	real ideal_turning_radius;
	real_vector2d v1;
	real_vector2d left_v1;
	bool left_turn_ahead;
	real_point2d center;
	real distance_to_orthogonal;
	real_point2d aim_point;
	real distance_to_v1;

	match_assert(THIS_FILE, 4789, vehicle_properties);
	match_assert(THIS_FILE, 4790, (type == _actor_moving_round_turn_out) || (next_step_direction != NULL));

	rounding_correction = 0.0f;
	found_aim_point = false;
	ideal_turning_radius = vehicle_properties->ai_ideal_turning_radius;
	vector_from_points2d(position, target_point, &v1);
	normalize2d(&v1);
	left_v1.i = -v1.j;
	left_v1.j = v1.i;
	left_turn_ahead = dot_product2d(&left_v1, next_step_direction) > 0.0f;

	if (type == _actor_moving_round_turn_in)
	{
		real_vector2d left_next_step;
		left_next_step.i = -next_step_direction->j;
		left_next_step.j = next_step_direction->i;
		if (left_turn_ahead)
		{
			point_from_line2d(target_point, &left_next_step, ideal_turning_radius, &center);
		}
		if (!left_turn_ahead)
		{
			point_from_line2d(target_point, &left_next_step, -ideal_turning_radius, &center);
		}
	}
	else if (type == _actor_moving_round_turn_average)
	{
		real_vector2d v2;
		vector_from_points2d((real_point2d const *)next_step_direction, (real_point2d const *)&v1, &v2);
		normalize2d(&v2);
		point_from_line2d(target_point, &v2, -ideal_turning_radius, &center);
	}
	else
	{
		goto done;
	}

#ifdef DEBUG
	round_turn_center.x = center.x;
	round_turn_center.y = center.y;
	round_turn_center.z = actor->input.position.body_position.z;
	round_turn_radius = ideal_turning_radius;
#endif

	if (true)
	{
		if (left_turn_ahead)
		{
			point_from_line2d(&center, &left_v1, -ideal_turning_radius, &aim_point);
		}
		else
		{
			point_from_line2d(&center, &left_v1, ideal_turning_radius, &aim_point);
		}

		{
			real d_forward = dot_product2d(&v1, (real_vector2d const *)position);
			real d_left = dot_product2d(&left_v1, (real_vector2d const *)position);
			distance_to_v1 = dot_product2d(&left_v1, (real_vector2d const *)&aim_point) - d_left;
			distance_to_orthogonal = dot_product2d(&v1, (real_vector2d const *)&aim_point) - d_forward;
		}

#ifdef DEBUG
		valid_ideal_round_turn = true;
		round_turn_center.x = center.x;
		round_turn_center.y = center.y;
		round_turn_center.z = actor->input.position.body_position.z;
		round_turn_radius = ideal_turning_radius;
		point_from_line2d(&aim_point, &left_v1, 0.5f * distance_to_v1, (real_point2d *)&ideal_round_aim_point);
		ideal_round_aim_point.z = actor->input.position.body_position.z;
#endif

		if (distance_to_orthogonal > 0.11f * ideal_turning_radius)
		{
			real aim_attenuation_factor = 1.0f;
			if (distance_to_orthogonal > 1.3f * ideal_turning_radius)
			{
				aim_attenuation_factor = 1.0f;
			}
			else
			{
				aim_attenuation_factor = (distance_to_orthogonal - 0.11f * ideal_turning_radius) / ((1.3f - 0.11f) * ideal_turning_radius);
			}
			point_from_line2d(&aim_point, &left_v1, (1.5f * aim_attenuation_factor - 1.0f) * distance_to_v1, &aim_point);
			found_aim_point = true;
		}
	}

	if (found_aim_point)
	{
		real_vector2d vector_to_turn_point;
		real distance_to_turn_point;
		real_vector3d local_vector_to_turn_point;
		real_point3d local_position;
		pathfinding_test_pill2d_result collision_result;

#ifdef DEBUG
		valid_round_turn = true;
		round_aim_point.x = aim_point.x;
		round_aim_point.y = aim_point.y;
		round_aim_point.z = actor->input.position.body_position.z;
#endif

		vector_from_points2d(position, &aim_point, &vector_to_turn_point);
		distance_to_turn_point = normalize2d(&vector_to_turn_point);
		local_vector_to_turn_point.i = vector_to_turn_point.i;
		local_vector_to_turn_point.j = vector_to_turn_point.j;
		local_vector_to_turn_point.k = 0.0f;
		local_position.x = position->x;
		local_position.y = position->y;
		local_position.z = actor->input.position.body_position.z;
		ai_reference_frame_inverse_transform_vector(actor->input.pathfinding_point.reference_frame, &local_vector_to_turn_point, &local_vector_to_turn_point);
		ai_reference_frame_inverse_transform_point(actor->input.pathfinding_point.reference_frame, &local_position, &local_position);

		if (actor->input.pathfinding_sector_index != NONE &&
			pathfinding_test_pill2d(global_pathfinding_data_get(), false, obstacles, NONE, (real_point2d *)&local_position, actor->input.pathfinding_sector_index, NONE, (real_vector2d *)&local_vector_to_turn_point, vehicle_properties->ai_pathfinding_radius, distance_to_turn_point, false, false, false, &collision_result))
		{
#ifdef DEBUG
			point_from_line2d(position, &vector_to_turn_point, collision_result.distance, (real_point2d *)&round_turn_collision_point);
			round_turn_collision_point.z = actor->input.position.body_position.z;
			round_turn_collision_valid = true;
#endif
		}
		else
		{
#ifdef DEBUG
			round_turn_collision_valid = false;
#endif
			real const cos_angle = dot_product2d(&vector_to_turn_point, &v1);
			rounding_correction = arccosine(cos_angle > 1.0f ? 1.0 : cos_angle);
			if (left_turn_ahead)
			{
				rounding_correction = -rounding_correction;
			}
		}
	}

done:
	return rounding_correction;
}

real actor_moving_vehicle_desired_speed(
	long actor_index,
	long unit_index,
	real_point2d const *position,
	real_vector2d const *desired_movement_direction,
	real_vector2d const *desired_facing_vector,
	real_vector2d const *current_facing_vector,
	real_vector2d const *next_step_direction,
	real distance,
	bool nondirectional)
{
	actor_datum *actor = actor_get(actor_index);
	unit_datum *unit = unit_get(unit_index);
	character_vehicle_properties *vehicle_properties = character_vehicle_properties_get(actor_index, unit->definition_index);
	real desired_speed;
	real direction_attenuation;
	real waypoint_attenuation;
	real goal_attenuation;
	real skid_attenuation;
	real friendly_obstacle_attenuation;
	path_result *path;
	real decel_distance;

	match_assert(THIS_FILE, 4980, vehicle_properties);

	direction_attenuation = 1.0f;
	waypoint_attenuation = 1.0f;
	goal_attenuation = 1.0f;
	skid_attenuation = 1.0f;
	friendly_obstacle_attenuation = 1.0f;
	path = &actor->control.path.path;

	if (actor->control.path.destination_orders.scripted_speed != 0.0f)
	{
		desired_speed = actor->control.path.destination_orders.scripted_speed;
	}
	else
	{
		desired_speed = 1.0f;
	}

	if (!nondirectional)
	{
		real min_throttle_scale_direction = vehicle_properties->ai_min_throttle_scale_direction;
		real_vector2d velocity2d;
		direction_attenuation = dot_product2d(desired_facing_vector, current_facing_vector);
		direction_attenuation = FLOOR(direction_attenuation, 0.0f);
		direction_attenuation = (1.0f - min_throttle_scale_direction) * direction_attenuation + min_throttle_scale_direction;

		velocity2d = *(real_vector2d *)&unit->object.translational_velocity;
		normalize2d(&velocity2d);
		skid_attenuation = dot_product2d(&velocity2d, current_facing_vector);
		skid_attenuation = (2.0f + skid_attenuation) / 3.0f;
	}

	decel_distance = vehicle_properties->ai_decel_distance;

	if (next_step_direction != NULL && distance < 2.0f * decel_distance)
	{
		real temp;
		real min_throttle_scale_turn = vehicle_properties->ai_min_throttle_scale_turn;

		temp = dot_product2d(current_facing_vector, next_step_direction);
		temp = PIN(temp, -1.0, 1.0);
		temp = arccosine(temp) / _pi;
		if (temp > 1.0f)
		{
			temp = 1.0f;
		}
		temp = 1.0f - temp;
		temp = temp * temp * (1.0f - min_throttle_scale_turn) + min_throttle_scale_turn;
		waypoint_attenuation = ((1.0f - temp) * distance) / (2.0f * decel_distance) + temp;
	}

	goal_attenuation = 1.0f;
	if (!actor->control.path.destination_orders.keep_moving)
	{
		real distance_to_goal = distance2d(position, (real_point2d *)&path->endpoint.point.point);
		if (distance_to_goal < decel_distance)
		{
			real min_throttle_scale_goal = vehicle_properties->ai_min_throttle_scale_goal;
			goal_attenuation *= ((1.0f - min_throttle_scale_goal) * distance_to_goal / decel_distance) + min_throttle_scale_goal;
		}
	}
	else if (actor->control.path.destination_orders.scripted_goal_throttle != 0.0f)
	{
		real distance_to_goal = distance2d(position, (real_point2d *)&path->endpoint.point.point);
		if (distance_to_goal < decel_distance)
		{
			real min_throttle_scale_goal = actor->control.path.destination_orders.scripted_goal_throttle / desired_speed;
			goal_attenuation = ((goal_attenuation - min_throttle_scale_goal) * distance_to_goal / decel_distance) + min_throttle_scale_goal;
		}
	}

	if (actor_path_executing(actor_index) && actor->control.path.path.ignorable_object_type == _obstacle_decelerate_bit && actor->control.path.path.ignorable_object_index != NONE)
	{
		object_datum *obstacle = object_get(actor->control.path.path.ignorable_object_index);
		real obstacle_distance = distance3d(&obstacle->object.bounding_sphere_center, &unit->object.bounding_sphere_center);
		obstacle_distance -= vehicle_properties->ai_pathfinding_radius + obstacle->object.bounding_sphere_radius;
		obstacle_distance = MAX(obstacle_distance, 0.0f);
		if (obstacle_distance < vehicle_properties->ai_decel_distance)
		{
			real obstacle_speed;
			real actor_speed = dot_product2d((real_vector2d *)&unit->object.translational_velocity, desired_movement_direction);
			obstacle_speed = dot_product2d((real_vector2d *)&obstacle->object.translational_velocity, desired_movement_direction);
			real delta_speed = actor_speed - obstacle_speed;

			match_assert(THIS_FILE, 5076, vehicle_properties->ai_decel_distance > 0.0f);
			if (delta_speed > 0.0f)
			{
				real const k_normalized_speed = 2.0f;
				real normalized_distance = (vehicle_properties->ai_decel_distance - obstacle_distance) / vehicle_properties->ai_decel_distance;
				normalized_distance = PIN(normalized_distance, 0.0f, 1.0f);
				delta_speed /= k_normalized_speed;
				friendly_obstacle_attenuation = pow(1.0f - normalized_distance, delta_speed);
			}

			{
				real const k_buffer_distance = 2.0f;
				if (obstacle_distance < k_buffer_distance)
				{
					real local_attenuation = 1.0f - (k_buffer_distance - obstacle_distance) / k_buffer_distance;
					friendly_obstacle_attenuation = MIN(friendly_obstacle_attenuation, local_attenuation);
				}
			}
		}
	}

	{
		real min_attenuation = MIN(direction_attenuation, MIN(waypoint_attenuation, goal_attenuation));
		min_attenuation = MIN(min_attenuation, friendly_obstacle_attenuation);
		desired_speed *= (skid_attenuation * min_attenuation);
	}

#ifdef DEBUG
	debug_throttle_turn_attenuation = waypoint_attenuation;
	debug_throttle_direction_attenuation = direction_attenuation;
	debug_throttle_goal_attenuation = goal_attenuation;
	debug_throttle_desired_speed = desired_speed;
#endif

	return desired_speed;
}
