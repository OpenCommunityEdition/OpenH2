/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_moving.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_debug.h"
#include "ai/behavior.h"
#include "ai/behavior_vehicle.h"
#include "ai/clump.h"
#include "ai/joint_behavior.h"
#include "ai/path.h"
#include "ai/props.h"
#include "ai/sector.h"
#include "ai/sector_geometry.h"
#include "game/game_allegiance.h"
#include "game/game_time.h"
#include "game/players.h"
#include "math/real_math.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\behavior_vehicle.cpp"

enum
{
	VEHICLE_STUCK_DETECTION_TICKS = 5 * TICKS_PER_SECOND,
	VEHICLE_STUCK_DETECTION_MAXIMUM_COUNT = 8,
	VEHICLE_FAKE_ENTRY_TICKS = 1 * TICKS_PER_SECOND
};

/* ---------- prototypes */

static short vehicle_get_driver_seat(long vehicle_index);
static bool friendly_vehicle(long actor_index, long vehicle_index);
static bool actor_action_allowed_to_enter_vehicle(long actor_index, long vehicle_index);
static bool action_vehicle_desirable(long actor_index, long vehicle_index, bool scripted_request, real attempt_start_distance, real attempt_continue_distance, bool already_attempting_entry);
static bool action_vehicle_evaluate_seat(long actor_index, joint_state_datum *jdata, short seat_index, bool allow_any_seat, real_point3d *entry_point, real_vector3d *entry_facing, real_point3d *hint_point, real *seat_weight_reference, bool *within_range_reference, bool *correct_facing_reference, bool *could_potentially_fake_reference);
static bool action_vehicle_find_destination(long actor_index, long vehicle_index, real_point3d *entry_point, real_vector3d *entry_facing, real_point3d *hint_point, bool *ignore_hint_reference, real_point3d *destination_point, long *sector_index_reference);
static short action_vehicle_find_impromptu_seat(long actor_index, joint_state_datum *jdata, real_point3d *entry_point, real_vector3d *entry_facing, real_point3d *hint_point, short *claimed_seats);

/* ---------- globals */

long impulse_vehicle_entry_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_idle, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);
long impulse_vehicle_switch_seats_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_idle, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_passenger);
long vehicle_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_idle, _actor_combat_status_dangerous) | ALL_VEHICLE_CONDITIONS;
long vehicle_pickup_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_idle, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_driver);
long impulse_self_preserve_vehicle_exit_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_idle, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_passenger);

Behavior_impulse vehicle_entry_impulse(_vehicle_entry_impulse, impulse_vehicle_entry_condition_flags, vehicle_entry_get_impulse);
Behavior_impulse vehicle_switch_seats_impulse(_vehicle_switch_seats_impulse, impulse_vehicle_switch_seats_condition_flags, vehicle_switch_seats_get_impulse);
Joint_primitive_behavior vehicle_behavior(_vehicle_behavior, vehicle_condition_flags, behavior_vehicle_get_desire, behavior_vehicle_next, behavior_vehicle_activate, behavior_vehicle_deactivate, NONE, behavior_vehicle_perform, behavior_vehicle_update, behavior_vehicle_control, behavior_vehicle_select_actors, 1, 10, 10);
Primitive_behavior vehicle_pickup_behavior(_vehicle_pickup_behavior, vehicle_pickup_condition_flags, behavior_vehicle_pickup_get_desire, behavior_vehicle_pickup_next, behavior_vehicle_pickup_activate, NULL, NONE, behavior_vehicle_pickup_perform, behavior_vehicle_pickup_update, behavior_vehicle_pickup_control);
Behavior_impulse self_preserve_vehicle_exit_impulse(_self_preserve_vehicle_exit_impulse, impulse_self_preserve_vehicle_exit_condition_flags, self_preserve_vehicle_exit_get_impulse);

/* ---------- code */

