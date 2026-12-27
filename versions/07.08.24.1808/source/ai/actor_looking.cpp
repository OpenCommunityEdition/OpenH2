/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_combat.h"
#include "ai/actor_looking.h"
#include "ai/actor_moving.h"
#include "ai/actor_structures.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_profile.h"
#include "ai/ai_reference_frame.h"
#include "ai/character_definitions.h"
#include "ai/path.h"
#include "ai/pathfinding_utilities.h"
#include "ai/props.h"
#include "ai/sector.h"
#include "ai/sector_geometry.h"
#include "cache/cache_files.h"
#include "game/game_time.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/render_models.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "physics/character_physics.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/emotion_animation.h"
#include "units/unit_action_system.h"
#include "units/unit_animation.h"
#include "units/unit_control.h"
#include "units/unit_definitions.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "..\\ai\\actor_looking.cpp"

static real const k_major_axis_aim_pitch_deviation = 10.0f * k_degrees_to_radians;
static real const k_major_axis_look_yaw_deviation = 20.0f * k_degrees_to_radians;
static real const k_major_axis_look_pitch_deviation = 20.0f * k_degrees_to_radians;
static real const k_minor_axis_look_yaw_deviation = 10.0f * k_degrees_to_radians;
static real const k_minor_axis_look_pitch_deviation = 5.0f * k_degrees_to_radians;

/* ---------- prototypes */

static bool actor_look_valid_aim_vector(real yaw_deviation, real_vector3d *facing_vector, real_vector3d *attempted_aiming_vector, bool flying);
static bool actor_look_valid_look_vector(real yaw_deviation, real *look_delta_deviations, real_vector3d *facing_vector, real_vector3d *aiming_vector, real_vector3d *attempted_looking_vector);
static bool actor_look_find_random_vector(real_point3d const *center_point, real_vector3d const *base_vector, bool avoid_obstructions, real yaw_min, real yaw_max, real pitch_min, real pitch_max, real_vector3d *result_vector);
static bool generate_idle_vector(long actor_index, bool generate_minor_axis, bool aiming, real_vector3d *result_vector);
static long idle_time_get(long actor_index, bool major, bool aiming);
static bool allow_idle_looking(long actor_index, bool aiming);

/* ---------- code */

void actor_look_affect_movement(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);

	if (actor->orders.look.aim_direction.type == _direction_specification_movement && !actor_path_has_path(actor_index))
	{
		actor->orders.look.aim_type = _aim_type_none;
	}
	else if (actor->orders.look.aim_type >= _aim_type_facing &&
		actor_look_decode_direction(actor_index, &actor->orders.look.aim_direction, true, &actor->control.moving_forced_aim_direction, NULL, NULL))
	{
		actor->control.moving_forced_by_aiming = true;
	}
	else
	{
		actor->control.moving_forced_by_aiming = false;
	}
}

real actor_look_compute_prop_interest(
	long actor_index,
	long prop_ref_index)
{
	prop_state *prop_state;
	real interest;
	prop_view *view;
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *prop_ref = prop_ref_get(prop_ref_index);
	prop_state = prop_state_get(prop_ref);
	view = prop_view_get(prop_ref);
	interest = 0.0f;

	if (prop_ref->status >= _prop_status_acknowledged && prop_ref->status <= _prop_status_becoming_orphaned)
	{
		if (prop_state->dead)
		{
			interest = game_ticks_to_seconds((real)prop_state->dead_ticks) < 7.0f ? 1.8f : 0.4f;
		}
		else if (prop_get(prop_ref->prop_index)->enemy)
		{
			interest = 2.0f;
		}
		else
		{
			interest = 1.0f;
		}
	}
	else if (prop_get(prop_ref->prop_index)->enemy && prop_ref->status >= _prop_status_orphan)
	{
		interest = 1.5f;
	}

	if (prop_ref->object_index == actor->input.root_vehicle_index || prop_state->vehicle_index == actor->input.root_vehicle_index)
	{
		interest = 0.0f;
	}

	real modifier = prop_state->vehicle_index != NONE ? 1.5f : 1.0f;

	if (view != NULL)
	{
		switch (view->quantized_speed)
		{
			case _prop_speed_walking:
				interest += 0.5f * modifier;
				break;

			case _prop_speed_running:
				interest += 1.0f * modifier;
				break;

			case _prop_speed_driving:
				interest += 2.0f * modifier;
				break;
		}
	}

	if (prop_state->shooting)
	{
		interest += 2.0f * modifier;
	}

	if (view != NULL)
	{
		switch (view->quantized_distance)
		{
			case _prop_distance_near:
				interest *= 0.6f;
				break;

			case _prop_distance_far:
				interest *= 0.4f;
				break;

			case _prop_distance_distant:
				interest *= 0.2f;
				break;
		}
	}
	else
	{
		interest *= 0.2f;
	}

	return interest;
}

