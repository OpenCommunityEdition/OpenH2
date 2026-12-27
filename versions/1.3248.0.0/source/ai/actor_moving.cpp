#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\actor_moving.cpp"

/* ---------- prototypes */

void path_step_update(long actor_index);
bool actor_test_destination_internal(long actor_index, real destination_tolerance);
static void reset_destination_orders(actor_destination_orders *orders);
bool actor_move_to_firing_position_internal(long actor_index, short type, firing_position_ref fp_ref, path_state *cached_path_state, bool keep_moving);
bool handle_jump_perch_attach(long actor_index, real_vector3d *desired_facing_vector, short *desired_facing_direction);
real actor_get_max_jump_speed(long actor_index, bool *infinite_jump);
static void path_result_reset(long actor_index, bool reset_error_stage);
void path_finish(long actor_index, bool allow_attach);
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

__declspec(noinline) real normalize2d(real_vector2d *v);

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

void path_step_update(long actor_index)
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

bool actor_test_destination_internal(long actor_index, real destination_tolerance)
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

__declspec(noinline) bool actor_move_to_point(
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

bool actor_move_to_firing_position_internal(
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

bool handle_jump_perch_attach(long actor_index, real_vector3d *desired_facing_vector, short *desired_facing_direction)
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

void path_finish(long actor_index, bool allow_attach)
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