short vehicle_entry_get_impulse(long actor_index, behavior_state *state)
{
	actor_datum *actor = actor_get(actor_index);
	short behavior_index = k_behavior_return_none;
	real minimum_distance_squared = REAL_MAX;
	real attempt_dist = REAL_MAX;
	real maximum_range = REAL_MAX;
	long vehicle_index = NONE;
	{
		actor_prop_ref_iterator iterator;
		prop_ref_datum *pref;

		actor_prop_ref_iterator_new(&iterator, actor_index);
		while ((pref = actor_prop_ref_iterator_next(&iterator)) != NULL)
		{
			prop_datum *prop = prop_get(pref->prop_index);
			if (pref->status >= _prop_status_acknowledged && prop->player && !prop->enemy)
			{
				prop_state *state = prop_state_get(pref);
				if (state->vehicle_index != NONE && actor_action_allowed_to_enter_vehicle(actor_index, state->vehicle_index))
				{
					vehicle_datum *vehicle = vehicle_try_and_get(state->vehicle_index);
					if (vehicle != NULL && vehicle->unit.driver_object_index == pref->object_index)
					{
						real_point3d vehicle_position;
						object_get_origin(state->vehicle_index, &vehicle_position);
						real distance_squared = distance_squared3d(&actor->input.position.body_position, &vehicle_position);
						if (distance_squared < 100.0f && distance_squared < minimum_distance_squared)
						{
							vehicle_index = state->vehicle_index;
							minimum_distance_squared = (pref->distance) * (pref->distance);
							attempt_dist = 8.0f;
							maximum_range = 10.0f;
						}
					}
				}
			}
		}
	}
	if (vehicle_index == NONE)
	{
		for (short enterable_index = 0; enterable_index < ai_globals->enterable_vehicle_count; enterable_index++)
		{
			ai_vehicle_enterable *enterable_vehicle = &ai_globals->enterable_vehicles[enterable_index];
			vehicle_datum *vehicle = vehicle_try_and_get(enterable_vehicle->vehicle_index);
			if (vehicle != NULL && actor_action_allowed_to_enter_vehicle(actor_index, enterable_vehicle->vehicle_index) && friendly_vehicle(actor_index, enterable_vehicle->vehicle_index))
			{
				short driver_seat_index = vehicle_get_driver_seat(enterable_vehicle->vehicle_index);
				unit_seat *driver_seat = TAG_BLOCK_GET_ELEMENT(&vehicle_definition_get(vehicle->definition_index)->unit.seats, driver_seat_index, unit_seat);
				clump_datum *clump = clump_get(actor->meta.clump_index);
				if (!unit_seat_filled(enterable_vehicle->vehicle_index, driver_seat_index) &&
					!TEST_FLAG(driver_seat->flags, _unit_seat_is_gunner_bit) &&
					!TEST_FLAG(driver_seat->flags, _unit_seat_allows_weapons_bit) &&
					clump->num_members < 2)
				{
					continue;
				}
				real_point3d position;
				object_get_origin(enterable_vehicle->vehicle_index, &position);
				real dist_sq = distance_squared3d(&position, &actor->input.position.body_position);
				if (dist_sq < minimum_distance_squared)
				{
					if ((enterable_vehicle->radius != REAL_MAX && dist_sq > (enterable_vehicle->radius) * (enterable_vehicle->radius)) ||
						(enterable_vehicle->team_bitmask > 0 && (actor->meta.team_index == NONE || !TEST_FLAG(enterable_vehicle->team_bitmask, actor->meta.team_index))) ||
						(enterable_vehicle->actor_type_bitmask > 0 && !TEST_FLAG(enterable_vehicle->actor_type_bitmask, actor->meta.type)))
					{
						continue;
					}
					vehicle_index = enterable_vehicle->vehicle_index;
					minimum_distance_squared = dist_sq;
					attempt_dist = enterable_vehicle->radius + 3.0f;
					maximum_range = enterable_vehicle->radius + 6.0f;
				}
			}
		}
	}
	if (vehicle_index != NONE)
	{
		behavior_vehicle_setup_impromptu(vehicle_index, attempt_dist, maximum_range, &state->joint.vehicle);
		behavior_index = _vehicle_behavior;
	}
	return behavior_index;
}

static short vehicle_get_driver_seat(long vehicle_index)
{
	short seat_index = NONE;
	short found_index = NONE;
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	struct vehicle_definition *vehicle_unit_def = vehicle_definition_get(vehicle->definition_index);
	for (seat_index = 0; seat_index < vehicle_unit_def->unit.seats.count; seat_index++)
	{
		unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&vehicle_unit_def->unit.seats, seat_index, unit_seat);
		if (TEST_FLAG(seat->flags, _unit_seat_is_driver_bit))
		{
			found_index = seat_index;
			break;
		}
	}
	return found_index;
}

static bool friendly_vehicle(long actor_index, long vehicle_index)
{
	actor_datum *actor = actor_get(actor_index);
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	bool vehicle_is_friendly = true;
	long child_index = vehicle->object.first_child_object_index;
	while (child_index != NONE)
	{
		object_datum *object = object_get(child_index);
		if (object->object.type == _object_type_biped)
		{
			unit_datum *unit = (unit_datum *)object;
			if (unit->unit.parent_seat_index != NONE)
			{
				short team = 0;
				if (unit->unit.actor_index != NONE)
				{
					actor_datum *occupant = actor_get(unit->unit.actor_index);
					team = occupant->meta.team_index;
				}
				else if (unit->unit.player_index != NONE)
				{
					player_datum *player = player_get(unit->unit.player_index);
					team = player->team_index;
				}
				vehicle_is_friendly = !game_team_is_enemy(team, actor->meta.team_index);
				if (!vehicle_is_friendly)
				{
					break;
				}
			}
		}
		child_index = object->object.next_object_index;
	}
	return vehicle_is_friendly;
}

static bool actor_action_allowed_to_enter_vehicle(long actor_index, long vehicle_index)
{
	bool available = true;
	return available;
}

short vehicle_switch_seats_get_impulse(long actor_index, behavior_state *state)
{
	short result = k_behavior_return_none;
	actor_datum *actor = actor_get(actor_index);
	bool filled = false;
	vehicle_datum *vehicle;
	struct vehicle_definition *vehicle_unit_def;
	short seat_index;
	if (actor->input.vehicle_gunner)
	{
	}
	else
	{
		match_assert(THIS_FILE, 279, (actor->input.vehicle_index != NONE) && (_actor_vehicle_driver_none == actor->input.vehicle_driver_type));
		vehicle = vehicle_get(actor->input.vehicle_index);
		vehicle_unit_def = vehicle_definition_get(vehicle->definition_index);
		for (seat_index = 0; seat_index < vehicle_unit_def->unit.seats.count; seat_index++)
		{
			if (unit_seat_is_driver(actor->input.vehicle_index, seat_index))
			{
				filled = unit_seat_filled(actor->input.vehicle_index, seat_index);
				break;
			}
		}
		if (!filled)
		{
			if (actor->input.vehicle_gunner)
			{
				long child_index;
				object_datum *object;
				unit_datum *child_unit;

				child_index = vehicle->object.first_child_object_index;
				while (child_index != NONE)
				{
					object = object_get(child_index);
					if (object->object.type == _object_type_biped)
					{
						child_unit = (unit_datum *)object;
						if (!unit_seat_is_gunner(actor->input.vehicle_index, child_unit->unit.parent_seat_index))
						{
							filled = true;
							break;
						}
					}
					child_index = object->object.next_object_index;
				}
			}
			if (!filled)
			{
				long vehicle_index;
				long child_index;
				object_datum *object;
				unit_datum *child_unit;
				actor_datum *child_actor;

				child_index = vehicle->object.first_child_object_index;
				while (child_index != NONE)
				{
					object = object_get(child_index);
					if (object->object.type == _object_type_biped)
					{
						child_unit = (unit_datum *)object;
						if (child_unit->unit.actor_index != NONE)
						{
							child_actor = actor_get(child_unit->unit.actor_index);
							child_actor->state.behavior_check_timer[_vehicle_switch_seats_timer] = game_time_get();
						}
					}
					child_index = object->object.next_object_index;
				}
				vehicle_index = actor->input.vehicle_index;
				unit_action_submit(actor->meta.unit_index, _unit_action_vehicle_exit);
				behavior_vehicle_setup_impromptu(vehicle_index, 11.0f, 14.0f, &state->joint.vehicle);
				result = _vehicle_behavior;
			}
		}
	}
	return result;
}