bool actor_look_decode_direction(
	long actor_index,
	direction_specification *specification,
	bool aiming,
	real_vector3d *direction,
	bool *gaze_point_valid,
	real_point3d *gaze_point)
{
	real_point3d point;
	bool found;
	actor_datum *actor = actor_get(actor_index);
	bool success = false;
	found = false;
	long weapon_index = NONE;

	match_assert(THIS_FILE, 182, specification);
	match_assert(THIS_FILE, 183, direction);

	switch (specification->type)
	{
		case _direction_specification_movement:
			if (actor->control.moving)
			{
				*direction = actor->control.moving_towards_vector;
				if (actor_path_executing(actor_index) &&
					actor->input.root_vehicle_index == NONE &&
					actor->state.mode == _actor_mode_combat)
				{
					path_result *path = &actor->control.path.path;

					if (path->step_index < path->step_count - 1)
					{
						real step_length = magnitude3d(&actor->control.moving_towards_vector);

						if (step_length < 1.0f)
						{
							ai_vector_from_points3d(&path->steps[path->step_index].point, &path->steps[path->step_index + 1].point, direction);
						}
					}
				}
				success = true;
			}
			break;

		case _direction_specification_target:
			if (actor->target.target_prop_index != NONE)
			{
				prop_ref_datum *prop_ref = prop_ref_get(actor->target.target_prop_index);
				prop_state *state = prop_state_get(prop_ref);

				found = true;
				success = true;

				if (prop_ref->status >= _prop_status_acknowledged && prop_ref->status <= _prop_status_becoming_orphaned)
				{
					if (aiming)
					{
						long target_object = object_get_ultimate_parent(prop_ref->object_index);

						if (!actor->target.target_region_chosen_this_tick)
						{
							actor_target_choose_target_marker(actor_index, target_object);
							actor->target.target_region_chosen_this_tick = true;
						}

						if (actor->target.target_marker != _string_id_empty_string)
						{
							object_marker marker;

							if (object_get_markers_by_string_id(target_object, actor->target.target_marker, &marker, 1))
							{
								point = marker.matrix.position;
							}
							else
							{
								point = state->center_of_mass;
							}
						}
						else
						{
							point = state->center_of_mass;
						}
					}
					else
					{
						object_datum *object = object_get(prop_ref->object_index);

						if (TEST_FLAG(_object_mask_unit, object->object.object_identifier.get_type()) &&
							((unit_datum *)object)->unit.player_index != NONE)
						{
							unit_get_camera_position(prop_ref->object_index, &point);
						}
						else
						{
							point = state->head_position;
						}
					}
				}
				else if (state->last_update_time != NONE)
				{
					ai_point_get_position(&state->pathfinding_point, &point);
					if (!aiming)
					{
						actor_estimate_position(prop_ref->object_index, 1, &point, NULL, NULL, &point);
					}
				}
				else
				{
					success = false;
				}
			}
			break;

		case _direction_specification_prop:
		{
			prop_ref_datum *prop_ref = (prop_ref_datum *)datum_try_and_get(prop_ref_data, specification->prop_index);

			if (prop_ref != NULL)
			{
				prop_state *state = prop_state_get(prop_ref);

				found = true;

				if (prop_ref->status >= _prop_status_acknowledged && prop_ref->status <= _prop_status_becoming_orphaned)
				{
					object_datum *object = object_get(prop_ref->object_index);

					if (TEST_FLAG(_object_mask_unit, object->object.object_identifier.get_type()) && !aiming)
					{
						unit_datum *unit = (unit_datum *)object;

						if (unit->unit.player_index != NONE)
						{
							unit_get_camera_position(prop_ref->object_index, &point);
						}
						else
						{
							unit_get_head_position(prop_ref->object_index, &point);
						}
					}
					else
					{
						ai_get_center_of_mass(prop_ref->object_index, &point);
					}

					success = true;
				}
				else if (prop_ref->status >= _prop_status_acknowledged && state->last_update_time != NONE)
				{
					ai_point_get_position(&state->pathfinding_point, &point);
					if (!aiming)
					{
						actor_estimate_position(prop_ref->object_index, 1, &point, NULL, NULL, &point);
					}

					success = true;
				}
				else
				{
					success = false;
				}
			}
			break;
		}

		case _direction_specification_point:
			point = specification->point;
			found = true;
			success = true;
			break;

		case _direction_specification_vector:
			*direction = specification->vector;
			success = true;
			break;

		case _direction_specification_danger:
			if (actor->danger_zone.danger_type > _actor_danger_zone_none)
			{
				point = actor->danger_zone.position;
				found = true;
				success = true;
			}
			break;

		case _direction_specification_object:
		{
			if (specification->object_index != actor->meta.unit_index)
			{
				object_datum *object = object_try_and_get(specification->object_index);

				if (object != NULL)
				{
					if (TEST_FLAG(_object_mask_unit, object->object.object_identifier.get_type()) && !aiming)
					{
						unit_datum *unit = (unit_datum *)object;

						if (unit->unit.player_index != NONE)
						{
							unit_get_camera_position(specification->object_index, &point);
						}
						else
						{
							unit_get_head_position(specification->object_index, &point);
						}
					}
					else
					{
						ai_get_center_of_mass(specification->object_index, &point);
					}

					found = true;
					success = true;
				}
			}
			break;
		}

		default:
			match_halt(THIS_FILE, 410);
			break;
	}

	if (success && found && aiming && (weapon_index = actor_get_weapon(actor_index)) != NONE)
	{
		real_point3d gun_position;

		actor_get_gun_position(actor_index, !actor->control.fire_burst_secondary, &gun_position);
		success = actor_weapon_aim(actor_index, weapon_index, 0, &gun_position, &point, false, direction, NULL, NULL, NULL, NULL);
		if (!success)
		{
			vector_from_points3d(&gun_position, &point, direction);
			success = normalize3d(direction) > 0.0f;
		}
	}
	else if (success)
	{
		if (found)
		{
			vector_from_points3d(&actor->input.position.head_position, &point, direction);
		}
		success = normalize3d(direction) > 0.0f;
	}

	if (success && found && gaze_point_valid != NULL && gaze_point != NULL)
	{
		*gaze_point_valid = true;
		*gaze_point = point;
	}

#ifdef DEBUG
	if (success)
	{
		real magnitude_squared = magnitude_squared3d(direction);

		if (!valid_realcmp(magnitude_squared, 1.0f))
		{
			real magnitude = square_root(magnitude_squared);

			switch (specification->type)
			{
				case _direction_specification_movement:
					csnzprintf(temporary, sizeof(temporary), "denormalized moving vector");
					break;

				case _direction_specification_target:
					if (actor->control.fire_state == _actor_fire_state_bursting)
					{
						csnzprintf(
							temporary,
							sizeof(temporary),
							"denormalized %f: target type %d (burst aim vector %f %f %f)",
							magnitude,
							actor->control.current_fire_target_type,
							actor->control.burst_aim_vector.i,
							actor->control.burst_aim_vector.j,
							actor->control.burst_aim_vector.k);
					}
					else if (actor->control.aiming_at_fire_target)
					{
						csnzprintf(
							temporary,
							sizeof(temporary),
							"denormalized %f: target type %d (fire target aim vector %f %f %f)",
							magnitude,
							actor->control.current_fire_target_type,
							actor->control.current_fire_target_aim_vector.i,
							actor->control.current_fire_target_aim_vector.j,
							actor->control.current_fire_target_aim_vector.k);
					}
					else if (actor->target.target_prop_index != NONE)
					{
						prop_state *state = prop_state_get(actor->target.target_prop_index);

						csnzprintf(
							temporary,
							sizeof(temporary),
							"denormalized %f: target (prop 0x%08X center %f %f %f)",
							magnitude,
							actor->target.target_prop_index,
							state->center_of_mass.x,
							state->center_of_mass.y,
							state->center_of_mass.z);
					}
					else
					{
						csnzprintf(
							temporary,
							sizeof(temporary),
							"denormalized %f: target (none)",
							magnitude);
					}
					break;

				case _direction_specification_prop:
				{
					prop_ref_datum *prop_ref = (prop_ref_datum *)datum_try_and_get(prop_ref_data, specification->prop_index);

					csnzprintf(
						temporary,
						sizeof(temporary),
						"denormalized %f: prop 0x%08X%s (actor 0x%08X / us 0x%08X)",
						magnitude,
						specification->prop_index,
						prop_ref == NULL ? " (invalid)" : "",
						prop_ref == NULL ? 0 : prop_ref->actor_index,
						actor_index);
					break;
				}

				case _direction_specification_point:
					csnzprintf(
						temporary,
						sizeof(temporary),
						"denormalized %f: point (%f %f %f)",
						magnitude,
						specification->point.x,
						specification->point.y,
						specification->point.z);
					break;

				case _direction_specification_vector:
					csnzprintf(
						temporary,
						sizeof(temporary),
						"denormalized %f: vector (%f %f %f)",
						magnitude,
						specification->vector.i,
						specification->vector.j,
						specification->vector.k);
					break;

				case _direction_specification_danger:
					if (actor->danger_zone.danger_type > _actor_danger_zone_none)
					{
						csnzprintf(
							temporary,
							sizeof(temporary),
							"denormalized %f: danger (%f %f %f)",
							magnitude,
							actor->danger_zone.position.x,
							actor->danger_zone.position.y,
							actor->danger_zone.position.z);
					}
					else
					{
						csnzprintf(
							temporary,
							sizeof(temporary),
							"denormalized %f: danger (none)",
							magnitude);
					}
					break;

				case _direction_specification_object:
					csnzprintf(
						temporary,
						sizeof(temporary),
						"denormalized %f: object (0x%08X)",
						magnitude,
						specification->object_index);
					break;

				default:
					csnzprintf(
						temporary,
						sizeof(temporary),
						"denormalized %f: <error> (type %d)",
						magnitude,
						specification->type);
					break;
			}

			match_vwarn(THIS_FILE, 525, false, temporary);
		}

		match_assert_valid_real_normal3d(THIS_FILE, 528, direction);
	}
#endif

	return success;
}

