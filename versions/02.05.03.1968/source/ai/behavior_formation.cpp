/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_firing_position.h"
#include "ai/actor_moving.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_script.h"
#include "ai/ai_information.h"
#include "ai/behavior.h"
#include "ai/behavior_formation.h"
#include "ai/cl_engine.h"
#include "ai/firing_positions.h"
#include "ai/joint_behavior.h"
#include "ai/path.h"
#include "ai/props.h"
#include "ai/sector.h"
#include "ai/sector_geometry.h"
#include "ai/squads.h"
#include "math/real_math.h"
#include "scenario/scenario.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\behavior_formation.cpp"

/* ---------- globals */

long behavior_formation_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_asleep, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);

Joint_primitive_behavior formation_behavior(_formation_behavior, behavior_formation_condition_flags, behavior_formation_get_desire, behavior_formation_next, behavior_formation_activate, NULL, NONE, behavior_formation_perform, NULL, behavior_formation_control, behavior_formation_select_actors, 3, 10, 30);

/* ---------- code */

void behavior_formation_setup(long actor_index, short type, long ai_index, long point_ref, long point_ref_destination, formation_data *formation)
{
	formation->type = type;
	formation->valid = true;
	formation->ai_index = ai_index;
	formation->point_ref = point_ref;
	formation->point_ref_destination = point_ref_destination;
}

short behavior_formation_get_desire(long actor_index)
{
	long desire = _desire_none;
	joint_invitation_iterator invitation_iterator;
	joint_invitation_iterator_new(actor_index, _formation_behavior, &invitation_iterator);
	if (joint_invitation_iterator_next(&invitation_iterator) != NULL)
	{
		desire = _desire_important;
	}
	return desire;
}

short behavior_formation_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	short result = k_behavior_return_continue;
	joint_state_datum *jdata = joint_state_get(data->joint.jindex);
	if (jdata->participants[0].actor_index == NONE)
	{
		result = k_behavior_return_none;
	}
	return result;
}

long behavior_formation_activate(long actor_index, behavior_state *data)
{
	long jindex = NONE;
	bool result = false;
	joint_invitation_iterator iterator;
	joint_invitation_iterator_new(actor_index, _formation_behavior, &iterator);
	invitation_data *invitation;
	while ((invitation = joint_invitation_iterator_next(&iterator)) != NULL)
	{
		if (joint_accept(actor_index, iterator.invitation_index, data))
		{
			jindex = invitation->jindex;
			data->joint.formation.position_index = NONE;
			result = true;
			break;
		}
	}
	if (jindex == NONE)
	{
		jindex = joint_new(actor_index, data);
		if (jindex != NONE)
		{
			joint_state_datum *jdata = joint_state_get(jindex);
			data->joint.formation.position_index = 0;
			if (data->joint.formation.valid)
			{
				jdata->formation.formation_type = data->joint.formation.type;
				jdata->formation.point_ref = data->joint.formation.point_ref;
				jdata->formation.point_ref_destination = data->joint.formation.point_ref_destination;
			}
			else
			{
				data->joint.formation.ai_index = NONE;
				jdata->formation.formation_type = _formation_type_wedge;
				jdata->formation.point_ref = NONE;
			}
			jdata->formation.started = false;
			result = true;
		}
	}
	if (!result && jindex != NONE)
	{
		joint_withdraw(actor_index, data);
		jindex = NONE;
	}
	return jindex;
}

static bool formation_get_position(long lead_actor_index, short formation_type, short position_index, real_point2d const *anchor, real_vector2d const *facing, real_vector2d const *left_vector, real_point2d *position)
{
	bool result = true;
	match_assert(THIS_FILE, 0xa2, position);
	switch (formation_type)
	{
	case _formation_type_1x_column:
		point_from_line2d(anchor, facing, position_index * 0.45f, position);
		break;
	case _formation_type_wedge:
		{
			short row_index = (position_index + 1) / 2;
			point_from_line2d(anchor, facing, row_index * -0.225f, position);
			point_from_line2d(position, left_vector, (real)((row_index * 0.45f * 2.0f) * (position_index % 2 - 0.5)), position);
		}
		break;
	}
	return result;
}