void behavior_vehicle_setup_impromptu(long vehicle_index, real attempt_distance, real continue_distance, vehicle_state_data *data)
{
	data->seat_index = NONE;
	data->attempt_distance = attempt_distance;
	data->continue_distance = continue_distance;
	data->vehicle_index = vehicle_index;
	SET_FLAG(data->flags, _vehicle_state_impromptu_bit, true);
	SET_FLAG(data->flags, _vehicle_state_initialized_bit, true);
	SET_FLAG(data->flags, _vehicle_state_find_new_seat_bit, false);
}

void behavior_vehicle_setup_specific(long vehicle_index, short seat_index, vehicle_state_data *data)
{
	data->seat_index = seat_index;
	data->attempt_distance = REAL_MAX;
	data->continue_distance = REAL_MAX;
	data->vehicle_index = vehicle_index;
	SET_FLAG(data->flags, _vehicle_state_impromptu_bit, false);
	SET_FLAG(data->flags, _vehicle_state_initialized_bit, true);
	SET_FLAG(data->flags, _vehicle_state_find_new_seat_bit, false);
}

short behavior_vehicle_get_desire(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	short desire = _desire_possible;
	if (actor_invited(actor_index, _vehicle_behavior))
	{
		if (actor->input.vehicle_index != NONE)
		{
			joint_invitation_iterator iterator;
			invitation_data *invitation;
			desire = _desire_none;
			joint_invitation_iterator_new(actor_index, _vehicle_behavior, &iterator);
			while ((invitation = joint_invitation_iterator_next(&iterator)) != NULL)
			{
				joint_state_datum *jdata = joint_state_get(actor->state.invitation[iterator.invitation_index].jindex);
				if (actor->input.vehicle_index == jdata->vehicle.vehicle_index && actor->input.vehicle_driver_type > _actor_vehicle_driver_unknown)
				{
					desire = _desire_important;
				}
			}
		}
		else if (actor->state.combat_status < _actor_combat_status_dangerous)
		{
			desire = _desire_important;
		}
	}
	else
	{
		desire = _desire_none;
	}
	return desire;
}

short behavior_vehicle_next(long actor_index, behavior_state *state, behavior_state *new_data)
{
	short result = k_behavior_return_continue;
	actor_datum *actor = actor_get(actor_index);
	if (actor->input.vehicle_index != NONE)
	{
		result = k_behavior_return_none;
		if (actor->input.vehicle_driver_type > _actor_vehicle_driver_unknown)
		{
			joint_state_datum *jdata = joint_state_get(state->joint.jindex);
			if (jdata->num_members > 1)
			{
				result = k_behavior_return_continue;
			}
		}
	}
	return result;
}