void actor_looking_test_validity(
	long actor_index,
	real_vector3d *direction,
	bool *valid_aim,
	bool *valid_look)
{
	actor_datum *actor = actor_get(actor_index);
	character_look_properties *look_properties = character_definition_look_properties_get(actor->meta.character_definition_index);
	real look_delta_angles[2];

	*valid_aim = actor_look_valid_aim_vector(match_assert_return(THIS_FILE, 602, look_properties)->runtime_maximum_aiming_deviation_cosine.yaw, &actor->input.facing_vector, direction, actor->state.flying);

	if (actor->state.mode == _actor_mode_combat)
	{
		look_delta_angles[0] = cosine(look_properties->combat_looking_delta_angles[0]);
		look_delta_angles[1] = cosine(look_properties->combat_looking_delta_angles[1]);
	}
	else
	{
		look_delta_angles[0] = cosine(look_properties->noncombat_looking_delta_angles[0]);
		look_delta_angles[1] = cosine(look_properties->noncombat_looking_delta_angles[1]);
	}

	*valid_look = actor_look_valid_look_vector(look_properties->runtime_maximum_looking_deviation_cosine.yaw, look_delta_angles, &actor->input.facing_vector, &actor->input.aiming_vector, direction);
}

static bool actor_look_valid_aim_vector(
	real yaw_deviation,
	real_vector3d *facing_vector,
	real_vector3d *attempted_aiming_vector,
	bool flying)
{
	bool valid = false;

	if (flying)
	{
		valid = dot_product3d(facing_vector, attempted_aiming_vector) > yaw_deviation;
	}
	else
	{
		real_vector2d looking_vector2d;
		real_vector2d facing_vector2d;

		looking_vector2d = *(real_vector2d *)attempted_aiming_vector;
		facing_vector2d = *(real_vector2d *)facing_vector;

		if (normalize2d(&looking_vector2d) > 0.0f &&
			normalize2d(&facing_vector2d) > 0.0f &&
			dot_product2d(&looking_vector2d, &facing_vector2d) > yaw_deviation)
		{
			valid = true;
		}
	}

	return valid;
}

static bool actor_look_valid_look_vector(
	real yaw_deviation,
	real *look_delta_deviations,
	real_vector3d *facing_vector,
	real_vector3d *aiming_vector,
	real_vector3d *attempted_looking_vector)
{
	real_vector2d looking_vector2d = *(real_vector2d *)attempted_looking_vector;
	real_vector2d aiming_vector2d = *(real_vector2d *)aiming_vector;
	bool valid = false;

	if (normalize2d(&looking_vector2d) > 0.0f &&
		dot_product2d(&looking_vector2d, (real_vector2d *)facing_vector) > yaw_deviation &&
		normalize2d(&aiming_vector2d) > 0.0f)
	{
		bool right = cross_product2d(&looking_vector2d, &aiming_vector2d) > 0.0f;

		if (dot_product2d(&looking_vector2d, &aiming_vector2d) > look_delta_deviations[right])
		{
			valid = true;
		}
	}

	return valid;
}

