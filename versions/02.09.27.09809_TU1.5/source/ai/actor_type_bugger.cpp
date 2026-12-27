/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_types.h"
#include "ai/actors.h"
#include "ai/behavior.h"
#include "ai/behavior_structures.h"
#include "ai/clump.h"
#include "game/game_time.h"
#include "math/real_math.h"
#include "memory/data.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\ai\\actor_type_bugger.cpp"

/* ---------- prototypes */

static short behavior_bugger_group_uncover_get_desire(long actor_index);
static bool behavior_bugger_group_uncover_activate(long actor_index, behavior_state *data);
static short behavior_bugger_group_uncover_next(long actor_index, behavior_state *data, behavior_state *next_data);

/* ---------- globals */

static short _actor_action_continue = -2;
static short _actor_action_parent_finished = -3;

static real const k_group_uncover_delay_time = 1.5f;
static real const k_group_uncover_trigger_threshold = 0.6f;

Primitive_behavior bugger_group_uncover_behavior(
	_bugger_group_uncover_behavior,
	COMBAT_STATUS_CONDITIONS(_actor_combat_status_asleep, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none),
	behavior_bugger_group_uncover_get_desire,
	behavior_bugger_group_uncover_next,
	behavior_bugger_group_uncover_activate,
	NULL,
	NONE,
	NULL,
	NULL,
	NULL);

/* ---------- private code */

static short behavior_bugger_group_uncover_get_desire(long actor_index)
{
	actor_datum const *actor = DATUM_GET(actor_data, actor_index, actor_datum const);
	short result = _desire_none;

	if (actor->meta.clump_index != NONE)
	{
		clump_actor_iterator iterator;
		short num_buggers = 0;
		actor_datum const *other;
		short num_presearching = 0;
		real score = 0.0f;

		clump_actor_iterator_new(&iterator, actor->meta.clump_index);
		while ((other = clump_actor_iterator_next(&iterator)) != NULL)
		{
			if (other->meta.type == actor->meta.type)
			{
				num_buggers++;

				if (actor_executing(iterator.index, _presearch_behavior))
				{
					num_presearching++;
				}
			}
		}

		match_assert(THIS_FILE, 53, num_presearching > 0);

		score = (real)num_presearching / (real)num_buggers;
		if (score > k_group_uncover_trigger_threshold)
		{
			result = _desire_important;
		}
	}

	return result;
}

static bool behavior_bugger_group_uncover_activate(long actor_index, behavior_state *data)
{
	actor_datum const *actor = DATUM_GET(actor_data, actor_index, actor_datum const);
	bool result = false;

	if (actor->meta.clump_index != NONE)
	{
		clump_actor_iterator iterator;
		actor_datum *other;

		data->generic.ticks = 0;

		clump_actor_iterator_new(&iterator, actor->meta.clump_index);
		while ((other = clump_actor_iterator_next(&iterator)) != NULL)
		{
			if (other != actor)
			{
				short layer_index = actor_executing_layer(iterator.index, _bugger_group_uncover_behavior);

				if (layer_index >= 0 && layer_index <= other->state.leaf_layer)
				{
					behavior_state *other_state = &other->state.behavior_states[layer_index];

					if (other_state->generic.ticks > data->generic.ticks)
					{
						data->generic.ticks = other_state->generic.ticks;
					}
				}
			}
		}

		result = true;
	}

	return result;
}

static short behavior_bugger_group_uncover_next(long actor_index, behavior_state *data, behavior_state *next_data)
{
	short result = _actor_action_continue;

	data->generic.ticks++;

	if (data->generic.ticks > game_seconds_to_ticks_round(k_group_uncover_delay_time))
	{
		result = _actor_action_parent_finished;
	}

	return result;
}
