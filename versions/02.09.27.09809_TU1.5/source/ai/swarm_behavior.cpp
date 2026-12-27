/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_creatures.h"
#include "ai/behavior.h"
#include "ai/character_definitions.h"
#include "ai/clump.h"
#include "ai/props.h"
#include "ai/swarms.h"
#include "creatures/creatures.h"
#include "game/game_time.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/render_models.h"
#include "objects/objects.h"
#include "tag_files/string_ids.h"
#include "units/unit_action_system.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\ai\\swarm_behavior.cpp"

enum
{
	_swarm_resurrect_timer = 0
};

const short k_swarm_root_child_count = 6;
static short _actor_action_null = -1;
static short _actor_action_continue = -2;

/* ---------- prototypes */

short infect_get_impulse(long actor_index, behavior_state *new_data);
static bool infect_get_marker(long actor_index, long object_index, object_marker *marker, bool *out_front);
static bool prop_ref_infectable(long pref_index);
static short resurrection_allowed(long actor_index);
static short behavior_swarm_scatter_get_desire(long actor_index);
static void behavior_swarm_scatter_deactivate(long actor_index, behavior_state *data);
static short behavior_swarm_scatter_next(long actor_index, behavior_state *data, behavior_state *next_data);
static void behavior_swarm_scatter_control(long actor_index, behavior_state *data);
static short behavior_swarm_attack_get_desire(long actor_index);
static short behavior_swarm_attack_next(long actor_index, behavior_state *data, behavior_state *next_data);
static void behavior_swarm_attack_control(long actor_index, behavior_state *data);
static short behavior_support_attack_get_desire(long actor_index);
static bool support_attackers(long actor_index, real radius);
static short behavior_support_attack_next(long actor_index, behavior_state *data, behavior_state *next_data);
static void behavior_support_attack_control(long actor_index, behavior_state *data);
static short behavior_swarm_root_get_desire(long actor_index);
static short behavior_swarm_root_decide(long actor_index, short layer, behavior_state *new_state_data);

/* ---------- globals */

static long swarm_scatter_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_active, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);
static long swarm_attack_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_active, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);

long support_attack_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_active, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);
long infect_impulse_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_active, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);

child_entry behavior_swarm_root_children[k_swarm_root_child_count] =
{
	{ _obey_behavior, true, NONE, 0.0f, NULL, _child_entry_pre },
	{ _infect_impulse, true, _swarm_resurrect_timer, 1.0f, NULL, _child_entry_pre },
	{ _swarm_scatter_behavior, true, NONE, 0.0f, NULL, _child_entry_pre },
	{ _support_attack_behavior, true, NONE, 0.0f, NULL, _child_entry_pre },
	{ _swarm_attack_behavior, true, NONE, 0.0f, NULL, _child_entry_pre },
	{ _guard_behavior, true, NONE, 0.0f, NULL, _child_entry_pre }
};

Primitive_behavior swarm_scatter_behavior(
	_swarm_scatter_behavior,
	swarm_scatter_condition_flags,
	behavior_swarm_scatter_get_desire,
	behavior_swarm_scatter_next,
	NULL,
	behavior_swarm_scatter_deactivate,
	NONE,
	NULL,
	NULL,
	behavior_swarm_scatter_control);

Primitive_behavior swarm_attack_behavior(
	_swarm_attack_behavior,
	swarm_attack_condition_flags,
	behavior_swarm_attack_get_desire,
	behavior_swarm_attack_next,
	NULL,
	NULL,
	NONE,
	NULL,
	NULL,
	behavior_swarm_attack_control);

Primitive_behavior support_attack_behavior(
	_support_attack_behavior,
	support_attack_condition_flags,
	behavior_support_attack_get_desire,
	behavior_support_attack_next,
	NULL,
	NULL,
	NONE,
	NULL,
	NULL,
	behavior_support_attack_control);

Behavior_impulse infect_impulse(
	_infect_impulse,
	infect_impulse_condition_flags,
	infect_get_impulse);

Mutex_group swarm_root_behavior(
	_swarm_root_behavior,
	NONE,
	behavior_swarm_root_get_desire,
	NULL,
	NULL,
	NULL,
	NONE,
	behavior_swarm_root_decide,
	k_swarm_root_child_count,
	behavior_swarm_root_children);

/* ---------- public code */

