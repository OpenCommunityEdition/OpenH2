/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actions.h"
#include "ai/actor_moving.h"
#include "ai/actor_structures.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_communication.h"
#include "ai/ai_debug.h"
#include "ai/behavior.h"
#include "ai/behavior_misc.h"
#include "ai/behavior_structures.h"
#include "ai/behavior_vehicle.h"
#include "ai/character_definitions.h"
#include "ai/props.h"
#include "ai/sector.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "game/game_time.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "tag_files/string_ids.h"
#include "units/unit_action_system.h"
#include "units/unit_definitions.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\actions.cpp"

/* ---------- types */

struct dive_animation_possibility
{
	long animation_impulse;
	short animation_direction;
	real weight;
};

/* ---------- globals */

static dive_animation_possibility const k_dive_possibilities[] =
{
	{ _string_id_dive_left, _actor_evade_left, 1.5f },
	{ _string_id_evade_left, _actor_evade_left, 0.0f },
	{ _string_id_dive_right, _actor_evade_right, 1.5f },
	{ _string_id_evade_right, _actor_evade_right, 0.0f },
	{ _string_id_dive_front, _actor_evade_forward, 1.5f },
	{ _string_id_dive_back, _actor_evade_back, 1.5f },
	{ NONE, NONE, 0.0f }
};

real_argb_color global_temporary_render_color;

/* ---------- code */

void actor_behavior_update(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	short bindex = actor->state.behavior_states[actor->state.leaf_layer].behavior_index;

	match_assert(THIS_FILE, 70, action_valid(bindex));

	Behavior_header *primitive_header = global_behavior_list[bindex];

	if (primitive_header->type == _behavior_type_primitive)
	{
		Primitive_behavior *primitive = (Primitive_behavior *)primitive_header;

		if (primitive->update)
		{
			primitive->update(actor_index, &actor->state.behavior_states[actor->state.leaf_layer]);
		}
	}
}

void actor_behavior_control(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	short bindex = actor->state.behavior_states[actor->state.leaf_layer].behavior_index;

	match_assert(THIS_FILE, 89, action_valid(bindex));

	Behavior_header *leaf_header = global_behavior_list[bindex];

	if (leaf_header->type == _behavior_type_primitive)
	{
		Primitive_behavior *leaf = (Primitive_behavior *)leaf_header;

		if (leaf->control)
		{
			leaf->control(actor_index, &actor->state.behavior_states[actor->state.leaf_layer]);
		}
	}
}

bool actor_action_handle_panic_from_surprise(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	bool result = false;

	if (actor->stimuli.was_surprised)
	{
		if (actor->stimuli.panic_type == _actor_panic_none || actor->stimuli.panic_prop_index == NONE)
		{
			actor->stimuli.panic_prop_index = actor->stimuli.surprise_prop_index;
		}

		actor->stimuli.panic_type = MAX(actor->stimuli.panic_type, _actor_panic_surprise);
		actor->stimuli.was_surprised = false;
		result = true;
	}

	match_assert(THIS_FILE, 218, (actor->stimuli.panic_type == 0) || (actor->stimuli.panic_prop_index != 0x00000000));

	return result;
}

bool actor_action_handle_panic_from_damage(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	bool result = false;

	match_assert(THIS_FILE, 243, (actor->stimuli.panic_type == 0) || (actor->stimuli.panic_prop_index != 0x00000000));

	return result;
}

bool actor_action_handle_panic_from_burning_to_death(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	bool result = false;

	if (actor->input.burning_to_death)
	{
		long panic_prop_index = NONE;

		if (actor->meta.unit_index != NONE)
		{
			unit_datum *unit = unit_get(actor->meta.unit_index);
			long responsible_unit_index = ai_get_responsible_unit(unit->unit.flaming_death_attacker_object_index, true);

			if (responsible_unit_index != NONE)
			{
				panic_prop_index = prop_ref_get_active_by_unit_index(actor_index, responsible_unit_index);
			}
		}

		if (actor->stimuli.panic_type == _actor_panic_none || actor->stimuli.panic_prop_index == NONE)
		{
			actor->stimuli.panic_prop_index = panic_prop_index;
		}

		actor->stimuli.panic_type = MAX(actor->stimuli.panic_type, _actor_panic_burning_to_death);
		result = true;
	}

	return result;
}