bool behavior_vehicle_perform(long actor_index, behavior_state *state, joint_state_datum *jdata)
{
	actor_datum *actor = actor_get(actor_index);
	vehicle_state_data *state_data = &state->joint.vehicle;
	vehicle_datum *vehicle = vehicle_try_and_get(state_data->vehicle_index);

	match_assert(THIS_FILE, 481, !actor->meta.swarm);

	bool done = false;
	if (TEST_FLAG(state_data->flags, _vehicle_state_started_entry_bit))
	{
	}
	else if (vehicle == NULL)
	{
		done = true;
		state_data->vehicle_index = NONE;
	}
	else if (jdata->status > _joint_status_pending)
	{
		if (unit_seat_is_driver(state_data->vehicle_index, state_data->seat_index))
		{
			short gunner_count = 0;
			vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
			for (short seat_index = 0; seat_index < vehicle_definition->unit.seats.count; seat_index++)
			{
				if (TEST_FLAG(jdata->vehicle.claimed_seats, seat_index) || unit_seat_filled(jdata->vehicle.vehicle_index, seat_index))
				{
					unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&vehicle_definition->unit.seats, seat_index, unit_seat);
					if (TEST_FLAG(seat->flags, _unit_seat_is_gunner_bit) || TEST_FLAG(seat->flags, _unit_seat_allows_weapons_bit))
					{
						gunner_count++;
					}
				}
			}
			if (gunner_count == 0)
			{
				done = true;
			}
		}
		if (!done)
		{
			if (!action_vehicle_desirable(actor_index, state_data->vehicle_index, !TEST_FLAG(state_data->flags, _vehicle_state_impromptu_bit), state_data->attempt_distance, state_data->continue_distance, true) ||
				!friendly_vehicle(actor_index, state_data->vehicle_index))
			{
				done = true;
			}
			else
			{
				long time = game_time_get();
				if (time >= state_data->stuck_detection_time + VEHICLE_STUCK_DETECTION_TICKS)
				{
					state_data->stuck_detection_time = time;
					if (distance_squared3d(&state_data->stuck_detection_point, &actor->input.position.body_position) < 25.0f)
					{
						state_data->stuck_detection_counter += 1;
					}
					else
					{
						state_data->stuck_detection_counter = 0;
						state_data->stuck_detection_point = actor->input.position.body_position;
					}
				}
				if (state_data->stuck_detection_counter >= VEHICLE_STUCK_DETECTION_MAXIMUM_COUNT)
				{
					done = true;
				}
				else
				{
					real_point3d entry_point;
					real_vector3d entry_facing;
					real_point3d hint_point;
					bool within_range;
					bool correct_facing;
					bool could_fake;
					bool new_seat = false;
					if (unit_seat_filled(jdata->vehicle.vehicle_index, state_data->seat_index) && TEST_FLAG(state_data->flags, _vehicle_state_find_new_seat_bit))
					{
						state_data->seat_index = action_vehicle_find_impromptu_seat(actor_index, jdata, &entry_point, &entry_facing, &hint_point, &jdata->vehicle.claimed_seats);
						if (state_data->seat_index == NONE)
						{
							done = true;
							goto finish;
						}
						new_seat = true;
					}
					if (action_vehicle_evaluate_seat(actor_index, jdata, state_data->seat_index, !TEST_FLAG(state_data->flags, _vehicle_state_impromptu_bit), &entry_point, &entry_facing, &hint_point, NULL, &within_range, &correct_facing, &could_fake))
					{
						if (new_seat)
						{
							SET_FLAG(jdata->vehicle.claimed_seats, state_data->seat_index, true);
						}
						if (could_fake)
						{
							state_data->fake_entry_ticks += 1;
							if (state_data->fake_entry_ticks >= VEHICLE_FAKE_ENTRY_TICKS)
							{
								within_range = correct_facing = true;
							}
						}
						else
						{
							state_data->fake_entry_ticks = 0;
						}
						if (within_range && correct_facing)
						{
							unit_action_request request;
							request.type = _unit_action_vehicle_enter;
							request.vehicle_enter.vehicle_index = state_data->vehicle_index;
							request.vehicle_enter.seat_index = state_data->seat_index;
							done = !unit_action_submit(actor->meta.unit_index, request);
						}
						else if (within_range)
						{
							actor_move_halt(actor_index);
						}
						else if (actor->meta.timeslice)
						{
							bool success = false;
							bool ignore_hint_point;
							if (action_vehicle_find_destination(actor_index, state_data->vehicle_index, &entry_point, &entry_facing, &hint_point, &ignore_hint_point, &state_data->destination_point, &state_data->destination_sector_index))
							{
								success = actor_move_to_point(actor_index, &state_data->destination_point, state_data->destination_sector_index, state_data->vehicle_index, false);
							}
							SET_FLAG(state_data->flags, _vehicle_state_ignore_hint_bit, ignore_hint_point);
							if (success)
							{
								state_data->pathfinding_failures = 0;
							}
							else
							{
								short maximum_pathfinding_failures = TEST_FLAG(state_data->flags, _vehicle_state_impromptu_bit) ? 5 : 50;
								state_data->pathfinding_failures += 1;
								if (state_data->pathfinding_failures > maximum_pathfinding_failures)
								{
									done = true;
								}
							}
						}
						SET_FLAG(state_data->flags, _vehicle_state_lock_facing_bit, distance_squared3d(&actor->input.position.body_position, &entry_point) < 1.0f);
						state_data->destination_facing = entry_facing;
						SET_FLAG(state_data->flags, _vehicle_state_correct_facing_bit, correct_facing);
						SET_FLAG(state_data->flags, _vehicle_state_within_range_bit, within_range);
					}
					else
					{
						done = true;
					}
				}
			}
		}
	}
finish:
	return !done;
}

void behavior_vehicle_update(long actor_index, behavior_state *state, joint_state_datum *jdata)
{
}

void behavior_vehicle_control(long actor_index, behavior_state *state, joint_state_datum *jdata)
{
	actor_datum *actor = actor_get(actor_index);
	vehicle_state_data *data = &state->joint.vehicle;
	if (TEST_FLAG(data->flags, _vehicle_state_lock_facing_bit))
	{
		actor->orders.look.aim_type = _aim_type_facing;
		actor->orders.look.aim_direction.type = _direction_specification_vector;
		actor->orders.look.aim_direction.vector = data->destination_facing;
		actor->orders.look.face_exactly = true;
	}
	else if (actor_path_has_path(actor_index))
	{
		actor->orders.look.aim_type = _aim_type_default;
		actor->orders.look.aim_direction.type = _direction_specification_movement;
	}
	actor->orders.combat.shoot_at_target = false;
	actor->orders.move.stationary_crouch = false;
	actor->orders.move.moving_crouch = false;
	actor->orders.move.panicked = false;
	actor->orders.move.dive_into_cover = false;
	actor->orders.move.emerge_from_cover = false;
}

