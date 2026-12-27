/* ---------- headers */

#include <stdio.h>

#include "cseries/cseries.h"
#include "ai/actor_combat.h"
#include "ai/actor_looking.h"
#include "ai/actor_moving.h"
#include "ai/actor_structures.h"
#include "ai/actors.h"
#include "ai/ai_profile.h"
#include "ai/character_definitions.h"
#include "ai/props.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "units/unit_control.h"
#include "cache/cache_files.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\actor_looking.cpp"

static real const k_degrees_to_radians = _pi / 180.0f;

/* ---------- prototypes */

static bool actor_look_valid_aim_vector(real yaw_deviation, real_vector3d *facing_vector, real_vector3d *attempted_aiming_vector);
static bool actor_look_valid_look_vector(real yaw_deviation, real *look_delta_deviations, real_vector3d *facing_vector, real_vector3d *aiming_vector, real_vector3d *attempted_looking_vector);
static bool actor_look_find_random_vector(real_point3d const *center_point, real_vector3d const *base_vector, bool avoid_obstructions, real yaw_min, real yaw_max, real pitch_min, real pitch_max, real_vector3d *result_vector);

/* ---------- code */

void actor_look_affect_movement(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);

	if (actor->orders.look.aim_direction.type == _direction_specification_movement && !actor_path_has_path(actor_index))
	{
		actor->orders.look.aim_type = _aim_type_none;
	}

	if (actor->orders.look.aim_type >= _aim_type_facing &&
		actor_look_decode_direction(actor_index, &actor->orders.look.aim_direction, &actor->control.moving_forced_aim_direction))
	{
		actor->control.moving_forced_by_aiming = true;
	}
	else
	{
		actor->control.moving_forced_by_aiming = false;
	}
}

bool actor_look_secondary(long actor_index, short type, short priority, direction_specification *direction)
{
	bool success = true;

	return success;
}

void actor_look_secondary_stop(long actor_index)
{
}