bool actor_action_handle_panic_from_attached_projectiles(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	bool result = false;

	if (actor->input.attached_projectile_index != NONE)
	{
		object_datum *projectile = object_try_and_get(actor->input.attached_projectile_index);
		long panic_prop_index = NONE;

		if (projectile)
		{
			long responsible_unit_index = ai_get_responsible_unit(projectile->object.owner_object_index, true);

			if (responsible_unit_index != NONE)
			{
				panic_prop_index = prop_ref_get_active_by_unit_index(actor_index, responsible_unit_index);
			}
		}

		if (actor->stimuli.panic_type == _actor_panic_none || actor->stimuli.panic_prop_index == NONE)
		{
			actor->stimuli.panic_prop_index = panic_prop_index;
		}

		actor->stimuli.panic_type = MAX(actor->stimuli.panic_type, _actor_panic_delayed_projectile_attached_to_us);
		result = true;
	}

	return result;
}

bool actor_action_handle_panic_from_attached_melee_attackers(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	bool result = false;

	if (actor->input.attached_melee_attackers)
	{
		actor->stimuli.panic_type = MAX(actor->stimuli.panic_type, _actor_panic_melee_attached_to_us);
		actor->stimuli.panic_prop_index = NONE;
		result = true;
	}

	return result;
}

bool actor_action_find_escape_from_danger(long actor_index, short *escape_direction_reference, real *escape_distance_reference, real_vector2d *alignment_vector_reference, bool *escape_is_ledge_reference)
{
	actor_datum *actor = actor_get(actor_index);
	unit_datum *unit = unit_get(actor->meta.unit_index);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	bool can_escape = false;
	bool escape_is_ledge = false;
	short escape_direction = NONE;
	real dive_distance = unit_definition->unit.dive_distance;
	real_vector2d alignment_vector;

	match_assert(THIS_FILE, 349, actor->danger_zone.danger_type > _actor_danger_zone_none);

	if (dive_distance > 0.0f)
	{
		real_vector3d danger_vector;
		real_point3d left_point;
		real_point3d right_point;
		real_vector3d left_vector;
		real_vector3d right_vector;
		real left_dist;
		real right_dist;
		bool can_move_left;
		bool can_escape_left;
		bool left_is_ledge;
		bool can_move_right;
		bool can_escape_right;
		bool right_is_ledge;
		path_collision_result collision_result;
		real ledge_height;

		set_real_vector2d(&alignment_vector, -actor->danger_zone.velocity.i, -actor->danger_zone.velocity.j);

		if (normalize2d(&alignment_vector) < 1.0f / TICKS_PER_SECOND)
		{
			vector_from_points2d((real_point2d *)&actor->input.position.body_position, (real_point2d *)&actor->danger_zone.position, &alignment_vector);

			if (normalize2d(&alignment_vector) == 0.0f)
			{
				alignment_vector = *(real_vector2d *)&actor->input.facing_vector;

				if (normalize2d(&alignment_vector) == 0.0f)
				{
					alignment_vector = *global_forward2d;
				}
			}
		}

		ledge_height = 0.0f;
		vector_from_points3d(&actor->danger_zone.position, &actor->danger_zone.predict_danger_position, &danger_vector);
		set_real_vector3d(&left_vector, -alignment_vector.j, alignment_vector.i, 0.0f);
		set_real_vector3d(&right_vector, alignment_vector.j, -alignment_vector.i, 0.0f);
		point_from_line3d(&actor->input.position.body_position, &left_vector, dive_distance, &left_point);
		point_from_line3d(&actor->input.position.body_position, &right_vector, dive_distance, &right_point);

		can_move_left = actor_move_try_evasion_vector(actor_index, (real_vector2d *)&left_vector, dive_distance, ledge_height, &left_is_ledge, &collision_result);
		left_dist = point_to_line_distance3d(&left_point, &actor->danger_zone.position, &danger_vector);
		can_escape_left = can_move_left && left_dist > actor->danger_zone.danger_radius;

		can_move_right = actor_move_try_evasion_vector(actor_index, (real_vector2d *)&right_vector, dive_distance, ledge_height, &right_is_ledge, &collision_result);
		right_dist = point_to_line_distance3d(&right_point, &actor->danger_zone.position, &danger_vector);
		can_escape_right = can_move_right && right_dist > actor->danger_zone.danger_radius;

		if (can_move_left)
		{
			if (can_move_right)
			{
				real left_better_amount = left_dist - right_dist;

				if (left_is_ledge > right_is_ledge || can_escape_left > can_escape_right || left_better_amount > 0.3f)
				{
					escape_direction = _actor_evade_left;
					escape_is_ledge = left_is_ledge;
					can_escape = true;
				}
				else if (right_is_ledge > left_is_ledge || can_escape_right > can_escape_left || left_better_amount < -0.3f)
				{
					escape_direction = _actor_evade_right;
					escape_is_ledge = right_is_ledge;
					can_escape = true;
				}
				else
				{
					escape_direction = _actor_evade_random_side;
					escape_is_ledge = left_is_ledge;
					can_escape = can_escape_left;
				}
			}
			else
			{
				escape_direction = _actor_evade_left;
				escape_is_ledge = left_is_ledge;
				can_escape = can_escape_left;
			}
		}
		else if (can_move_right)
		{
			escape_direction = _actor_evade_right;
			escape_is_ledge = right_is_ledge;
			can_escape = can_escape_right;
		}
	}

	match_assert(THIS_FILE, 441, escape_direction_reference && escape_distance_reference && alignment_vector_reference);

	*escape_direction_reference = escape_direction;
	*escape_distance_reference = dive_distance;
	*escape_is_ledge_reference = escape_is_ledge;
	*alignment_vector_reference = alignment_vector;

	return can_escape;
}