short infect_get_impulse(long actor_index, behavior_state *new_data)
{
	if (resurrection_allowed(actor_index))
	{
		real nearest_distance_sq = k_real_max;
		long best_pref_index = NONE;
		short best_front;
		actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
		actor_prop_ref_iterator iterator;
		prop_ref_datum *pref;

		actor_prop_ref_iterator_new(&iterator, actor_index);

		match_assert(THIS_FILE, 394, actor->meta.swarm && (actor->meta.swarm_index != NONE));

		while ((pref = actor_prop_ref_iterator_next(&iterator)) != NULL)
		{
			if (prop_ref_infectable(iterator.index))
			{
				prop_datum *cprop = prop_get(pref->prop_index);

				if (!cprop->resurrecting)
				{
					object_marker marker;
					bool front;

					if (infect_get_marker(actor_index, pref->object_index, &marker, &front))
					{
						real distance_sq = distance_squared3d(&actor->input.position.body_position, &marker.matrix.position);

						if (distance_sq < nearest_distance_sq)
						{
							nearest_distance_sq = distance_sq;
							best_pref_index = iterator.index;
							best_front = front;
						}
					}
				}
			}
		}

		if (best_pref_index != NONE)
		{
			prop_ref_datum *pref = DATUM_GET(prop_ref_data, best_pref_index, prop_ref_datum);
			prop_datum *cprop = prop_get(pref->prop_index);
			long best_creature_index = NONE;
			real best_distance_sq = k_real_max;
			real_point3d origin;

			{
				swarm_creature_iterator creature_iterator;
				creature_datum *creature;

				swarm_creature_iterator_new(actor->meta.swarm_index, &creature_iterator);
				object_get_origin(pref->object_index, &origin);

				while ((creature = swarm_creature_iterator_next(&creature_iterator)) != NULL)
				{
					swarm_creature_state *creature_state = creature->creature.ai_state_type == _ai_creature_state_swarm
						? (swarm_creature_state *)OBJECT_HEADER_BLOCK_GET(creature_iterator.creature_index, creature, &creature->creature.ai_state_storage)
						: NULL;

					if (creature_state != NULL
						&& creature->object.parent_object_index == NONE
						&& creature_state->infection_target_pref_index == NONE)
					{
						real_point3d creature_position;

						object_get_origin(creature_iterator.creature_index, &creature_position);

						real distance_sq = distance_squared3d(&creature_position, &origin);

						if (distance_sq < best_distance_sq)
						{
							best_distance_sq = distance_sq;
							best_creature_index = creature_iterator.creature_index;
						}
					}
				}
			}

			if (best_creature_index != NONE)
			{
				creature_datum *best_creature = creature_get(best_creature_index);
				swarm_creature_state *creature_state = best_creature->creature.ai_state_type == _ai_creature_state_swarm
					? (swarm_creature_state *)OBJECT_HEADER_BLOCK_GET(best_creature_index, best_creature, &best_creature->creature.ai_state_storage)
					: NULL;

				match_assert(THIS_FILE, 463, creature_state);

				creature_state->infection_target_pref_index = best_pref_index;
				creature_state->infection_target_type = best_front ? _unit_resurrect_front : _unit_resurrect_back;
				cprop->resurrecting = true;
			}
		}
	}

	return _actor_action_null;
}

/* ---------- private code */

static bool infect_get_marker(long actor_index, long object_index, object_marker *marker, bool *out_front)
{
	bool found = false;
	bool front = false;

	match_assert(THIS_FILE, 298, marker);

	if (object_get_markers_by_string_id(object_index, _string_id_infection_front, marker, 1) > 0
		&& dot_product3d(&marker->matrix.forward, global_up3d) > 0.0f)
	{
		found = true;
		front = true;
	}

	if (!found
		&& object_get_markers_by_string_id(object_index, _string_id_infection_back, marker, 1) > 0
		&& dot_product3d(&marker->matrix.forward, global_up3d) > 0.0f)
	{
		found = true;
		front = false;
	}

	if (out_front != NULL)
	{
		*out_front = front;
	}

	return found;
}

static bool prop_ref_infectable(long pref_index)
{
	bool result = false;
	prop_ref_datum *pref = DATUM_GET(prop_ref_data, pref_index, prop_ref_datum);

	if ((pref->status >= _prop_status_acknowledged && pref->status <= _prop_status_becoming_orphaned)
		&& pref->type == _prop_type_friend_body)
	{
		object_datum *object = (object_datum *)object_get_and_verify_type(pref->object_index, _object_mask_all);

		if (object->object.damage_flags.test(_object_dead_bit)
			&& object->object.object_identifier.get_type() == _object_type_biped)
		{
			if (object->object.inhibited_flags.test(_object_melee_attack_inhibited_bit)
				&& object->object.inhibited_flags.test(_object_ranged_attack_inhibited_bit))
			{
			}
			else
			{
				result = true;
			}
		}
	}

	return result;
}

static short resurrection_allowed(long actor_index)
{
	bool result = false;

	if (ai_globals->ai_initialized_for_map && ai_globals->active_ai_count <= 13)
	{
		result = true;
	}

	return result;
}

static short behavior_swarm_scatter_get_desire(long actor_index)
{
	short result = _desire_none;
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	character_swarm_properties *swarm_properties = character_definition_swarm_multi_properties_get(actor_index);

	if (swarm_properties != NULL)
	{
		match_assert(THIS_FILE, 31, actor->meta.swarm_index);

		swarm_datum *swarm = DATUM_GET(swarm_data, actor->meta.swarm_index, swarm_datum);

		if (swarm->num_killed > swarm_properties->scatter_num_killed)
		{
			result = _desire_important;
		}
	}

	return result;
}