long behavior_vehicle_activate(long actor_index, behavior_state *state)
{
	actor_datum *actor = actor_get(actor_index);
	joint_invitation_iterator iterator;
	invitation_data *invitation;
	vehicle_state_data *data = &state->joint.vehicle;
	bool valid = false;
	long jindex = NONE;
	joint_state_datum *jdata = NULL;
	joint_invitation_iterator_new(actor_index, _vehicle_behavior, &iterator);
	while ((invitation = joint_invitation_iterator_next(&iterator)) != NULL)
	{
		joint_state_datum *invited_jdata = joint_state_get(invitation->jindex);
		if (!TEST_FLAG(data->flags, _vehicle_state_initialized_bit) || invited_jdata->vehicle.vehicle_index == data->vehicle_index)
		{
			if (joint_accept(actor_index, iterator.invitation_index, state))
			{
				jindex = invitation->jindex;
				break;
			}
		}
	}
	if (jindex == NONE)
	{
		jindex = joint_new(actor_index, state);
	}
	if (jindex == NONE)
	{
	}
	else
	{
		jdata = joint_state_get(jindex);
		if (state->joint.initiator)
		{
			jdata->vehicle.vehicle_index = state->joint.vehicle.vehicle_index;
			jdata->vehicle.claimed_seats = 0;
			if (actor->input.vehicle_index == jdata->vehicle.vehicle_index)
			{
				unit_datum *current_unit = unit_get(actor->meta.unit_index);
				state->joint.vehicle.seat_index = current_unit->unit.parent_seat_index;
			}
		}
		else if (!TEST_FLAG(data->flags, _vehicle_state_initialized_bit))
		{
			behavior_vehicle_setup_impromptu(jdata->vehicle.vehicle_index, 11.0f, 14.0f, &state->joint.vehicle);
		}
		if (!TEST_FLAG(data->flags, _vehicle_state_initialized_bit))
		{
			valid = false;
		}
		else if (!actor->meta.swarm && action_vehicle_desirable(actor_index, data->vehicle_index, TEST_FLAG(data->flags, _vehicle_state_scripted_bit), data->attempt_distance, data->continue_distance, false))
		{
			real_point3d entry_point;
			real_vector3d entry_facing;
			real_point3d hint_point;
			if (data->seat_index == NONE)
			{
				data->seat_index = action_vehicle_find_impromptu_seat(actor_index, jdata, &entry_point, &entry_facing, &hint_point, &jdata->vehicle.claimed_seats);
			}
			else if (!action_vehicle_evaluate_seat(actor_index, jdata, data->seat_index, false, &entry_point, &entry_facing, &hint_point, NULL, NULL, NULL, NULL))
			{
				valid = false;
				goto done;
			}
			if (data->seat_index != NONE &&
				unit_has_animation_to_enter_seat(actor->meta.unit_index, data->vehicle_index, data->seat_index) &&
				action_vehicle_find_destination(actor_index, data->vehicle_index, &entry_point, &entry_facing, &hint_point, NULL, &data->destination_point, &data->destination_sector_index))
			{
				SET_FLAG(jdata->vehicle.claimed_seats, data->seat_index, true);
				data->stuck_detection_counter = 0;
				data->stuck_detection_time = game_time_get();
				data->stuck_detection_point = actor->input.position.body_position;
				valid = true;
			}
		}
	}
done:
	if (valid)
	{
		match_assert(THIS_FILE, 933, jindex != NONE);
	}
	else if (jindex != NONE)
	{
		joint_withdraw(actor_index, state);
		jindex = NONE;
	}
	return jindex;
}

void behavior_vehicle_deactivate(long actor_index, behavior_state *state, joint_state_datum *jdata)
{
	long i = 0;
	i++;
}

static bool action_vehicle_desirable(long actor_index, long vehicle_index, bool scripted_request, real attempt_start_distance, real attempt_continue_distance, bool already_attempting_entry)
{
	actor_datum *actor = actor_get(actor_index);
	unit_datum *vehicle = unit_get(vehicle_index);
	bool desirable = false;
	if (TEST_FLAG(vehicle->object.damage_flags, _object_dead_bit))
	{
		desirable = false;
	}
	else if (scripted_request)
	{
		desirable = true;
	}
	else
	{
		real_point3d vehicle_origin;
		real distance = already_attempting_entry ? attempt_start_distance : attempt_continue_distance;
		object_get_origin(vehicle_index, &vehicle_origin);
		if (distance_squared3d(&actor->input.position.body_position, &vehicle_origin) < distance * distance)
		{
			desirable = true;
			if (!already_attempting_entry && magnitude_squared3d(&vehicle->object.translational_velocity) > (0.5f / TICKS_PER_SECOND) * (0.5f / TICKS_PER_SECOND))
			{
				desirable = false;
			}
		}
	}
	if (vehicle->object.up.k < 0.5f)
	{
		desirable = false;
	}
	return desirable;
}

