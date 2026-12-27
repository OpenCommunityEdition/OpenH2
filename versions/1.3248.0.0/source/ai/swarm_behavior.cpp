#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\swarm_behavior.cpp"

enum
{
	_swarm_resurrect_timer = 0
};

const short k_swarm_root_child_count = 6;
static short _actor_action_null = -1;
static short _actor_action_continue = -2;

/* ---------- prototypes */

short infect_get_impulse(long actor_index, behavior_state *new_data);
bool infect_get_marker(long actor_index, long object_index, object_marker *marker, bool *out_front);
bool prop_ref_infectable(long pref_index);
short resurrection_allowed(long actor_index);
short behavior_swarm_scatter_get_desire(long actor_index);
void behavior_swarm_scatter_deactivate(long actor_index, behavior_state *data);
short behavior_swarm_scatter_next(long actor_index, behavior_state *data, behavior_state *next_data);
void behavior_swarm_scatter_control(long actor_index, behavior_state *data);
short behavior_swarm_attack_get_desire(long actor_index);
short behavior_swarm_attack_next(long actor_index, behavior_state *data, behavior_state *next_data);
void behavior_swarm_attack_control(long actor_index, behavior_state *data);
short behavior_support_attack_get_desire(long actor_index);
bool support_attackers(long actor_index, real radius);
short behavior_support_attack_next(long actor_index, behavior_state *data, behavior_state *next_data);
void behavior_support_attack_control(long actor_index, behavior_state *data);
short behavior_swarm_root_get_desire(long actor_index);
short behavior_swarm_root_decide(long actor_index, short layer, behavior_state *new_state_data);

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

short infect_get_impulse(long actor_index, behavior_state *new_data);

/* ---------- private code */

bool infect_get_marker(long actor_index, long object_index, object_marker *marker, bool *out_front);

bool prop_ref_infectable(long pref_index);

short resurrection_allowed(long actor_index);

short behavior_swarm_scatter_get_desire(long actor_index)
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

void behavior_swarm_scatter_deactivate(long actor_index, behavior_state *data)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);

	if (actor->meta.swarm_index != NONE)
	{
		swarm_datum *swarm = DATUM_GET(swarm_data, actor->meta.swarm_index, swarm_datum);

		swarm->num_killed = 0;
	}
}

short behavior_swarm_scatter_next(long actor_index, behavior_state *data, behavior_state *next_data);

void behavior_swarm_scatter_control(long actor_index, behavior_state *data);

short behavior_swarm_attack_get_desire(long actor_index);

short behavior_swarm_attack_next(long actor_index, behavior_state *data, behavior_state *next_data);

void behavior_swarm_attack_control(long actor_index, behavior_state *data);

short behavior_support_attack_get_desire(long actor_index)
{
	short desire = _desire_none;

	if (support_attackers(actor_index, 4.0f))
	{
		desire = _desire_important;
	}

	return desire;
}

bool support_attackers(long actor_index, real radius);

short behavior_support_attack_next(long actor_index, behavior_state *data, behavior_state *next_data);

void behavior_support_attack_control(long actor_index, behavior_state *data);

short behavior_swarm_root_get_desire(long actor_index);

short behavior_swarm_root_decide(long actor_index, short layer, behavior_state *new_state_data);




void behavior_swarm_scatter_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);

	actor->orders.swarm.action = _swarm_action_scatter;
	actor->orders.swarm.target_type = _swarm_target_prop;
	actor->orders.swarm.target_index = actor->target.target_prop_index;
}

void behavior_swarm_attack_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);

	actor->orders.swarm.action = _swarm_action_attack_target;
	actor->orders.swarm.target_type = _swarm_target_prop;
	actor->orders.swarm.target_index = actor->target.target_prop_index;
}

__declspec(noinline) bool support_attackers(long actor_index, real radius)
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
					&& ally_target->distance < radius)
				{
					result = true;
				}
			}
		}
	}

	return result;
}

void behavior_support_attack_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);

	match_assert(THIS_FILE, 267, actor->target.target_prop_index != NONE);

	actor->orders.swarm.target_type = _swarm_target_prop;
	actor->orders.swarm.target_index = actor->target.target_prop_index;
	actor->orders.swarm.action = _swarm_action_hound;
}