bool actor_get_looking_bounds(
	long actor_index,
	real *look_yaw_deviation,
	real *aim_yaw_deviation,
	real *look_aim_delta_left,
	real *look_aim_delta_right)
{
	bool result = false;
	actor_datum *actor = actor_get(actor_index);
	character_look_properties *look_properties = character_definition_look_properties_get(actor->meta.character_definition_index);

	if (look_properties != NULL)
	{
		result = true;
		*aim_yaw_deviation = look_properties->runtime_maximum_aiming_deviation_cosine.yaw;

		if (actor->input.driver)
		{
			object_datum *vehicle = (object_datum *)object_get_and_verify_type(actor->input.root_vehicle_index, _object_mask_vehicle);
			character_vehicle_properties *vehicle_properties = character_vehicle_properties_get(actor_index, vehicle->definition_index);

			if (vehicle_properties != NULL)
			{
				*aim_yaw_deviation = cosine(vehicle_properties->ai_aim_deviation_yaw);
			}
		}
		else if (actor->input.passenger)
		{
			unit_datum *actor_unit = unit_get(actor->meta.unit_index);

			match_assert(THIS_FILE, 898, actor->meta.unit_index != NONE);

			if (actor_unit->unit.parent_seat_index != NONE)
			{
				unit_datum *vehicle_unit = unit_get(actor_unit->object.parent_object_index);
				unit_definition *vehicle_unit_definition = unit_definition_get(vehicle_unit->definition_index);
				unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 903, vehicle_unit_definition)->unit.seats, actor_unit->unit.parent_seat_index, unit_seat);

				*aim_yaw_deviation = cosine(MAX(-match_assert_return(THIS_FILE, 905, seat)->yaw_minimum, seat->yaw_maximum));
			}
		}

		*look_yaw_deviation = look_properties->runtime_maximum_looking_deviation_cosine.yaw;

		if (actor->state.mode == _actor_mode_combat)
		{
			*look_aim_delta_left = cosine(look_properties->combat_looking_delta_angles[0]);
			*look_aim_delta_right = cosine(look_properties->combat_looking_delta_angles[1]);
		}
		else
		{
			*look_aim_delta_left = cosine(look_properties->noncombat_looking_delta_angles[0]);
			*look_aim_delta_right = cosine(look_properties->noncombat_looking_delta_angles[1]);
		}
	}

	return result;
}

void reset_idle_timers(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	short ticks = (short)game_seconds_to_ticks_round(1.0f);

	actor->control.idle_major_timer = ticks;
	actor->control.idle_minor_timer = ticks;
	actor->control.idle_major_direction.type = _direction_specification_vector;
	actor->control.idle_major_direction.vector = actor->input.facing_vector;
	actor->control.idle_minor_direction.type = _direction_specification_vector;
	actor->control.idle_minor_direction.vector = actor->input.facing_vector;
}

void advance_idle_timers(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);

	actor->control.idle_major_timer = (long)MAX((real)(actor->control.idle_major_timer - 1), 0.0f);
	actor->control.idle_minor_timer = (long)MAX((real)(actor->control.idle_minor_timer - 1), 0.0f);
}

bool find_new_random_vector(
	long actor_index,
	bool major,
	bool aiming,
	direction_specification *direction)
{
	bool success = false;
	bool object_found = false;
	actor_datum *actor = actor_get(actor_index);

	if (object_found)
	{
		success = true;
	}
	else
	{
		real_vector3d base_vector;
		real yaw_min = 0.0f;
		real yaw_max = 0.0f;
		real pitch_min = 0.0f;
		real pitch_max = 0.0f;
		real bounds_modifier = 1.0f;
		character_look_properties *look_properties = character_definition_look_properties_get(actor->meta.character_definition_index);

		if (look_properties == NULL)
		{
		}
		else
		{
			if (actor->input.vehicle_driver_type > _actor_vehicle_driver_unknown)
			{
				bounds_modifier = 0.6f;
			}

			if (aiming)
			{
				base_vector = actor->input.facing_vector;
				base_vector.k = 0.0f;
				if (normalize3d(&base_vector) == 0.0f)
				{
					base_vector = *global_forward3d;
				}

				yaw_min = -look_properties->maximum_aiming_deviation.yaw * bounds_modifier;
				yaw_max = look_properties->maximum_aiming_deviation.yaw * bounds_modifier;
				pitch_min = MAX(-k_major_axis_aim_pitch_deviation, -look_properties->maximum_aiming_deviation.pitch * bounds_modifier);
				pitch_max = MIN(k_major_axis_aim_pitch_deviation, look_properties->maximum_aiming_deviation.pitch * bounds_modifier);
			}
			else
			{
				if (major)
				{
					base_vector = actor->control.desired_aiming_vector;
				}
				else if (!actor_look_decode_direction(actor_index, &actor->control.idle_major_direction, false, &base_vector, NULL, NULL))
				{
					base_vector = actor->input.facing_vector;
				}

				real_vector3d planar_direction = base_vector;
				planar_direction.k = 0.0f;

				if (normalize3d(&planar_direction) != 0.0f)
				{
					real_vector3d planar_aiming = actor->control.desired_aiming_vector;
					planar_aiming.k = 0.0f;

					if (normalize3d(&planar_aiming) != 0.0f)
					{
						real *look_delta_angles = actor->state.mode == _actor_mode_combat ?
							look_properties->combat_looking_delta_angles :
							look_properties->noncombat_looking_delta_angles;

						if (major)
						{
							yaw_min = -look_delta_angles[0];
							yaw_max = look_delta_angles[1];
							pitch_min = -10.0f * k_degrees_to_radians;
							pitch_max = 10.0f * k_degrees_to_radians;
						}
						else
						{
							real aim_yaw = signed_angle_between_vectors2d((real_vector2d *)&planar_aiming, (real_vector2d *)&planar_direction);
							real aim_pitch = dot_product3d(&planar_direction, &base_vector);

							aim_pitch = PIN(aim_pitch, -1.0f, 1.0f);
							aim_pitch = arccosine(aim_pitch);

							if (base_vector.k < 0.0f)
							{
								aim_pitch = -aim_pitch;
							}

							yaw_min = aim_yaw - k_minor_axis_look_yaw_deviation;
							yaw_max = aim_yaw + k_minor_axis_look_yaw_deviation;
							pitch_min = aim_pitch - k_minor_axis_look_pitch_deviation;
							pitch_max = aim_pitch + k_minor_axis_look_pitch_deviation;

							/* an original bug: both sides are limited by [0], the delta angle to the left; [1], to the right, is not used */
							yaw_min = MAX(yaw_min, -look_delta_angles[0] * bounds_modifier);
							yaw_max = MIN(yaw_max, look_delta_angles[0] * bounds_modifier);
							pitch_min = MAX(pitch_min, -10.0f * k_degrees_to_radians * bounds_modifier);
							pitch_max = MIN(pitch_max, 10.0f * k_degrees_to_radians * bounds_modifier);

							yaw_min -= aim_yaw;
							yaw_max -= aim_yaw;
							pitch_min -= aim_pitch;
							pitch_max -= aim_pitch;
						}
					}
				}
			}

			direction->type = _direction_specification_vector;
			success = actor_look_find_random_vector(&actor->input.position.head_position, &base_vector, true, yaw_min, yaw_max, pitch_min, pitch_max, &direction->vector);
		}
	}

	if (!success)
	{
		direction->type = _direction_specification_vector;
		direction->vector = actor->input.facing_vector;
	}

	return success;
}