bool actor_action_try_to_throw_grenade(long actor_index, bool known_trajectory)
{
	actor_datum *actor = actor_get(actor_index);
	unit_datum *unit = unit_get(actor->meta.unit_index);
	bool result = false;

	if (unit_is_busy(actor->meta.unit_index) || unit->object.current_body_damage > 0.0f)
	{
	}
	else
	{
		prop_ref_datum *prop_ref = prop_ref_get(actor->target.target_prop_index);
		prop_state *state = prop_state_get(prop_ref);

		if (!known_trajectory && !behavior_plan_grenade_throw(actor_index, &state->body_position, actor->target.target_prop_index))
		{
		}
		else if (actor->control.grenade_trying_to_throw)
		{
			real_vector2d grenade_target_direction;

			vector_from_points2d((real_point2d *)&actor->input.position.body_position, (real_point2d *)&actor->control.grenade_current_target, &grenade_target_direction);

			if (normalize2d(&grenade_target_direction) > 0.0f &&
				dot_product2d(&grenade_target_direction, (real_vector2d *)&actor->input.facing_vector) >= 0.0f)
			{
				actor->orders.combat.throw_grenade = true;
				actor->control.grenade_trying_to_throw = false;
				result = true;
			}
		}
	}

	if (!result)
	{
		actor->control.grenade_trying_to_throw = false;
	}

	return result;
}