static bool action_vehicle_evaluate_seat(long actor_index, joint_state_datum *jdata, short seat_index, bool allow_any_seat, real_point3d *entry_point, real_vector3d *entry_facing, real_point3d *hint_point, real *seat_weight_reference, bool *within_range_reference, bool *correct_facing_reference, bool *could_potentially_fake_reference)
{
	actor_datum *actor = actor_get(actor_index);
	bool valid = false;
	long vehicle_index = jdata->vehicle.vehicle_index;
	if (unit_seat_filled(vehicle_index, seat_index))
	{
	}
	else
	{
		real_point3d seat_point;
		real_point3d seat_entry_point;
		real_point3d seat_hint_point;
		real_vector3d seat_entry_facing;

		if (unit_get_seat_entrance_point(actor->meta.unit_index, vehicle_index, seat_index, &seat_entry_point, &seat_point, &seat_hint_point))
		{
			real_point3d origin;
			real_vector2d actor_to_seat_vector;
			real distance;
			bool within_range;
			bool correct_facing;
			bool could_fake;
			real weight = 0.0f;

			valid = true;
			object_get_origin(vehicle_index, &origin);
			vector_from_points2d((real_point2d *)&seat_entry_point, (real_point2d *)&seat_point, (real_vector2d *)&seat_entry_facing);
			seat_entry_facing.k = 0.0f;
			if (normalize2d((real_vector2d *)&seat_entry_facing) == 0.0f)
			{
				seat_entry_facing = actor->input.facing_vector;
			}
			distance = MIN(distance2d((real_point2d *)&actor->input.position.body_position, (real_point2d *)&seat_entry_point),
				distance2d((real_point2d *)&actor->input.position.body_position, (real_point2d *)&seat_point));
			if (valid)
			{
				vehicle_datum *vehicle = vehicle_get(vehicle_index);
				real facing_dot;
				if (!allow_any_seat)
				{
					vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
					if (unit_seat_is_driver(vehicle_index, seat_index))
					{
						if (TEST_FLAG(vehicle_definition->vehicle.flags, _vehicle_ai_driver_enable_bit))
						{
							weight += 50.0f;
						}
						else
						{
							valid = false;
						}
					}
				}
				vector_from_points2d((real_point2d *)&actor->input.position.body_position, (real_point2d *)&seat_point, &actor_to_seat_vector);
				normalize2d(&actor_to_seat_vector);
				facing_dot = dot_product2d(&actor_to_seat_vector, (real_vector2d *)&actor->input.facing_vector);
				within_range = distance < 0.7f;
				correct_facing = facing_dot > 0.6f;
				could_fake = distance < 1.1f && facing_dot > 0.0f;
				weight += 10.0f / (1.0f + distance);
				if (unit_seat_is_gunner(vehicle_index, seat_index))
				{
					weight += 200.0f;
				}
				if (entry_point)
				{
					*entry_point = seat_entry_point;
				}
				if (entry_facing)
				{
					*entry_facing = seat_entry_facing;
				}
				if (hint_point)
				{
					*hint_point = seat_hint_point;
				}
				if (seat_weight_reference)
				{
					*seat_weight_reference = weight;
				}
				if (within_range_reference)
				{
					*within_range_reference = within_range;
				}
				if (correct_facing_reference)
				{
					*correct_facing_reference = correct_facing;
				}
				if (could_potentially_fake_reference)
				{
					*could_potentially_fake_reference = could_fake;
				}
				valid = true;
			}
		}
	}
	return valid;
}

static bool action_vehicle_find_destination(long actor_index, long vehicle_index, real_point3d *entry_point, real_vector3d *entry_facing, real_point3d *hint_point, bool *ignore_hint_reference, real_point3d *destination_point, long *sector_index_reference)
{
	actor_datum *actor = actor_get(actor_index);
	unit_datum *vehicle = unit_get(vehicle_index);
	unit_definition *vehicle_definition = unit_definition_get(vehicle->definition_index);
	actor_debug_info *actor_debug = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];
	real_point3d modified_destination = *entry_point;
	bool success = false;
	bool ignore_hint = ignore_hint_reference ? *ignore_hint_reference : 0;

	if (!TEST_FLAG(vehicle_definition->unit.flags, _unit_has_entrance_points_inside_bounding_sphere_bit))
	{
		real_point3d vehicle_center;
		real_point3d target_point;
		real_vector2d actor_to_vehicle;
		real_vector2d actor_to_target_point;
		real_vector2d target_point_to_vehicle;
		real vehicle_radius;
		real distance_squared;

		object_get_bounding_sphere(vehicle_index, &vehicle_center, &vehicle_radius);
		if (vehicle_definition->unit.ai_vehicle_avoidance_radius > 0.0f)
		{
			vehicle_radius = vehicle_definition->unit.ai_vehicle_avoidance_radius;
		}
		if (!ignore_hint)
		{
			real hint_distance = distance3d(&vehicle_center, hint_point);
			if (hint_distance < 0.5f)
			{
				ignore_hint = true;
			}
			else
			{
				vehicle_radius = MAX(vehicle_radius, hint_distance + 0.3f);
			}
		}
		target_point = ignore_hint ? *entry_point : *hint_point;
		vector_from_points2d((real_point2d *)&actor->input.position.body_position, (real_point2d *)&vehicle_center, &actor_to_vehicle);
		vector_from_points2d((real_point2d *)&actor->input.position.body_position, (real_point2d *)&target_point, &actor_to_target_point);
		vector_from_points2d((real_point2d *)&target_point, (real_point2d *)&vehicle_center, &target_point_to_vehicle);
		if (!ignore_hint)
		{
			real_vector2d perpendicular_vector_to_hint_line;
			real_vector2d hint_direction;

			vector_from_points2d((real_point2d *)entry_point, (real_point2d *)hint_point, &hint_direction);
			point_from_line2d((real_point2d *)&actor_to_target_point, &hint_direction, -dot_product2d(&actor_to_target_point, &hint_direction), (real_point2d *)&perpendicular_vector_to_hint_line);
			if (magnitude_squared2d(&perpendicular_vector_to_hint_line) < 0.35f * 0.35f)
			{
				ignore_hint = true;
			}
		}
		actor_debug->vehicle_avoidance_time = game_time_get();
		actor_debug->vehicle_avoidance_point = actor->input.position.body_position;
		actor_debug->vehicle_center = vehicle_center;
		actor_debug->vehicle_radius = vehicle_radius;
		actor_debug->vehicle_intended_entry_point = target_point;
		actor_debug->vehicle_intersect_t = REAL_MAX;
		actor_debug->vehicle_modified = false;

		distance_squared = magnitude_squared2d(&actor_to_target_point);
		if (distance_squared > 0.0f)
		{
			real t = dot_product2d(&actor_to_target_point, &actor_to_vehicle) / distance_squared;
			real_vector2d avoid_vehicle_direction;
			bool avoid = false;

			actor_debug->vehicle_intersect_t = t;
			if (t > 0.0f && t < 1.2f)
			{
				perpendicular2d(&actor_to_target_point, &avoid_vehicle_direction);
				if (dot_product2d(&actor_to_vehicle, &avoid_vehicle_direction) > 0.0f)
				{
					negate_vector2d(&avoid_vehicle_direction, &avoid_vehicle_direction);
				}
				avoid = true;
			}
			else if (!ignore_hint)
			{
				negate_vector2d(&target_point_to_vehicle, &avoid_vehicle_direction);
				avoid = true;
			}
			if (avoid && normalize2d(&avoid_vehicle_direction) > 0.0f)
			{
				real_vector3d vector_to_destination;
				real destination_distance_squared;

				point_from_line2d((real_point2d *)&vehicle_center, &avoid_vehicle_direction, vehicle_radius * 1.1f, (real_point2d *)&modified_destination);
				vector_from_points3d(&actor->input.position.body_position, &modified_destination, &vector_to_destination);
				destination_distance_squared = magnitude_squared3d(&vector_to_destination);
				if (destination_distance_squared > 0.0001f && destination_distance_squared < 4.0f)
				{
					real_vector3d tangential_offset_vector;
					real distance = square_root(destination_distance_squared);

					perpendicular2d(&target_point_to_vehicle, (real_vector2d *)&tangential_offset_vector);
					if (dot_product2d((real_vector2d *)&tangential_offset_vector, (real_vector2d *)&vector_to_destination) < 0.0f)
					{
						negate_vector2d((real_vector2d *)&tangential_offset_vector, (real_vector2d *)&tangential_offset_vector);
					}
					tangential_offset_vector.k = 0.0f;
					if (normalize2d((real_vector2d *)&tangential_offset_vector) > 0.0f)
					{
						point_from_line3d(&modified_destination, &tangential_offset_vector, 2.0f - distance, &modified_destination);
					}
				}
				actor_debug->vehicle_modified = true;
				actor_debug->vehicle_modified_point = modified_destination;
			}
		}
	}
	if (ignore_hint_reference)
	{
		*ignore_hint_reference = ignore_hint;
	}
	{
		long sector_index = sector_index_from_point(global_pathfinding_data_get(), global_collision_bsp_get(), &modified_destination);
		if (sector_index != NONE)
		{
			success = true;
			*sector_index_reference = sector_index;
			*destination_point = modified_destination;
		}
	}
	return success;
}