real actor_look_compute_prop_interest(long actor_index, long prop_ref_index)
{
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *prop_ref = prop_ref_get(prop_ref_index);
	prop_state *prop_state = prop_state_get(prop_ref);
	real interest;
	prop_view *view = prop_view_get(prop_ref);

	interest = 0.0f;

	if (prop_ref->status >= _prop_status_acknowledged && prop_ref->status <= _prop_status_becoming_orphaned)
	{
		if (prop_state->dead)
		{
			interest = prop_state->dead_ticks < 210 ? 1.8f : 0.4f;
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

	if (prop_ref->object_index == actor->input.vehicle_index || prop_state->vehicle_index == actor->input.vehicle_index)
	{
		interest = 0.0f;
	}

	real modifier = prop_state->vehicle_index != NONE ? 1.5f : 1.0f;

	if (view)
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

	if (view)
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

bool actor_look_decode_direction(long actor_index, direction_specification *specification, real_vector3d *direction)
{
	actor_datum *actor = actor_get(actor_index);
	bool success = false;

	match_assert(THIS_FILE, 405, specification);
	match_assert(THIS_FILE, 406, direction);

	switch (specification->type)
	{
		case _direction_specification_movement:
			if (actor->control.moving)
			{
				*direction = actor->control.moving_towards_vector;
				success = normalize3d(direction) > 0.0f;
			}
			break;

		case _direction_specification_target:
			if (actor->target.target_prop_index != NONE)
			{
				prop_state *state = prop_state_get(actor->target.target_prop_index);

				vector_from_points3d(&actor->input.position.head_position, &state->center_of_mass, direction);
				success = normalize3d(direction) > 0.0f;
			}
			break;

		case _direction_specification_prop:
		{
			prop_ref_datum *prop_ref = PROP_REF_TRY_AND_GET(specification->prop_index);

			if (prop_ref)
			{
				prop_state *state = prop_state_get(prop_ref);

				vector_from_points3d(&actor->input.position.head_position, &state->head_position, direction);
				success = normalize3d(direction) > 0.0f;
			}
			break;
		}

		case _direction_specification_point:
			vector_from_points3d(&actor->input.position.head_position, &specification->point, direction);
			success = normalize3d(direction) > 0.0f;
			break;

		case _direction_specification_vector:
			*direction = specification->vector;
			success = true;
			break;

		case _direction_specification_danger:
			if (actor->danger_zone.danger_type > _actor_danger_zone_none)
			{
				vector_from_points3d(&actor->input.position.head_position, &actor->danger_zone.position, direction);
				success = normalize3d(direction) > 0.0f;
			}
			break;

		case _direction_specification_object:
		{
			object_datum *object = object_try_and_get(specification->object_index);

			if (object)
			{
				real_point3d look_point;

				if (TEST_FLAG(_object_mask_unit, object->object.type))
				{
					unit_get_head_position(specification->object_index, &look_point);
				}
				else
				{
					object_get_origin(specification->object_index, &look_point);
				}

				vector_from_points3d(&actor->input.position.head_position, &look_point, direction);
				success = normalize3d(direction) > 0.0f;
			}
			break;
		}

		default:
			match_vassert(THIS_FILE, 507, false, NULL);
			break;
	}

	if (success)
	{
		real magnitude_squared = magnitude_squared3d(direction);

		if (!valid_realcmp(magnitude_squared, 1.0f))
		{
			real magnitude = square_root(magnitude_squared);

			switch (specification->type)
			{
				case _direction_specification_movement:
					sprintf(temporary, "denormalized moving vector");
					break;

				case _direction_specification_target:
					if (actor->control.fire_state == _actor_fire_state_bursting)
					{
						sprintf(
							temporary,
							"denormalized %f: target type %d (burst aim vector %f %f %f)",
							magnitude,
							actor->control.current_fire_target_type,
							actor->control.burst_aim_vector.i,
							actor->control.burst_aim_vector.j,
							actor->control.burst_aim_vector.k);
					}
					else if (actor->control.aiming_at_fire_target)
					{
						sprintf(
							temporary,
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

						sprintf(
							temporary,
							"denormalized %f: target (prop 0x%08X center %f %f %f)",
							magnitude,
							actor->target.target_prop_index,
							state->center_of_mass.x,
							state->center_of_mass.y,
							state->center_of_mass.z);
					}
					else
					{
						sprintf(temporary, "denormalized %f: target (none)", magnitude);
					}
					break;

				case _direction_specification_prop:
				{
					prop_ref_datum *prop_ref = PROP_REF_TRY_AND_GET(specification->prop_index);

					sprintf(
						temporary,
						"denormalized %f: prop 0x%08X%s (actor 0x%08X / us 0x%08X)",
						magnitude,
						specification->prop_index,
						prop_ref == NULL ? " (invalid)" : "",
						prop_ref == NULL ? 0 : prop_ref->actor_index,
						actor_index);
					break;
				}

				case _direction_specification_point:
					sprintf(
						temporary,
						"denormalized %f: point (%f %f %f)",
						magnitude,
						specification->point.x,
						specification->point.y,
						specification->point.z);
					break;

				case _direction_specification_vector:
					sprintf(
						temporary,
						"denormalized %f: vector (%f %f %f)",
						magnitude,
						specification->vector.i,
						specification->vector.j,
						specification->vector.k);
					break;

				case _direction_specification_danger:
					if (actor->danger_zone.danger_type > _actor_danger_zone_none)
					{
						sprintf(
							temporary,
							"denormalized %f: danger (%f %f %f)",
							magnitude,
							actor->danger_zone.position.x,
							actor->danger_zone.position.y,
							actor->danger_zone.position.z);
					}
					else
					{
						sprintf(temporary, "denormalized %f: danger (none)", magnitude);
					}
					break;

				case _direction_specification_object:
					sprintf(temporary, "denormalized %f: object (0x%08X)", magnitude, specification->object_index);
					break;

				default:
					sprintf(temporary, "denormalized %f: <error> (type %d)", magnitude, specification->type);
					break;
			}

			match_vwarn(THIS_FILE, 581, false, temporary);
		}

		match_assert_valid_real_normal3d(THIS_FILE, 584, direction);
	}

	return success;
}

void actor_looking_test_validity(long actor_index, real_vector3d *direction, bool *valid_aim, bool *valid_look)
{
	actor_datum *actor = actor_get(actor_index);
	character_look_properties *look_def = character_definition_look_properties_get(actor->meta.character_definition_index);
	real look_delta_angles[2];

	*valid_aim = actor_look_valid_aim_vector(look_def->runtime_maximum_aiming_deviation_cosine.yaw, &actor->input.facing_vector, direction);

	if (actor->state.mode == _actor_mode_combat)
	{
		look_delta_angles[0] = cosine(look_def->combat_looking_delta_angles[0]);
		look_delta_angles[1] = cosine(look_def->combat_looking_delta_angles[1]);
	}
	else
	{
		look_delta_angles[0] = cosine(look_def->noncombat_looking_delta_angles[0]);
		look_delta_angles[1] = cosine(look_def->noncombat_looking_delta_angles[1]);
	}

	*valid_look = actor_look_valid_look_vector(look_def->runtime_maximum_looking_deviation_cosine.yaw, look_delta_angles, &actor->input.facing_vector, &actor->input.aiming_vector, direction);
}

static bool actor_look_valid_aim_vector(real yaw_deviation, real_vector3d *facing_vector, real_vector3d *attempted_aiming_vector)
{
	real_vector2d looking_vector2d = *(real_vector2d *)attempted_aiming_vector;
	bool valid = false;

	if (normalize2d(&looking_vector2d) > 0.0f &&
		dot_product2d(&looking_vector2d, (real_vector2d *)facing_vector) > yaw_deviation)
	{
		valid = true;
	}

	return valid;
}

static bool actor_look_valid_look_vector(real yaw_deviation, real *look_delta_deviations, real_vector3d *facing_vector, real_vector3d *aiming_vector, real_vector3d *attempted_looking_vector)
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

bool actor_get_looking_bounds(long actor_index, real *look_yaw_deviation, real *aim_yaw_deviation, real *look_aim_delta_left, real *look_aim_delta_right)
{
	actor_datum *actor = actor_get(actor_index);
	character_look_properties *look_properties = character_definition_look_properties_get(actor->meta.character_definition_index);

	if (actor->input.vehicle_driver_type > _actor_vehicle_driver_none)
	{
		vehicle_datum *vehicle = vehicle_get(actor->input.vehicle_index);
		vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);

		*aim_yaw_deviation = cosine(vehicle_definition->vehicle.ai_aim_deviation_yaw);
	}
	else
	{
		*aim_yaw_deviation = look_properties->runtime_maximum_aiming_deviation_cosine.yaw;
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

	return true;
}

void reset_idle_timers(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);

	actor->control.idle_major_timer = 0;
	actor->control.idle_minor_timer = 0;
}

void advance_idle_timers(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);

	actor->control.idle_major_timer = (long)MAX((real)(actor->control.idle_major_timer - 1), 0.0f);
	actor->control.idle_minor_timer = (long)MAX((real)(actor->control.idle_minor_timer - 1), 0.0f);
}

bool find_new_random_vector(long actor_index, bool major, bool aiming, direction_specification *direction)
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
		character_look_properties *look_properties = character_definition_look_properties_get(actor->meta.character_definition_index);

		if (look_properties == NULL)
		{
		}
		else
		{
			if (aiming)
			{
				if (look_properties && aiming)
				{
					base_vector = actor->input.facing_vector;
					base_vector.k = 0.0f;
					if (normalize3d(&base_vector) == 0.0f)
					{
						base_vector = *global_forward3d;
					}

					yaw_min = -look_properties->maximum_aiming_deviation.yaw;
					yaw_max = look_properties->maximum_aiming_deviation.yaw;
					pitch_min = -look_properties->maximum_aiming_deviation.pitch;
					pitch_min = look_properties->maximum_aiming_deviation.pitch; // an original bug: pitch_max stays 0
				}
			}
			else
			{
				if (major)
				{
					base_vector = actor->control.desired_aiming_vector;
				}
				else if (!actor_look_decode_direction(actor_index, &actor->control.idle_major_direction, &base_vector))
				{
					base_vector = actor->input.facing_vector;
				}

				real_vector3d planar_direction = base_vector;
				planar_direction.k = 0.0f;

				if (normalize3d(&planar_direction) != 0.0f)
				{
					real pitch;
					real yaw;
					real *look_delta_angles;
					real_vector3d planar_facing = actor->input.facing_vector;

					planar_facing.k = 0.0f;

					if (normalize3d(&planar_facing) != 0.0f)
					{
						pitch = dot_product3d(&planar_direction, &base_vector);

						pitch = PIN(pitch, -1.0f, 1.0f);
						pitch = arccosine(pitch);

						if (base_vector.k < 0.0f)
						{
							pitch = -pitch;
						}

						yaw = signed_angle_between_vectors2d((real_vector2d *)&planar_facing, (real_vector2d *)&planar_direction);
						look_delta_angles = actor->state.mode == _actor_mode_combat ? look_properties->combat_looking_delta_angles : look_properties->noncombat_looking_delta_angles;

						yaw_min = yaw - look_delta_angles[0];
						yaw_max = yaw + look_delta_angles[1];
						pitch_min = pitch - 10.0f * k_degrees_to_radians;
						pitch_max = pitch + 10.0f * k_degrees_to_radians;

						yaw_min = MAX(yaw_min, -look_properties->maximum_looking_deviation.yaw);
						yaw_max = MIN(yaw_max, look_properties->maximum_looking_deviation.yaw);
						pitch_min = MAX(pitch_min, -look_properties->maximum_looking_deviation.pitch);
						pitch_max = MIN(pitch_max, look_properties->maximum_looking_deviation.pitch);

						yaw_min -= yaw;
						yaw_max -= yaw;
						pitch_min -= pitch;
						pitch_max -= pitch;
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

static bool actor_look_find_random_vector(real_point3d const *center_point, real_vector3d const *base_vector, bool avoid_obstructions, real yaw_min, real yaw_max, real pitch_min, real pitch_max, real_vector3d *result_vector)
{
	real_vector3d pitch_axis;
	bool success = false;
	short ray_cast_count;

	set_real_vector3d(&pitch_axis, -base_vector->j, base_vector->i, 0.0f);

	if (normalize3d(&pitch_axis) == 0.0f)
	{
		pitch_axis = *global_left3d;
	}

	for (ray_cast_count = 0; ray_cast_count < 10; ray_cast_count++)
	{
		bool clear = true;
		real random_yaw = _real_random_range(get_global_random_seed_address(), THIS_FILE, 1161, yaw_min, yaw_max);
		real random_pitch = _real_random_range(get_global_random_seed_address(), THIS_FILE, 1162, pitch_min, pitch_max);
		real_vector3d random_vector = *base_vector;

		rotate_vector_about_axis(&random_vector, &pitch_axis, sine(random_pitch), cosine(random_pitch));
		rotate_vector_about_axis(&random_vector, global_up3d, sine(random_yaw), cosine(random_yaw));
		clear = true;

		if (avoid_obstructions)
		{
			collision_result result;
			real_vector3d test_vector;

			ai_profile.meters[_ai_meter_collision_vector].current_count += 1;
			collision_log_begin_user(THIS_FILE, 1177, _collision_user_ai_look);
			scale_vector3d(&random_vector, 3.0f, &test_vector);
			clear = !collision_test_vector(FLAG(_collision_test_front_facing_surfaces_bit) | FLAG(_collision_test_structure_bit), center_point, &test_vector, NONE, &result);
			collision_log_end_user(THIS_FILE, 1181);
		}

		if (clear)
		{
			match_assert(THIS_FILE, 1188, result_vector);

			normalize3d(&random_vector);
			*result_vector = random_vector;
			success = true;
			break;
		}
	}

	return success;
}

real idle_time_get(long actor_index, bool major, bool aiming)
{
	real min;
	real max;
	actor_datum *actor = actor_get(actor_index);
	real result = 90.0f;
	character_look_properties *look_properties = character_definition_look_properties_get(actor->meta.character_definition_index);

	if (look_properties)
	{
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

		result = _real_random_range(get_global_random_seed_address(), THIS_FILE, 2013, (min * 30.0f), (max * 30.0f));
	}

	return result;
}

bool generate_idle_vector(long actor_index, bool generate_minor_axis, bool aiming, real_vector3d *result_vector)
{
	bool result = false;
	actor_datum *actor = actor_get(actor_index);

	if (actor->control.idle_major_timer == 0)
	{
		find_new_random_vector(actor_index, true, aiming, &actor->control.idle_major_direction);
		actor->control.idle_major_timer = (long)idle_time_get(actor_index, true, aiming);
		actor->control.idle_minor_timer = 0;
	}

	if (actor->control.idle_minor_timer == 0 && generate_minor_axis)
	{
		find_new_random_vector(actor_index, false, aiming, &actor->control.idle_minor_direction);
		actor->control.idle_minor_timer = (long)idle_time_get(actor_index, false, aiming);
	}

	if (generate_minor_axis)
	{
		result = actor_look_decode_direction(actor_index, &actor->control.idle_minor_direction, result_vector);
	}
	else
	{
		result = actor_look_decode_direction(actor_index, &actor->control.idle_major_direction, result_vector);
	}

	if (!result)
	{
		*result_vector = actor->input.facing_vector;
	}

	return true;
}

void actor_look_update(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	bool found_idle_vector = false;

	advance_idle_timers(actor_index);
	actor->control.desired_aiming_vector = actor->input.facing_vector;
	actor->control.desired_looking_vector = actor->input.facing_vector;

	{
		real look_yaw_deviation;
		real look_delta_deviations[2];
		real aim_yaw_deviation;

		actor_get_looking_bounds(actor_index, &look_yaw_deviation, &aim_yaw_deviation, &look_delta_deviations[0], &look_delta_deviations[1]);

		{
			bool aim_success = false;
			real_vector3d aim_vector;

			if (actor_combat_currently_firing_burst(actor_index) && !actor->orders.combat.abort_burst)
			{
				vector_from_points3d(&actor->input.position.head_position, &actor->control.current_fire_target_position, &aim_vector);
				aim_success = normalize3d(&aim_vector) > 0.0f;
			}
			else
			{
				switch (actor->orders.look.aim_type)
				{
					case _aim_type_none:
						if (actor->state.combat_status >= _actor_combat_status_uninspected)
						{
							break;
						}
						/* fall through */

					case _aim_type_idle:
						if (generate_idle_vector(actor_index, false, true, &aim_vector))
						{
							found_idle_vector = true;
							aim_success = true;
						}
						break;

					case _aim_type_default:
					case _aim_type_facing:
						if (actor_look_decode_direction(actor_index, &actor->orders.look.aim_direction, &aim_vector))
						{
							aim_success = true;
						}
						break;
				}
			}

			if (aim_success && (actor->control.free_facing_vector || actor_look_valid_aim_vector(aim_yaw_deviation, &actor->control.desired_facing_vector, &aim_vector)))
			{
				actor->control.desired_aiming_vector = aim_vector;
			}
			else
			{
				actor->control.desired_aiming_vector = actor->control.desired_facing_vector;
			}
		}

		{
			bool look_success; // an original bug: not initialized
			real_vector3d look_vector;

			if (actor->control.glance_timer > 0)
			{
				actor->control.glance_timer--;
				if (actor_look_decode_direction(actor_index, &actor->control.glance_direction, &look_vector))
				{
					look_success = true;
				}
			}
			else
			{
				switch (actor->orders.look.look_type)
				{
					case _look_type_none:
						if (actor->state.combat_status >= _actor_combat_status_uninspected)
						{
							look_vector = actor->control.desired_aiming_vector;
							look_success = true;
							break;
						}
						/* fall through */

					case _look_type_idle:
						if (generate_idle_vector(actor_index, true, false, &look_vector))
						{
							found_idle_vector = true;
							look_success = true;
						}
						break;

					case _look_type_default:
						if (actor_look_decode_direction(actor_index, &actor->orders.look.look_direction, &look_vector))
						{
							look_success = true;
						}
						break;

					case _look_type_glance:
						if (actor_look_decode_direction(actor_index, &actor->orders.look.look_direction, &look_vector))
						{
							look_success = true;
							actor->control.glance_timer = actor->orders.look.idle_look_type;
							actor->control.glance_direction = actor->orders.look.look_direction;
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
			actor->control.face_exactly = actor->orders.look.face_exactly;
			actor->control.free_facing_vector = false;
		}
	}

	if (!actor->state.flying)
	{
		actor->control.desired_facing_vector.k = 0.0f;
		if (normalize3d(&actor->control.desired_facing_vector) == 0.0f)
		{
			actor->control.desired_facing_vector = actor->input.facing_vector;
			match_assert_valid_real_normal2d(THIS_FILE, 2250, (real_vector2d *)&actor->control.desired_facing_vector);
		}
	}

	actor->output.facing_vector = actor->control.desired_facing_vector;
	actor->output.aiming_vector = actor->control.desired_aiming_vector;
	actor->output.looking_vector = actor->control.desired_looking_vector;
	actor_unit_control_exact_facing(actor_index, actor->control.face_exactly);

	match_assert_valid_real_normal3d(THIS_FILE, 2262, &actor->control.desired_facing_vector);
	if (!actor->state.flying)
	{
		match_assert_valid_real_normal2d(THIS_FILE, 2265, (real_vector2d *)&actor->control.desired_facing_vector);
	}
	match_assert_valid_real_normal3d(THIS_FILE, 2267, &actor->control.desired_aiming_vector);
	match_assert_valid_real_normal3d(THIS_FILE, 2268, &actor->control.desired_looking_vector);

	if (actor->state.combat_status >= _actor_combat_status_alert)
	{
		actor->output.aiming_speed = _unit_aiming_speed_alert;
	}
	else
	{
		actor->output.aiming_speed = _unit_aiming_speed_casual;
	}
}

bool aiming_at_target(long actor_index)
{
	bool result = false;
	actor_datum *actor = actor_get(actor_index);

	if (actor->orders.look.aim_type >= _aim_type_default &&
		(actor->orders.look.aim_direction.type == _direction_specification_target ||
			(actor->orders.look.aim_direction.type == _direction_specification_prop &&
				actor->orders.look.aim_direction.prop_index == actor->target.target_prop_index)))
	{
		result = true;
	}

	return result;
}

bool looking_at_target(long actor_index)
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