static void formation_get_facing(joint_state_datum *jdata, real_vector2d *facing)
{
	if (valid_point_ref(jdata->formation.point_ref) && valid_point_ref(jdata->formation.point_ref_destination))
	{
		cs_point *point1 = cs_point_get(jdata->formation.point_ref);
		cs_point *point2 = cs_point_get(jdata->formation.point_ref_destination);
		vector_from_points2d((real_point2d *)&point1->position, (real_point2d *)&point2->position, facing);
		if (normalize2d(facing) == 0.0f)
		{
			*facing = *global_forward2d;
		}
	}
	else
	{
		match_assert(THIS_FILE, 0xdc, jdata->participants[0].actor_index != NONE);
		long lead_actor_index = jdata->participants[0].actor_index;
		actor_datum *lead_actor = actor_get(lead_actor_index);
		*facing = *(real_vector2d *)&lead_actor->input.facing_vector;
		if (normalize2d(facing) == 0.0f)
		{
			*facing = *global_forward2d;
		}
	}
}

static behavior_state *formation_member_get_state(joint_state_datum *jdata, short member_index)
{
	behavior_state *result = NULL;
	if (member_index >= 0 && member_index < jdata->num_members)
	{
		long actor_index = jdata->participants[member_index].actor_index;
		if (actor_index != NONE && jdata->participants[member_index].status == _joint_actor_accepted)
		{
			actor_datum *actor = actor_get(actor_index);
			if (actor->state.leaf_layer >= 0 && actor->state.leaf_layer < MAX_BEHAVIOR_LAYERS)
			{
				result = &actor->state.behavior_states[actor->state.leaf_layer];
				match_assert(THIS_FILE, 0xf9, result->behavior_index == _formation_behavior);
			}
		}
	}
	return result;
}

static short formation_member_get_position_index(short member_index, joint_state_datum *jdata)
{
	short result = NONE;
	behavior_state *bstate = formation_member_get_state(jdata, member_index);
	if (bstate != NULL)
	{
		result = bstate->joint.formation.position_index;
	}
	return result;
}

static short formation_get_member_in_position(joint_state_datum *jdata, short position_index)
{
	short result = NONE;
	for (short c = 0; c < MAX_JOINT_PARTICIPANTS; c++)
	{
		behavior_state *state = formation_member_get_state(jdata, c);
		if (state != NULL && state->joint.formation.position_index == position_index)
		{
			result = c;
			break;
		}
	}
	return result;
}

static short formation_find_position(long actor_index, behavior_state *state, joint_state_datum *jdata, real_point2d *anchor, real_vector2d *facing, real_vector2d *left_vector, real_point2d *position)
{
	short result = NONE;
	actor_datum *actor = actor_get(actor_index);
	if (state->joint.initiator)
	{
		result = 0;
	}
	else
	{
		real_point2d points[MAX_JOINT_PARTICIPANTS];
		real distances[MAX_JOINT_PARTICIPANTS];
		real best_distance = REAL_MAX;
		short best_index = NONE;
		for (short position_index = 1; position_index < jdata->num_members; position_index++)
		{
			if (formation_get_position(actor_index, jdata->formation.formation_type, position_index, anchor, facing, left_vector, &points[position_index]))
			{
				distances[position_index] = distance2d(&points[position_index], (real_point2d *)&actor->input.position.body_position);
				if (distances[position_index] < best_distance)
				{
					best_index = position_index;
					best_distance = distances[position_index];
				}
			}
			else
			{
				distances[position_index] = REAL_MAX;
			}
		}
		bool found = false;
		while (!found && best_index != NONE)
		{
			short current_owner = formation_get_member_in_position(jdata, best_index);
			if (current_owner != NONE)
			{
				long owner_actor_index = jdata->participants[current_owner].actor_index;
				actor_datum *owner = actor_get(owner_actor_index);
				if (distance2d(&points[best_index], (real_point2d *)&owner->input.position.body_position) + 0.1f > distances[best_index])
				{
					match_assert(THIS_FILE, 0x167, (owner->state.leaf_layer >= 0) && (owner->state.leaf_layer < MAX_BEHAVIOR_LAYERS));
					behavior_state *former_owner_state = &owner->state.behavior_states[owner->state.leaf_layer];
					match_assert(THIS_FILE, 0x169, former_owner_state->behavior_index == _formation_behavior);
					former_owner_state->joint.formation.position_index = NONE;
					found = true;
				}
			}
			else
			{
				found = true;
			}
			if (!found)
			{
				distances[best_index] = REAL_MAX;
				best_index = NONE;
				best_distance = REAL_MAX;
				for (short position_index = 1; position_index < jdata->num_members; position_index++)
				{
					if (distances[position_index] < best_distance)
					{
						best_index = position_index;
						best_distance = distances[position_index];
					}
				}
			}
		}
		if (best_index >= 0 && best_index < MAX_JOINT_PARTICIPANTS && position != NULL)
		{
			*position = points[best_index];
		}
		state->joint.formation.position_index = best_index;
		result = best_index;
	}
	return result;
}