static short action_vehicle_find_impromptu_seat(long actor_index, joint_state_datum *jdata, real_point3d *entry_point, real_vector3d *entry_facing, real_point3d *hint_point, short *claimed_seats)
{
	long vehicle_index = jdata->vehicle.vehicle_index;
	unit_datum *unit = unit_get(vehicle_index);
	unit_definition *vehicle_unit_def = unit_definition_get(unit->definition_index);
	short best_seat_index = NONE;
	real best_grade = 0.0f;
	real_point3d seat_entry_point;
	real_vector3d seat_entry_facing;
	real_point3d seat_hint_point;

	for (short seat_index = 0; seat_index < vehicle_unit_def->unit.seats.count; seat_index++)
	{
		if (!TEST_FLAG(*claimed_seats, seat_index))
		{
			real weight;
			real_point3d entry_point;
			real_vector3d entry_facing;
			real_point3d hint_point;

			if (action_vehicle_evaluate_seat(actor_index, jdata, seat_index, false, &entry_point, &entry_facing, &hint_point, &weight, NULL, NULL, NULL) &&
				weight > best_grade)
			{
				best_seat_index = seat_index;
				best_grade = weight;
				seat_entry_point = entry_point;
				seat_entry_facing = entry_facing;
				seat_hint_point = hint_point;
			}
		}
	}
	if (best_seat_index != NONE)
	{
		if (entry_point)
		{
			*entry_point = seat_entry_point;
		}
		if (entry_facing)
		{
			*entry_facing = seat_entry_facing;
		}
		if (hint_point)
		{
			*hint_point = seat_hint_point;
		}
	}
	return best_seat_index;
}