static bool actor_look_find_random_vector(
	real_point3d const *center_point,
	real_vector3d const *base_vector,
	bool avoid_obstructions,
	real yaw_min,
	real yaw_max,
	real pitch_min,
	real pitch_max,
	real_vector3d *result_vector)
{
	real_vector3d pitch_axis;
	bool success = false;
	real_vector3d best_random_vector = *global_forward3d;
	real best_t = 0.0f;
	bool valid_vector = false;
	short ray_cast_count;

	set_real_vector3d(&pitch_axis, -base_vector->j, base_vector->i, 0.0f);

	if (normalize3d(&pitch_axis) == 0.0f)
	{
		pitch_axis = *global_left3d;
	}

	for (ray_cast_count = 0; ray_cast_count < 10; ray_cast_count++)
	{
		real_vector3d random_vector;
		real random_yaw;
		real random_pitch;

		valid_vector = true;
		random_yaw = (_real_random_range(get_random_seed_address(), "ai-look-yaw", THIS_FILE, 816, yaw_min, yaw_max));
		random_pitch = (_real_random_range(get_random_seed_address(), "ai-look-pitch", THIS_FILE, 817, pitch_min, pitch_max));
		random_vector = *base_vector;
		rotate_vector_about_axis(&random_vector, &pitch_axis, sine(random_pitch), cosine(random_pitch));
		rotate_vector_about_axis(&random_vector, global_up3d, sine(random_yaw), cosine(random_yaw));

		if (avoid_obstructions)
		{
			collision_result result;
			real_vector3d test_vector;

			ai_profile.meters[_ai_meter_collision_vector].current_count += 1;
			collision_log_begin_user(THIS_FILE, 831, _collision_user_ai_look);
			scale_vector3d(&random_vector, 3.0f, &test_vector);
			valid_vector = !collision_test_vector(k_trivial_obstruction_collision_flags, center_point, &test_vector, NONE, NONE, &result);
			collision_log_end_user(THIS_FILE, 835);

			if (valid_vector)
			{
				match_assert(THIS_FILE, 840, result_vector);

				normalize3d(&random_vector);
				*result_vector = random_vector;
				success = true;
				break;
			}

			if (result.t > best_t)
			{
				best_t = result.t;
				best_random_vector = random_vector;
			}
		}
	}

	if (!valid_vector && best_t > 0.0f)
	{
		match_assert(THIS_FILE, 856, result_vector);

		normalize3d(&best_random_vector);
		*result_vector = best_random_vector;
		success = true;
	}

	return success;
}

bool valid_idle_vector(
	long actor_index,
	bool aiming,
	direction_specification *direction)
{
	bool result = true;
	actor_datum *actor = actor_get(actor_index);
	character_look_properties *look_properties = character_definition_look_properties_get(actor->meta.character_definition_index);

	if (actor->control.free_facing_vector)
	{
		result = true;
	}
	else if (look_properties != NULL)
	{
		real_vector3d direction_vector;

		if (actor_look_decode_direction(actor_index, direction, aiming, &direction_vector, NULL, NULL))
		{
			real_vector3d facing_vector = actor->input.facing_vector;
			facing_vector.k = 0.0f;

			real_vector3d direction2d = direction_vector;
			direction2d.k = 0.0f;

			if (normalize3d(&direction2d) != 0.0f && normalize3d(&facing_vector) != 0.0f)
			{
				real pitch = dot_product3d(&direction2d, &direction_vector);

				pitch = PIN(pitch, -1.0f, 1.0f);
				pitch = arccosine(pitch);

				if (direction_vector.k < 0.0f)
				{
					pitch = -pitch;
				}

				real yaw = signed_angle_between_vectors2d((real_vector2d *)&facing_vector, (real_vector2d *)&direction2d);

				if (aiming)
				{
					if (fabs(yaw) > look_properties->maximum_aiming_deviation.yaw + 0.01)
					{
						result = false;
					}
					else if (fabs(pitch) > look_properties->maximum_aiming_deviation.pitch + 0.01)
					{
						result = false;
					}
				}
				else
				{
					if (fabs(yaw) > look_properties->maximum_looking_deviation.yaw + 0.01)
					{
						result = false;
					}
					else if (fabs(pitch) > look_properties->maximum_looking_deviation.pitch + 0.01)
					{
						result = false;
					}
				}
			}
		}
	}

	return result;
}