bool behavior_formation_perform(long actor_index, behavior_state *data, joint_state_datum *jdata)
{
	bool success = true;
	actor_datum *actor = actor_get(actor_index);
	if (jdata->participants[0].actor_index == NONE)
	{
		success = false;
	}
	else if (jdata->status == _joint_status_started)
	{
		if (jdata->formation.started)
		{
			if (data->joint.initiator && actor->meta.timeslice)
			{
				if (valid_point_ref(jdata->formation.point_ref_destination))
				{
					cs_point *destination_point = cs_point_get(jdata->formation.point_ref_destination);
					if (actor_move_to_point(actor_index, &destination_point->position, destination_point->sector_index, NONE, false))
					{
					}
					else
					{
						success = false;
					}
				}
				else
				{
					if (!fp_ref_equals(actor->firing_positions.current_position_index, FP_REF_NONE) && actor->control.path.at_destination)
					{
						actor_discard_firing_position(actor_index, actor->firing_positions.current_position_index, false);
					}
					firing_position_evaluation_context evaluation_context;
					csmemset(&evaluation_context, 0, sizeof(evaluation_context));
					evaluation_context.evaluation_mode = _firing_point_evaluation_mode_guard;
					evaluation_context.allow_outside_range = true;
					evaluation_context.directional_driving = true;
					evaluation_context.maximum_search_range = 50.0f;
					path_state area_path_state;
					long previous_owner;
					bool area_path_valid;
					firing_position_ref new_firing_position_index = actor_select_firing_position(actor_index, &evaluation_context, NULL, &previous_owner, &area_path_state, &area_path_valid);
					new_firing_position_index = actor_change_firing_position(actor_index, new_firing_position_index, previous_owner, &area_path_state, area_path_valid);
					if (fp_ref_equals(new_firing_position_index, FP_REF_NONE))
					{
						success = false;
					}
				}
			}
		}
		else
		{
			bool valid_start;
			actor_datum *lead_actor;
			real_vector2d left_vector;
			real_point3d *anchor;
			long lead_actor_index;
			real_vector2d facing;
			long anchor_sector = NONE;
			valid_start = false;

			lead_actor_index = jdata->participants[0].actor_index;
			lead_actor = actor_get(lead_actor_index);

			if (jdata->formation.point_ref != NONE &&
				valid_point_ref(jdata->formation.point_ref) &&
				valid_point_ref(jdata->formation.point_ref_destination))
			{
				cs_point *point = cs_point_get(jdata->formation.point_ref);
				cs_point *destination = cs_point_get(jdata->formation.point_ref_destination);
				anchor = &point->position;
				vector_from_points2d((real_point2d *)&point->position, (real_point2d *)&destination->position, &facing);
				if (normalize2d(&facing) == 0.0f)
				{
					facing = *global_forward2d;
				}
				anchor_sector = point->sector_index;
				valid_start = true;
			}
			else
			{
				anchor = &lead_actor->input.position.body_position;
				facing.i = lead_actor->input.facing_vector.i;
				facing.j = lead_actor->input.facing_vector.j;
				if (normalize2d(&facing) == 0.0f)
				{
					facing = *global_forward2d;
				}
				anchor_sector = NONE;
			}

			left_vector.i = -facing.j;
			left_vector.j = facing.i;
			if (data->joint.initiator)
			{
				match_assert(THIS_FILE, 0x209, actor_index == lead_actor_index);
				bool ready = true;
				if (valid_start)
				{
					real dist = distance_squared2d((real_point2d *)anchor, (real_point2d *)&lead_actor->input.position.body_position);
					if (dist > 0.2f)
					{
						ready = false;
					}
					else
					{
						real dot = dot_product2d(&facing, (real_vector2d *)&lead_actor->input.facing_vector);
						if (1.0 - dot > 0.05f)
						{
							ready = false;
						}
					}
					if (!ready && actor->meta.timeslice)
					{
						match_assert(THIS_FILE, 0x226, anchor_sector != NONE);
						if (actor_move_to_point(actor_index, anchor, anchor_sector, NONE, false))
						{
						}
						else
						{
							success = false;
						}
					}
				}
				if (ready)
				{
					for (short member_index = 0; member_index < MAX_JOINT_PARTICIPANTS; member_index++)
					{
						if (jdata->participants[member_index].status == _joint_actor_accepted)
						{
							match_assert(THIS_FILE, 0x23a, jdata->participants[member_index].actor_index != NONE);
							if (jdata->participants[member_index].actor_index != actor_index)
							{
								short position_index = formation_member_get_position_index(member_index, jdata);
								if (position_index != NONE)
								{
									long other_actor_index = jdata->participants[member_index].actor_index;
									actor_datum *other_actor = actor_get(other_actor_index);
									real_point2d position;
									if (formation_get_position(
										actor_index,
										jdata->formation.formation_type,
										position_index,
										(real_point2d *)anchor,
										&facing,
										&left_vector,
										&position))
									{
										real dist = distance_squared2d(&position, (real_point2d *)&other_actor->input.position.body_position);
										if (dist > 0.2f)
										{
											ready = false;
											break;
										}

										real dot = dot_product2d(&facing, (real_vector2d *)&other_actor->input.facing_vector);
										if (1.0 - dot > 0.05f)
										{
											ready = false;
											break;
										}
									}
								}
								else
								{
									ready = false;
									break;
								}
							}
						}
					}
				}
				jdata->formation.started = ready;
			}
			else if (actor->meta.timeslice)
			{
				bool position_valid = false;
				real_point3d position;
				if (data->joint.formation.position_index == NONE)
				{
					if (formation_find_position(
						actor_index,
						data,
						jdata,
						(real_point2d *)anchor,
						&facing,
						&left_vector,
						(real_point2d *)&position) != NONE)
					{
						position_valid = true;
					}
				}
				else
				{
					position_valid = formation_get_position(
						actor_index,
						jdata->formation.formation_type,
						data->joint.formation.position_index,
						(real_point2d *)anchor,
						&facing,
						&left_vector,
						(real_point2d *)&position);
				}
				if (!position_valid)
				{
					success = false;
				}
				else
				{
					position.z = actor->input.position.body_position.z;
					long sector_ref = sector_index_from_point(global_pathfinding_data_get(), global_collision_bsp_get(), &position);
					if (sector_ref != NONE && actor_move_to_point(actor_index, &position, sector_ref, NONE, false))
					{
					}
					else
					{
						success = false;
					}
				}
			}
		}
	}
	return success;
}