short behavior_vehicle_select_actors(long actor_index, long jindex, behavior_state *state, ai_information_data *info)
{
	short invited = 0;
	actor_datum *actor = actor_get(actor_index);
	vehicle_datum *vehicle = vehicle_get(state->joint.vehicle.vehicle_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	real_point3d vehicle_position;
	object_get_origin(state->joint.vehicle.vehicle_index, &vehicle_position);
	if (vehicle_definition->unit.seats.count > 1 && actor->meta.clump_index != NONE)
	{
		clump_datum *clump = clump_get(actor->meta.clump_index);
		clump_actor_iterator iterator;
		clump_actor_iterator_new(&iterator, clump);
		actor_datum *other_actor;
		while ((other_actor = clump_actor_iterator_next(&iterator)) != NULL)
		{
			if (actor != other_actor)
			{
				real distance_squared = distance_squared3d(&vehicle_position, &other_actor->input.position.body_position);
				if (invite_actor(actor_index, iterator.index, jindex, _desire_important, (real)(1.0 / distance_squared)))
				{
					invited++;
				}
			}
		}
	}
	return invited;
}

long pickup_select_actor(long actor_index, long exclude_actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	clump_datum *clump = clump_get(actor->meta.clump_index);
	clump_actor_iterator member_iterator;
	actor_datum *other_actor;
	clump_actor_iterator_new(&member_iterator, clump);
	real closest_distance = REAL_MAX;
	long best_index = NONE;
	while ((other_actor = clump_actor_iterator_next(&member_iterator)) != NULL)
	{
		if (member_iterator.index != actor_index && member_iterator.index != exclude_actor_index && other_actor->input.vehicle_index == NONE)
		{
			real dist = distance3d(&other_actor->input.position.body_position, &actor->input.position.body_position);
			if (dist < closest_distance)
			{
				closest_distance = dist;
				best_index = member_iterator.index;
			}
		}
	}
	return best_index;
}

short behavior_vehicle_pickup_get_desire(long actor_index)
{
	short desire = _desire_none;
	actor_datum *actor = actor_get(actor_index);
	if (actor->meta.clump_index == NONE)
	{
		return desire;
	}
	else
	{
		clump_datum *clump = clump_get(actor->meta.clump_index);
		if (clump->num_members > 1)
		{
			match_assert(THIS_FILE, 1567, (actor->input.vehicle_index != NONE) && (actor->input.vehicle_driver_type > _actor_vehicle_driver_unknown));
			vehicle_datum *vehicle = vehicle_get(actor->input.vehicle_index);
			vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
			short occupied_gunner_seats = 0;
			short available_gunner_seats = 0;
			short open_seats = 0;
			for (short seat_index = 0; seat_index < vehicle_definition->unit.seats.count; seat_index++)
			{
				unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&vehicle_definition->unit.seats, seat_index, unit_seat);
				bool is_gunner = TEST_FLAG(seat->flags, _unit_seat_is_gunner_bit) || TEST_FLAG(seat->flags, _unit_seat_allows_weapons_bit);
				if (unit_seat_filled(actor->input.vehicle_index, seat_index))
				{
					if (is_gunner)
					{
						occupied_gunner_seats++;
					}
				}
				else
				{
					open_seats++;
					if (is_gunner)
					{
						available_gunner_seats++;
					}
				}
			}
			if (open_seats > 0)
			{
				if (occupied_gunner_seats == 0 && available_gunner_seats > 0)
				{
					desire = _desire_important;
				}
				else
				{
					desire = _desire_possible;
				}
			}
		}
		return desire;
	}
}

short behavior_vehicle_pickup_next(long actor_index, behavior_state *data, behavior_state *next_data)
{
	short result = k_behavior_return_continue;
	actor_datum *actor = actor_get(actor_index);
	actor_datum *pickup_actor = actor_try_and_get(data->vehicle_pickup.pickup_actor_index);
	if (pickup_actor == NULL)
	{
		result = k_behavior_return_none;
	}
	else if (data->vehicle_pickup.moving_to_actor)
	{
		vehicle_datum *vehicle = vehicle_get(actor->input.vehicle_index);
		vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
		real dist = distance3d(&actor->input.position.body_position, &pickup_actor->input.position.body_position);
		if (dist < vehicle_definition->vehicle.ai_pathfinding_radius * 2.0)
		{
			actor_move_halt(actor_index);
			behavior_vehicle_setup_impromptu(actor->input.vehicle_index, 11.0f, 14.0f, &next_data->joint.vehicle);
			result = _vehicle_behavior;
		}
	}
	return result;
}

bool behavior_vehicle_pickup_perform(long actor_index, behavior_state *data)
{
	bool success = true;
	actor_datum *actor = actor_get(actor_index);
	if (actor->meta.timeslice)
	{
		actor_datum *target = actor_get(data->vehicle_pickup.pickup_actor_index);
		data->vehicle_pickup.moving_to_actor = true;
		actor_find_pathfinding_location(data->vehicle_pickup.pickup_actor_index);
		if (target->input.pathfinding_surface_index != NONE)
		{
			success = actor_move_to_point(actor_index, &target->input.pathfinding_point, target->input.pathfinding_sector_index, NONE, false);
			if (!success && data->vehicle_pickup.select_new_actor)
			{
				data->vehicle_pickup.pickup_actor_index = pickup_select_actor(actor_index, data->vehicle_pickup.pickup_actor_index);
				success = data->vehicle_pickup.pickup_actor_index != NONE;
				data->vehicle_pickup.moving_to_actor = false;
			}
		}
		else
		{
			success = false;
		}
	}
	return success;
}

void behavior_vehicle_pickup_update(long actor_index, behavior_state *data)
{
}

void behavior_vehicle_pickup_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor_path_has_path(actor_index))
	{
		actor->orders.look.aim_type = _aim_type_default;
		actor->orders.look.aim_direction.type = _direction_specification_movement;
	}
	actor->orders.combat.shoot_at_target = false;
	actor->orders.move.stationary_crouch = false;
	actor->orders.move.moving_crouch = false;
	actor->orders.move.panicked = false;
	actor->orders.move.dive_into_cover = false;
	actor->orders.move.emerge_from_cover = false;
}

bool behavior_vehicle_pickup_activate(long actor_index, behavior_state *data)
{
	bool result = true;
	if (!data->vehicle_pickup.initialized)
	{
		data->vehicle_pickup.select_new_actor = true;
		data->vehicle_pickup.pickup_distance = 0.0f;
		data->vehicle_pickup.pickup_actor_index = pickup_select_actor(actor_index, NONE);
		data->vehicle_pickup.find_passenger = true;
		data->vehicle_pickup.initialized = true;
		result = data->vehicle_pickup.pickup_actor_index != NONE;
	}
	data->vehicle_pickup.moving_to_actor = false;
	return result;
}

short self_preserve_vehicle_exit_get_impulse(long actor_index, behavior_state *new_data)
{
	actor_datum *actor = actor_get(actor_index);
	vehicle_datum *vehicle = vehicle_get(actor->input.vehicle_index);
	if (vehicle->unit.driver_object_index == NONE)
	{
		unit_action_submit(actor->meta.unit_index, _unit_action_vehicle_exit);
	}
	return k_behavior_return_none;
}