bool test_stupid_aiming_direction(
	long actor_index,
	direction_specification *direction)
{
	bool modified = false;
	actor_datum *actor = actor_get(actor_index);
	pathfinding_data *pf_data = global_pathfinding_data_get();

	if (actor->input.root_vehicle_index == NONE && !actor->state.flying && !actor->input.in_midair)
	{
		actor_find_pathfinding_location(actor_index);

		if (actor->input.pathfinding_sector_index != NONE)
		{
			path_collision_result collision_result;
			real_vector3d test_vector = actor->input.facing_vector;

			test_vector.k = 0.0f;

			if (normalize3d(&test_vector) > 0.0f)
			{
				ai_reference_frame_inverse_transform_vector(actor->input.pathfinding_point.reference_frame, &test_vector, &test_vector);
				pathfinding_test_ray2d(pf_data, &actor->input.pathfinding_point.point, actor->input.pathfinding_sector_index, NONE, &test_vector, 1.25f, &collision_result);

				if (collision_result.collision)
				{
					short best_direction = NONE;
					real_vector3d directions[8];
					real best_weight = 0.0f;

					for (short ray_index = 0; ray_index < (short)NUMBEROF(directions); ray_index++)
					{
						real angle = ray_index * (2.0f * _pi) / (real)NUMBEROF(directions);
						real weight = 1.0f;

						/* an original bug: this should be test_vector; facing_vector is not in the reference frame of the pathfinding point,
							so on a moving object the rays go in the wrong directions */
						directions[ray_index] = actor->input.facing_vector;
						rotate_vector_about_axis(&directions[ray_index], global_up3d, sine(angle), cosine(angle));
						pathfinding_test_ray2d(pf_data, &actor->input.pathfinding_point.point, actor->input.pathfinding_sector_index, NONE, &directions[ray_index], 5.0f, &collision_result);

						if (collision_result.collision)
						{
							weight *= collision_result.t / 5.0f;
						}

						weight *= FLOOR(dot_product3d(&directions[ray_index], &test_vector), 0.6f);

						if (weight > best_weight)
						{
							best_weight = weight;
							best_direction = ray_index;
						}
					}

					if (best_direction != NONE && dot_product3d(&directions[best_direction], &test_vector) < 0.7f)
					{
						ai_reference_frame_transform_vector(actor->input.pathfinding_point.reference_frame, &directions[best_direction], &directions[best_direction]);
						direction->type = _direction_specification_vector;
						direction->vector = directions[best_direction];
						modified = true;
					}
				}
			}
		}
	}

	return modified;
}