bool actor_action_try_to_evade(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	bool evaded = false;

	if (actor->input.vehicle_index == NONE &&
		!actor_move_animation_busy(actor_index) &&
		!actor->control.moving &&
		actor->target.target_prop_index != NONE)
	{
		unit_datum *unit = unit_get(actor->meta.unit_index);
		unit_definition *unit_definition = unit_definition_get(unit->definition_index);
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		prop_view *view = prop_view_get(pref);

		if (view && unit_definition->unit.evade_distance > 0.0f)
		{
			real facing_dot_product;
			character_general_properties *general_properties = character_definition_general_properties_get(actor->meta.character_definition_index);

			match_assert(THIS_FILE, 525, general_properties);

			if (TEST_FLAG(general_properties->flags, _character_general_flying_bit))
			{
				facing_dot_product = dot_product3d(&view->actor_to_prop, &actor->input.facing_vector);
			}
			else
			{
				real_vector2d target_direction = *(real_vector2d *)&view->actor_to_prop;

				if (normalize2d(&target_direction) > 0.0f)
				{
					facing_dot_product = dot_product2d(&target_direction, (real_vector2d *)&actor->input.facing_vector);
				}
				else
				{
					facing_dot_product = 1.0f;
				}
			}

			if (facing_dot_product > 0.4f)
			{
				short evade_direction = _actor_evade_random_side;
				real_vector2d alignment_vector = *(real_vector2d *)&view->actor_to_prop;
				bool evasion_is_ledge;
				bool evasion_success;
				path_collision_result collision_result;

				if (normalize2d(&alignment_vector) == 0.0f)
				{
					alignment_vector = *(real_vector2d *)&actor->input.facing_vector;
				}

				evasion_success = actor_move_try_evasion_direction(actor_index, &alignment_vector, unit_definition->unit.evade_distance, &evade_direction, 0.0f, &evasion_is_ledge, &collision_result);

				if (evasion_success)
				{
					long impulse_id;

					if (evade_direction == _actor_evade_right)
					{
						impulse_id = _string_id_evade_right;
					}
					else
					{
						match_assert(THIS_FILE, 572, evade_direction == _actor_evade_left);
						impulse_id = _string_id_evade_left;
					}

					if (unit_action_test_impulse(actor->meta.unit_index, impulse_id))
					{
						evaded = unit_action_submit_impulse(actor->meta.unit_index, impulse_id, &alignment_vector);
					}
				}
			}
		}
	}

	return evaded;
}

bool actor_action_try_to_dive(long actor_index, short escape_direction, real dive_distance, real_vector2d *alignment_vector, real maximum_ledge_height)
{
	path_collision_result collision_result;
	actor_datum *actor = actor_get(actor_index);
	actor_debug_info *actor_debug = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];
	bool result = false;
	bool dive_off_ledge = false;

	actor_debug->dive_decision_time = game_time_get();

	if (actor->input.vehicle_index != NONE ||
		!actor_move_try_evasion_direction(actor_index, alignment_vector, dive_distance, &escape_direction, maximum_ledge_height, &dive_off_ledge, &collision_result))
	{
		actor_debug->dive_decision = _dive_cannot_move;
	}
	else
	{
		real animation_desire[4];
		real_vector2d evade_vector;
		real_vector2d left_animation_alignment;

		switch (escape_direction)
		{
			case _actor_evade_left:
				set_real_vector2d(&evade_vector, -alignment_vector->j, alignment_vector->i);
				break;

			case _actor_evade_right:
				set_real_vector2d(&evade_vector, alignment_vector->j, -alignment_vector->i);
				break;

			case _actor_evade_forward:
				set_real_vector2d(&evade_vector, alignment_vector->i, alignment_vector->j);
				break;

			case _actor_evade_back:
				set_real_vector2d(&evade_vector, alignment_vector->i, alignment_vector->j);
				break;

			default:
				match_vassert(THIS_FILE, 645, false, NULL);
				break;
		}

		set_real_vector2d(&left_animation_alignment, -actor->input.facing_vector.j, actor->input.facing_vector.i);
		animation_desire[_actor_evade_forward] = dot_product2d((real_vector2d *)&actor->input.facing_vector, &evade_vector);
		animation_desire[_actor_evade_left] = dot_product2d(&left_animation_alignment, &evade_vector);
		animation_desire[_actor_evade_back] = -animation_desire[_actor_evade_forward];
		animation_desire[_actor_evade_right] = -animation_desire[_actor_evade_left];

		{
			long best_animation_impulse = NONE;
			short best_animation_direction = NONE;
			real best_animation_weight = -0.5f;
			dive_animation_possibility const *possibility;

			for (possibility = k_dive_possibilities; possibility->animation_impulse != NONE; possibility++)
			{
				match_assert(THIS_FILE, 671, (possibility->animation_direction >= 0) && (possibility->animation_direction < 4));

				if (animation_desire[possibility->animation_direction] + possibility->weight > best_animation_weight &&
					unit_action_test_impulse(actor->meta.unit_index, possibility->animation_impulse))
				{
					best_animation_impulse = possibility->animation_impulse;
					best_animation_direction = possibility->animation_direction;
					best_animation_weight = animation_desire[possibility->animation_direction] + possibility->weight;
				}
			}

			if (best_animation_impulse == NONE)
			{
				actor_debug->dive_decision = _dive_no_animation;
			}
			else
			{
				real_vector2d animation_alignment_vector;

				switch (best_animation_direction)
				{
					case _actor_evade_left:
						set_real_vector2d(&animation_alignment_vector, evade_vector.j, -evade_vector.i);
						break;

					case _actor_evade_right:
						set_real_vector2d(&animation_alignment_vector, -evade_vector.j, evade_vector.i);
						break;

					case _actor_evade_forward:
						set_real_vector2d(&animation_alignment_vector, evade_vector.i, evade_vector.j);
						break;

					case _actor_evade_back:
						set_real_vector2d(&animation_alignment_vector, evade_vector.i, evade_vector.j);
						break;

					default:
						match_vassert(THIS_FILE, 718, false, NULL);
						break;
				}

				result = unit_action_submit_impulse(actor->meta.unit_index, best_animation_impulse, &animation_alignment_vector);

				if (result)
				{
					ai_communication_event(_ai_communication_dive, actor->meta.unit_index, NONE, NONE, NONE, NULL);
					actor_debug->dive_decision = _dive_success;
				}
				else
				{
					actor_debug->dive_decision = _dive_animation_failure;
				}
			}
		}
	}

	return result;
}