static void behavior_swarm_scatter_deactivate(long actor_index, behavior_state *data)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);

	if (actor->meta.swarm_index != NONE)
	{
		swarm_datum *swarm = DATUM_GET(swarm_data, actor->meta.swarm_index, swarm_datum);

		swarm->num_killed = 0;
	}
}

static short behavior_swarm_scatter_next(long actor_index, behavior_state *data, behavior_state *next_data)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	short result = _actor_action_null;

	if (actor->target.target_prop_index != NONE && actor->meta.swarm_index != NONE)
	{
		character_swarm_properties *swarm_properties = character_definition_swarm_multi_properties_get(actor_index);

		if (swarm_properties != NULL)
		{
			result = _actor_action_continue;

			if (data->scatter.safe)
			{
				data->scatter.safe_ticks++;

				if (game_ticks_to_seconds((real)data->scatter.safe_ticks) >= swarm_properties->scatter_time)
				{
					result = _actor_action_null;
				}
			}
			else
			{
				prop_state *state = prop_state_get(actor->target.target_prop_index);
				bool safe = true;
				real min_radius = 0.75f * swarm_properties->scatter_radius;
				swarm_creature_iterator iterator;
				creature_datum *creature;

				swarm_creature_iterator_new(actor->meta.swarm_index, &iterator);

				while ((creature = swarm_creature_iterator_next(&iterator)) != NULL)
				{
					swarm_creature_state *creature_state = creature->creature.ai_state_type == _ai_creature_state_swarm
						? (swarm_creature_state *)OBJECT_HEADER_BLOCK_GET(iterator.creature_index, creature, &creature->creature.ai_state_storage)
						: NULL;

					if (creature_state != NULL)
					{
						real distance = distance3d(&creature_state->position, &state->body_position);

						if (distance < min_radius)
						{
							safe = false;
							break;
						}
					}
				}

				if (safe)
				{
					data->scatter.safe = true;
				}
			}
		}
	}

	return result;
}

static void behavior_swarm_scatter_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);

	actor->orders.swarm.action = _swarm_action_scatter;
	actor->orders.swarm.target_type = _swarm_target_prop;
	actor->orders.swarm.target_index = actor->target.target_prop_index;
}

static short behavior_swarm_attack_get_desire(long actor_index)
{
	short result = _desire_none;
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);

	if (actor->target.target_prop_index != NONE)
	{
		result = _desire_important;
	}

	return result;
}

static short behavior_swarm_attack_next(long actor_index, behavior_state *data, behavior_state *next_data)
{
	short result = _actor_action_null;
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);

	if (actor->target.target_prop_index != NONE)
	{
		result = _actor_action_continue;
	}

	return result;
}

static void behavior_swarm_attack_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);

	actor->orders.swarm.action = _swarm_action_attack_target;
	actor->orders.swarm.target_type = _swarm_target_prop;
	actor->orders.swarm.target_index = actor->target.target_prop_index;
}

static short behavior_support_attack_get_desire(long actor_index)
{
	short desire = _desire_none;

	if (support_attackers(actor_index, 4.0f))
	{
		desire = _desire_important;
	}

	return desire;
}

static bool support_attackers(long actor_index, real radius)
{
	bool result = false;
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);

	if (actor->target.target_prop_index != NONE && actor->meta.clump_index != NONE)
	{
		prop_ref_datum *target = DATUM_GET(prop_ref_data, actor->target.target_prop_index, prop_ref_datum);
		clump_actor_iterator iterator;
		actor_datum *ally;

		clump_actor_iterator_new(&iterator, actor->meta.clump_index);

		while ((ally = clump_actor_iterator_next(&iterator)) != NULL)
		{
			if (ally != actor && !ally->meta.swarm && ally->target.target_prop_index != NONE)
			{
				prop_ref_datum *ally_target = DATUM_GET(prop_ref_data, ally->target.target_prop_index, prop_ref_datum);

				if (ally_target->prop_index == target->prop_index
					&& actor_executing(iterator.index, _engage_behavior)
					&& radius > ally_target->distance)
				{
					result = true;
				}
			}
		}
	}

	return result;
}

static short behavior_support_attack_next(long actor_index, behavior_state *data, behavior_state *next_data)
{
	short result = _actor_action_continue;

	if (!support_attackers(actor_index, 6.0f))
	{
		result = _actor_action_null;
	}

	return result;
}

static void behavior_support_attack_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);

	match_assert(THIS_FILE, 265, actor->target.target_prop_index != NONE);

	actor->orders.swarm.target_type = _swarm_target_prop;
	actor->orders.swarm.target_index = actor->target.target_prop_index;
	actor->orders.swarm.action = _swarm_action_hound;
}

static short behavior_swarm_root_get_desire(long actor_index)
{
	return _desire_possible;
}

static short behavior_swarm_root_decide(long actor_index, short layer, behavior_state *new_state_data)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);

	match_assert(THIS_FILE, 497, actor->meta.swarm && (actor->meta.swarm_index != NONE));

	return behavior_decide_prioritized(actor_index, layer, new_state_data);
}