void actor_look_update(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	bool found_idle_vector = false;
	bool allow_automatic_cornering_exit = false;
	bool gaze_point_valid = false;
	real_point3d gaze_point;
	c_enum<e_unit_posture, short, _unit_posture_none, k_unit_posture_count> posture = unit_action_get_current_posture(actor->meta.unit_index);

	advance_idle_timers(actor_index);
	actor->control.desired_aiming_vector = actor->input.facing_vector;
	actor->control.desired_looking_vector = actor->input.facing_vector;

	{
		bool allow_clipped_aiming = false;
		real look_yaw_deviation;
		real look_delta_deviations[2];
		real aim_yaw_deviation;

		if (actor_get_looking_bounds(actor_index, &look_yaw_deviation, &aim_yaw_deviation, &look_delta_deviations[0], &look_delta_deviations[1]))
		{
			{
				bool aim_success = false;
				real_vector3d aim_vector;

				if (posture == _unit_posture_wall_lean)
				{
					object_marker marker;

					if (object_get_markers_by_string_id(actor->meta.unit_index, _string_id_head, &marker, 1) > 0)
					{
						aim_vector = marker.matrix.forward;
						aim_vector.k = 0.0f;
						aim_success = normalize3d(&aim_vector) > 0.0f;
						aim_yaw_deviation = -1.0f;
					}
				}
				else if (actor_combat_currently_firing_burst(actor_index) && !actor->orders.combat.abort_burst)
				{
					aim_vector = actor->control.current_fire_target_aim_vector;
					aim_success = normalize3d(&aim_vector) > 0.0f;
				}
				else if (actor->state.mode < _actor_mode_combat &&
					actor->control.glance_timer > 0 &&
					(actor->orders.look.aim_type < _aim_type_facing_fixed || actor->control.glance_priority >= _glance_priority_aim))
				{
					if (actor_look_decode_direction(actor_index, &actor->control.glance_direction, true, &aim_vector, NULL, NULL))
					{
						aim_success = true;
						allow_clipped_aiming = true;
					}
				}
				else
				{
					switch (actor->orders.look.aim_type)
					{
						case _aim_type_none:
							if (actor->state.mode >= _actor_mode_combat && actor->control.moving)
							{
								direction_specification movement_direction;

								movement_direction.type = _direction_specification_movement;
								if (actor_look_decode_direction(actor_index, &movement_direction, true, &aim_vector, NULL, NULL))
								{
									aim_success = true;
									allow_clipped_aiming = true;
								}
							}
							/* fall through */

						case _aim_type_idle:
							if (allow_idle_looking(actor_index, true) && generate_idle_vector(actor_index, false, true, &aim_vector))
							{
								found_idle_vector = true;
								aim_success = true;
							}
							break;

						case _aim_type_default:
						case _aim_type_facing:
						case _aim_type_facing_fixed:
							if (actor_look_decode_direction(actor_index, &actor->orders.look.aim_direction, true, &aim_vector, NULL, NULL))
							{
								aim_success = true;
								if (posture == _unit_posture_wall_lean_open)
								{
									allow_automatic_cornering_exit = true;
									aim_yaw_deviation = 0.70710677f;
								}
							}
							break;
					}
				}

				if (aim_success && (actor->control.free_facing_vector || allow_clipped_aiming || actor_look_valid_aim_vector(aim_yaw_deviation, &actor->input.facing_vector, &aim_vector, actor->state.flying)))
				{
					actor->control.desired_aiming_vector = aim_vector;
					actor->control.aiming_succeeded = true;
				}
				else if (allow_automatic_cornering_exit)
				{
					if (!unit_is_busy(actor->meta.unit_index))
					{
						unit_action_submit(actor->meta.unit_index, _unit_action_posture_exit);
					}
					actor->control.desired_aiming_vector = aim_vector;
					actor->control.aiming_succeeded = true;
				}
				else
				{
					actor->control.desired_aiming_vector = actor->control.desired_facing_vector;
					actor->control.aiming_succeeded = false;
				}
			}

			{
				bool look_success = false;
				real_vector3d look_vector;

				if (posture == _unit_posture_wall_lean)
				{
					look_vector = actor->control.desired_aiming_vector;
					look_success = true;
				}
				else if (actor->control.glance_timer > 0 &&
					(actor->orders.look.aim_type < _aim_type_facing_fixed || actor->control.glance_priority >= _glance_priority_aim))
				{
					if (actor_look_decode_direction(actor_index, &actor->control.glance_direction, false, &look_vector, &gaze_point_valid, &gaze_point))
					{
						look_success = true;
					}
				}
				else
				{
					switch (actor->orders.look.look_type)
					{
						case _look_type_none:
						case _look_type_idle:
							if (actor->orders.look.aim_type >= _aim_type_facing_fixed ||
								actor->situation.highest_prop_class >= _prop_class_uninspected_orphan ||
								(actor->state.mode >= _actor_mode_combat && actor->control.moving) ||
								!allow_idle_looking(actor_index, false))
							{
								look_vector = actor->control.desired_aiming_vector;
								look_success = true;
							}
							else if (found_idle_vector && actor->state.combat_status >= _actor_combat_status_active)
							{
								look_vector = actor->control.desired_aiming_vector;
								look_success = true;
							}
							else if (generate_idle_vector(actor_index, true, false, &look_vector))
							{
								found_idle_vector = true;
								look_success = true;
							}
							break;

						case _look_type_default:
							if (actor_look_decode_direction(actor_index, &actor->orders.look.look_direction, false, &look_vector, &gaze_point_valid, &gaze_point))
							{
								look_success = true;
							}
							break;
					}
				}

				if (look_success)
				{
					actor->control.desired_looking_vector = look_vector;
				}
				else
				{
					actor->control.desired_looking_vector = actor->input.facing_vector;
				}
			}

			if (!found_idle_vector)
			{
				reset_idle_timers(actor_index);
			}

			if (actor->control.free_facing_vector)
			{
				actor->control.desired_facing_vector = actor->control.desired_aiming_vector;
				actor->control.free_facing_vector = false;
			}
		}
	}

	if (!actor->state.flying)
	{
		actor->control.desired_facing_vector.k = 0.0f;
		if (normalize3d(&actor->control.desired_facing_vector) == 0.0f)
		{
			actor->control.desired_facing_vector = actor->input.facing_vector;
			match_assert_valid_real_normal2d(THIS_FILE, 1676, (real_vector2d *)&actor->control.desired_facing_vector);
		}
	}

	if (actor->control.glance_timer > 0)
	{
		actor->control.glance_timer--;
		if (actor->control.glance_timer <= 0)
		{
			actor->control.glance_priority = _glance_priority_look;
		}
	}

	if (actor->control.aiming_succeeded &&
		!unit_is_busy(actor->meta.unit_index) &&
		!actor_path_executing(actor_index) &&
		posture == _unit_posture_perch)
	{
		string_id mode;
		string_id state;

		if (unit_animation_get_seat_and_state(actor->meta.unit_index, &mode, &state))
		{
			bool valid_mode = false;
			bool facing_left;

			switch (mode)
			{
				case _string_id_perch_wall_left:
					facing_left = true;
					valid_mode = true;
					break;

				case _string_id_perch_wall_right:
					facing_left = false;
					valid_mode = true;
					break;
			}

			if (valid_mode)
			{
				real_vector2d aiming_vector2d = *(real_vector2d *)&actor->control.desired_aiming_vector;
				real_vector2d facing_vector2d = *(real_vector2d *)&actor->input.facing_vector;

				if (normalize2d(&aiming_vector2d) > 0.0f && normalize2d(&facing_vector2d) > 0.0f)
				{
					real angle = signed_angle_between_vectors2d(&facing_vector2d, &aiming_vector2d);
					bool face_left = angle > 0.0f;

					if (face_left != facing_left && abs(angle) > k_degrees_to_radians * 20.0f)
					{
						unit_action_request request;

						request.type = _unit_action_perch;
						request.perch.perch_type = face_left ? _perch_action_perch_left : _perch_action_perch_right;
						object_get_origin(actor->meta.unit_index, &request.perch.point);
						request.perch.alignment = actor->input.facing_vector;
						unit_action_submit(actor->meta.unit_index, &request);
					}
				}
			}
		}
	}

	if (actor->control.emotion_ticks > 0)
	{
		actor->control.emotion_ticks--;
		if (actor->control.emotion_ticks <= 0)
		{
			unit_set_emotional_state(actor->meta.unit_index, NONE, 1.0f, 2.5f);
		}
	}

	actor->output.facing_vector = actor->control.desired_facing_vector;
	actor->output.aiming_vector = actor->control.desired_aiming_vector;
	actor->output.looking_vector = actor->control.desired_looking_vector;
	actor_unit_control_exact_facing(actor_index, actor->control.face_exactly);

	if (gaze_point_valid)
	{
		SET_BIT(actor->output.control_flags, _unit_control_gaze_bit, true);
		actor->output.gaze_position = gaze_point;
	}

	match_assert_valid_real_normal3d(THIS_FILE, 1770, &actor->control.desired_facing_vector);
	if (!actor->state.flying)
	{
		match_assert_valid_real_normal2d(THIS_FILE, 1773, (real_vector2d *)&actor->control.desired_facing_vector);
	}
	match_assert_valid_real_normal3d(THIS_FILE, 1775, &actor->control.desired_aiming_vector);
	match_assert_valid_real_normal3d(THIS_FILE, 1776, &actor->control.desired_looking_vector);

	if (actor->state.combat_status >= _actor_combat_status_alert)
	{
		actor->output.aiming_speed = _unit_aiming_speed_alert;
	}
	else
	{
		actor->output.aiming_speed = _unit_aiming_speed_casual;
	}
}