bool actor_action_try_to_enter_vehicle(long actor_index, long vehicle_index, char const *seat_substring_name, short seat_desire_type, short precomputed_seat_count, short *precomputed_seat_indices, behavior_state *new_state_data)
{
	actor_datum *actor = actor_get(actor_index);
	bool handled = false;
	short seat_count = 0;
	short *seat_indices;
	short seat_indices_new[32];
	short seat_index;

	if (!precomputed_seat_indices)
	{
		seat_indices = seat_indices_new;
		seat_count = vehicle_scripting_find_available_seats(vehicle_index, seat_substring_name, seat_desire_type, seat_indices, NUMBEROF(seat_indices_new));
	}
	else
	{
		seat_count = precomputed_seat_count;
		seat_indices = precomputed_seat_indices;
	}

	for (seat_index = 0; seat_index < seat_count; seat_index++)
	{
		short seat = seat_indices[seat_index];

		if (seat != NONE && unit_has_animation_to_enter_seat(actor->meta.unit_index, vehicle_index, seat))
		{
			behavior_vehicle_setup_specific(vehicle_index, seat, &new_state_data->joint.vehicle);
			handled = true;
			break;
		}
	}

	return handled;
}

pursuit_location *actor_get_pursuit_location(long actor_index)
{
	error(_error_silent, "WARNING: deprecated actor_get_pursuit_location called (tell naimad)");

	return NULL;
}

bool actors_searching_same_position(long actor_index, long friend_actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	actor_datum *friend_actor = actor_get(friend_actor_index);
	pursuit_location *actor_search_location = actor_get_pursuit_location(actor_index);
	pursuit_location *friend_search_location = actor_get_pursuit_location(friend_actor_index);
	bool result = false;

	if (actor_search_location && friend_search_location)
	{
		if (actor_search_location->type == _pursuit_location_target && friend_search_location->type == _pursuit_location_target)
		{
			prop_ref_datum *prop = PROP_REF_TRY_AND_GET(actor->target.target_prop_index);
			prop_ref_datum *friend_prop = PROP_REF_TRY_AND_GET(friend_actor->target.target_prop_index);

			if (prop && friend_prop)
			{
				prop_state *state = prop_state_get(prop);
				prop_state *friend_state = prop_state_get(friend_prop);

				result = distance_squared3d(&state->body_position, &friend_state->body_position) < 0.7f * 0.7f;
			}
		}
		else if (actor_search_location->type == _pursuit_location_position && friend_search_location->type == _pursuit_location_position)
		{
			result = fp_ref_equals(actor_search_location->firing_position_index, friend_search_location->firing_position_index);
		}
	}

	return result;
}

real_argb_color const *actor_action_debug_color(long actor_index)
{
	global_temporary_render_color = *global_real_argb_black;

	return &global_temporary_render_color;
}
