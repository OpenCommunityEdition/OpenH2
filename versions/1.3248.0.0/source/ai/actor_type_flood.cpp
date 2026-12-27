#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/behavior.h"
#include "ai/behavior_structures.h"
#include "ai/character_definitions.h"
#include "ai/gravemind.h"
#include "ai/props.h"
#include "ai/squads.h"
#include "ai/swarms.h"
#include "cache/cache_files.h"
#include "game/game_time.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/render_models.h"
#include "objects/objects.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "units/biped_definitions.h"
#include "units/bipeds.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\actor_type_flood.cpp"

/* ---------- prototypes */

short behavior_flood_self_preservation_get_desire(long actor_index);
bool behavior_flood_self_preservation_activate(long actor_index, behavior_state *data);
short behavior_flood_self_preservation_next(long actor_index, behavior_state *data, behavior_state *new_data);
short behavior_flood_self_preservation_decide(long actor_index, short layer, behavior_state *new_state_data);

short behavior_flood_eject_parasite_get_desire(long actor_index);
bool behavior_flood_eject_parasite_activate(long actor_index, behavior_state *data);
short behavior_flood_eject_parasite_next(long actor_index, behavior_state *data, behavior_state *next_data);
void behavior_flood_eject_parasite_control(long actor_index, behavior_state *data);

/* ---------- globals */

static short _actor_action_null = -1;
static short _actor_action_continue = -2;

child_entry behavior_flood_self_preservation_children[4] =
{
	{ _proximity_melee_impulse, true, NONE, 0.0f },
	{ _evasion_impulse, true, NONE, 0.0f },
	{ _cover_behavior, true, NONE, 0.0f },
	{ _guard_behavior, false, NONE, 0.0f }
};

Primitive_behavior flood_eject_parasite_behavior(
	_flood_eject_parasite_behavior,
	NONE,
	behavior_flood_eject_parasite_get_desire,
	behavior_flood_eject_parasite_next,
	behavior_flood_eject_parasite_activate,
	NULL,
	NONE,
	NULL,
	NULL,
	behavior_flood_eject_parasite_control);

Mutex_group flood_self_preservation_behavior(
	_flood_self_preservation_behavior,
	COMBAT_STATUS_CONDITIONS(_actor_combat_status_asleep, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none),
	behavior_flood_self_preservation_get_desire,
	behavior_flood_self_preservation_next,
	behavior_flood_self_preservation_activate,
	NULL,
	NONE,
	behavior_flood_self_preservation_decide,
	NUMBEROF(behavior_flood_self_preservation_children),
	behavior_flood_self_preservation_children,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL);

/* ---------- public code */

short behavior_flood_self_preservation_get_desire(long actor_index);

bool behavior_flood_self_preservation_activate(long actor_index, behavior_state *data);

short behavior_flood_self_preservation_next(long actor_index, behavior_state *data, behavior_state *new_data);

short behavior_flood_self_preservation_decide(long actor_index, short layer, behavior_state *new_state_data);

/* ---------- private code */

short behavior_flood_eject_parasite_get_desire(long actor_index)
{
	short result = _desire_none;
	actor_datum *actor = actor_get(actor_index);

	if (actor->meta.unit_index != NONE)
	{
		unit_datum *unit = unit_get(actor->meta.unit_index);

		if (object_get_type(actor->meta.unit_index) == _object_type_biped
			&& unit->object.inhibited_flags.test(_object_melee_attack_inhibited_bit)
			&& unit->object.inhibited_flags.test(_object_ranged_attack_inhibited_bit))
		{
			result = _desire_important;
		}
	}

	return result;
}

bool behavior_flood_eject_parasite_activate(long actor_index, behavior_state *data);

short behavior_flood_eject_parasite_next(long actor_index, behavior_state *data, behavior_state *next_data);

void behavior_flood_eject_parasite_control(long actor_index, behavior_state *data);

short behavior_flood_self_preservation_get_desire(long actor_index)
{
	short desire = _desire_none;
	actor_datum *actor = actor_get(actor_index);

	if (gravemind_get_state() == _gravemind_state_retreating && actor->target.target_prop_index != NONE)
	{
		desire = _desire_important;
	}

	return desire;
}

short behavior_flood_self_preservation_decide(long actor_index, short layer, behavior_state *new_state_data)
{
	actor_datum *actor = actor_get(actor_index);
	short result = behavior_decide_prioritized(actor_index, layer, new_state_data);

	if (actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);

		if (pref->status >= _prop_status_acknowledged && pref->status <= _prop_status_becoming_orphaned)
		{
			gravemind_handle_retreating_visible_target(actor_index);
		}
	}

	return result;
}

void behavior_flood_eject_parasite_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);

	actor->orders.move.override_movement_direction = true;
	actor->orders.move.override_movement_direction_vector = actor->input.facing_vector;
	actor->orders.move.override_movement_type = _string_id_patrol;
	actor->orders.move.override_movement_facing = 0;
}

bool behavior_flood_eject_parasite_activate(long actor_index, behavior_state *data)
{
	real ejection_time = _real_random_range(get_random_seed_address(), "infection-form-ejection-time", THIS_FILE, 49, 2.0f, 4.0f);

	data->infection_form_eject.ejection_ticks = (short)game_seconds_to_ticks_round(ejection_time);

	return true;
}