bool formation_can_fire_on_target(long actor_index, short position_index, short formation_type, real_vector2d *facing, real_vector2d *left)
{
	bool result = false;
	switch (formation_type)
	{
	case _formation_type_1x_column:
	case _formation_type_2x_column:
	case _formation_type_3x_column:
	case _formation_type_4x_column:
	case _formation_type_wall:
		result = true;
		break;
	case _formation_type_wedge:
		if (position_index == 0)
		{
			result = true;
		}
		else
		{
			actor_datum *actor = actor_get(actor_index);
			match_assert(THIS_FILE, 0x2ce, actor->target.target_prop_index != NONE);
			prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
			prop_state *state = prop_state_get(pref);
			real_vector2d target_vector;
			vector_from_points2d((real_point2d *)&actor->input.position.body_position, (real_point2d *)&state->body_position, &target_vector);
			if (normalize2d(&target_vector) != 0.0f)
			{
				real dot = dot_product2d(facing, &target_vector);
				if ((position_index % 2) == 0)
				{
					if (dot_product2d(&target_vector, left) > 0.0f)
					{
						result = dot >= 0.9f;
					}
					else
					{
						result = true;
					}
				}
				else
				{
					if (dot_product2d(&target_vector, left) < 0.0f)
					{
						result = dot >= 0.9f;
					}
					else
					{
						result = true;
					}
				}
			}
		}
		break;
	}
	return result;
}