static bool generate_idle_vector(
	long actor_index,
	bool generate_minor_axis,
	bool aiming,
	real_vector3d *result_vector)
{
	bool result = false;
	actor_datum *actor = actor_get(actor_index);

	if (aiming && actor->control.free_facing_vector && actor->meta.pathfinding_timeslice)
	{
		result = test_stupid_aiming_direction(actor_index, &actor->control.idle_major_direction);
		if (result)
		{
			actor->control.idle_major_timer = idle_time_get(actor_index, true, aiming);
			actor->control.idle_minor_timer = idle_time_get(actor_index, false, aiming);
			actor->control.idle_minor_direction = actor->control.idle_major_direction;
			actor->control.face_exactly = true;
		}
	}

	if (!result)
	{
		if (actor->control.idle_major_timer == 0 || !valid_idle_vector(actor_index, aiming, &actor->control.idle_major_direction))
		{
			if (aiming &&
				_random_boolean(get_random_seed_address(), "aiming-major-axis-adopt-minor-direction", THIS_FILE, 1363) &&
				actor->control.idle_minor_timer > game_seconds_integer_to_ticks(1) &&
				valid_idle_vector(actor_index, aiming, &actor->control.idle_minor_direction))
			{
				actor->control.idle_major_direction = actor->control.idle_minor_direction;
			}
			else
			{
				find_new_random_vector(actor_index, true, aiming, &actor->control.idle_major_direction);
			}

			actor->control.idle_major_timer = idle_time_get(actor_index, true, aiming);
			actor->control.idle_minor_timer = idle_time_get(actor_index, false, aiming);
			actor->control.idle_minor_direction = actor->control.idle_major_direction;
		}

		if (generate_minor_axis && (actor->control.idle_minor_timer == 0 || !valid_idle_vector(actor_index, aiming, &actor->control.idle_minor_direction)))
		{
			find_new_random_vector(actor_index, false, aiming, &actor->control.idle_minor_direction);
			actor->control.idle_minor_timer = idle_time_get(actor_index, false, aiming);
		}
	}

	if (generate_minor_axis)
	{
		result = actor_look_decode_direction(actor_index, &actor->control.idle_minor_direction, aiming, result_vector, NULL, NULL);
	}
	else
	{
		result = actor_look_decode_direction(actor_index, &actor->control.idle_major_direction, aiming, result_vector, NULL, NULL);
	}

	if (!result)
	{
		*result_vector = actor->input.facing_vector;
	}

	return true;
}

static long idle_time_get(
	long actor_index,
	bool major,
	bool aiming)
{
	actor_datum *actor = actor_get(actor_index);
	long result = game_seconds_integer_to_ticks(3);
	character_look_properties *look_properties = character_definition_look_properties_get(actor->meta.character_definition_index);

	if (look_properties != NULL)
	{
		real min;
		real max;

		if (actor->state.combat_status >= _actor_combat_status_alert)
		{
			if (aiming)
			{
				min = look_properties->combat_aiming_times[0];
				max = look_properties->combat_aiming_times[1];
			}
			else
			{
				min = look_properties->combat_looking_times[0];
				max = look_properties->combat_looking_times[1];
			}
		}
		else
		{
			if (aiming)
			{
				min = look_properties->noncombat_aiming_times[0];
				max = look_properties->noncombat_aiming_times[1];
			}
			else
			{
				min = look_properties->noncombat_looking_times[0];
				max = look_properties->noncombat_looking_times[1];
			}
		}

		if (major)
		{
			min *= 1.5f;
			max *= 1.5f;
		}

		real look_time = _real_random_range(get_random_seed_address(), "ai-look-time", THIS_FILE, 1221, min, max);
		result = game_seconds_to_ticks_round(look_time);
	}

	return result;
}

static bool allow_idle_looking(
	long actor_index,
	bool aiming)
{
	actor_datum *actor = actor_get(actor_index);
	object_datum *unit = (object_datum *)object_get_and_verify_type(actor->meta.unit_index, _object_mask_unit);
	bool result = true;

	if (actor->input.in_midair ||
		(unit->object.object_identifier.get_type() == _object_type_biped &&
			biped_get_movement_type(actor->meta.unit_index) == c_character_physics_component::_mode_climbing))
	{
		result = false;
	}
	else if (actor->state.mode >= _actor_mode_combat && actor->control.moving)
	{
		result = false;
	}
	else if (unit_is_busy(actor->meta.unit_index))
	{
		result = false;
	}

	return result;
}

bool aiming_at_target(
	long actor_index)
{
	bool result = false;
	actor_datum *actor = actor_get(actor_index);

	if (actor->control.aiming_succeeded &&
		actor->orders.look.aim_type >= _aim_type_default &&
		(actor->orders.look.aim_direction.type == _direction_specification_target ||
			(actor->orders.look.aim_direction.type == _direction_specification_prop &&
				actor->orders.look.aim_direction.prop_index == actor->target.target_prop_index)))
	{
		result = true;
	}

	return result;
}

bool looking_at_target(
	long actor_index)
{
	bool result = false;
	actor_datum *actor = actor_get(actor_index);

	if (actor->orders.look.look_type == _look_type_none)
	{
		if (actor->state.combat_status >= _actor_combat_status_active)
		{
			result = aiming_at_target(actor_index);
		}
	}
	else if (actor->orders.look.look_type == _look_type_default &&
		(actor->orders.look.look_direction.type == _direction_specification_target ||
			(actor->orders.look.look_direction.type == _direction_specification_prop &&
				actor->orders.look.look_direction.prop_index == actor->target.target_prop_index)))
	{
		result = true;
	}

	return result;
}