void behavior_formation_control(long actor_index, behavior_state *data, joint_state_datum *jdata)
{
	actor_datum *actor = actor_get(actor_index);
	if (jdata->participants[0].actor_index == NONE)
	{
		return;
	}
	actor_datum *lead_actor = actor_get(jdata->participants[0].actor_index);
	real_point2d *anchor = (real_point2d *)&lead_actor->input.position.body_position;
	real_vector2d facing;
	facing.i = lead_actor->input.facing_vector.i;
	facing.j = lead_actor->input.facing_vector.j;
	normalize2d(&facing);
	real_vector2d left_vector;
	left_vector.i = -facing.j;
	left_vector.j = facing.i;
	if (jdata->formation.started)
	{
		if (!data->joint.initiator)
		{
			if (actor->control.path.path.valid)
			{
				actor_move_halt(actor_index);
			}
			if (lead_actor->control.moving)
			{
				real_point3d position;
				if (formation_get_position(
					actor_index,
					jdata->formation.formation_type,
					data->joint.formation.position_index,
					anchor,
					&facing,
					&left_vector,
					(real_point2d *)&position))
				{
					real_vector2d target_vector;
					vector_from_points2d((real_point2d *)&actor->input.position.body_position, (real_point2d *)&position, &target_vector);
					real distance = normalize2d(&target_vector);
					real dot = dot_product2d(&target_vector, (real_vector2d *)&lead_actor->input.facing_vector);
					if (dot < 0.5f)
					{
						actor_move_halt(actor_index);
					}
					else
					{
						actor->orders.move.override_movement_direction = true;
						set_real_vector3d(&actor->orders.move.override_movement_direction_vector, target_vector.i, target_vector.j, 0.0f);
					}
				}
			}
		}
		if (actor->state.combat_status >= _actor_combat_status_visible)
		{
			if (data->joint.formation.position_index != NONE)
			{
				actor->orders.combat.shoot_at_target = formation_can_fire_on_target(
					actor_index,
					data->joint.formation.position_index,
					jdata->formation.formation_type,
					&facing,
					&left_vector);
			}
			else
			{
				actor->orders.combat.shoot_at_target = false;
			}
			actor->orders.look.aim_type = _aim_type_facing;
			actor->orders.look.aim_direction.type = _direction_specification_target;
		}
		actor->orders.move.moving_crouch = true;
		actor->orders.move.stationary_crouch = true;
	}
	else
	{
		actor->orders.move.destination.destination_tolerance = 0.2f;
		if (actor->control.path.at_destination)
		{
			real_vector3d facing3d;
			formation_get_facing(jdata, (real_vector2d *)&facing3d);
			facing3d.k = 0.0f;
			actor->orders.look.aim_type = _aim_type_facing;
			actor->orders.look.aim_direction.type = _direction_specification_vector;
			actor->orders.look.aim_direction.vector = facing3d;
			actor->orders.look.face_exactly = true;
		}
		else if (actor->state.combat_status >= _actor_combat_status_visible)
		{
			actor->orders.combat.shoot_at_target = false;
			actor->orders.look.aim_type = _aim_type_facing;
			actor->orders.look.aim_direction.type = _direction_specification_target;
		}
	}
}

short behavior_formation_select_actors(long actor_index, long jindex, behavior_state *data, ai_information_data *info)
{
	short actor_count = 0;
	actor_datum *actor = actor_get(actor_index);
	if (data->joint.formation.ai_index != NONE)
	{
		ai_index_actor_iterator iterator;
		ai_index_actor_iterator_new(data->joint.formation.ai_index, &iterator);
		actor_datum *other_actor;
		while ((other_actor = ai_index_actor_iterator_next(&iterator)) != NULL)
		{
			if (other_actor != actor && actor->meta.type == other_actor->meta.type)
			{
				if (invite_actor(actor_index, iterator.actor_index, jindex, _desire_important, 1.0f))
				{
					actor_count++;
				}
			}
		}
	}
	else if (actor->meta.squad_index != NONE)
	{
		squad_actor_iterator iterator;
		squad_actor_iterator_new(&iterator, actor->meta.squad_index);
		actor_datum *other_actor;
		while ((other_actor = squad_actor_iterator_next(&iterator)) != NULL)
		{
			if (other_actor != actor && actor->meta.type == other_actor->meta.type)
			{
				if (invite_actor(actor_index, iterator.index, jindex, _desire_important, 1.0f))
				{
					actor_count++;
				}
			}
		}
	}
	return actor_count;
}
