/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/behavior.h"
#include "ai/behavior_structures.h"
#include "ai/character_definitions.h"
#include "game/game_time.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "tag_files/string_ids.h"
#include "units/unit_action_system.h"
#include "units/unit_animation.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\ai\\actor_type_juggernaut.cpp"

/* ---------- prototypes */

static short behavior_juggernaut_flurry_get_desire(long actor_index);
static bool behavior_juggernaut_flurry_activate(long actor_index, behavior_state *data);
static short behavior_juggernaut_flurry_next(long actor_index, behavior_state *data, behavior_state *new_data);
static void behavior_juggernaut_flurry_control(long actor_index, behavior_state *data);

/* ---------- globals */

static short _actor_action_null = -1;
static short _actor_action_continue = -2;

Primitive_behavior juggernaut_flurry_behavior(
	_juggernaut_flurry_behavior,
	NONE,
	behavior_juggernaut_flurry_get_desire,
	behavior_juggernaut_flurry_next,
	behavior_juggernaut_flurry_activate,
	NULL,
	NONE,
	NULL,
	NULL,
	behavior_juggernaut_flurry_control);

/* ---------- private code */

static short behavior_juggernaut_flurry_get_desire(long actor_index)
{
	short desire = _desire_none;
	actor_datum *actor = actor_get(actor_index);

	if (!unit_is_busy(actor->meta.unit_index) && !actor->input.in_midair)
	{
		character_boss_properties *boss_properties = character_definition_boss_properties_get(actor->meta.character_definition_index);

		if (boss_properties != NULL)
		{
			real threshold = 0.35f;

			if (boss_properties->flurry_damage_threshold > 0.0f)
			{
				threshold = boss_properties->flurry_damage_threshold;
			}

			if (actor->memory.flurry_damage > threshold)
			{
				desire = _desire_important;
			}
		}
	}

	return desire;
}

static bool behavior_juggernaut_flurry_activate(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	character_boss_properties *boss_properties = character_definition_boss_properties_get(actor->meta.character_definition_index);

	if (boss_properties != NULL)
	{
		actor->memory.flurry_damage = 0.0f;

		if (boss_properties->flurry_time > 0.0f)
		{
			data->juggernaut_flurry.ticks = (short)game_seconds_to_ticks_round(boss_properties->flurry_time);
		}
		else
		{
			data->juggernaut_flurry.ticks = (short)game_seconds_to_ticks_round(5.0f);
		}
	}

	return true;
}

static short behavior_juggernaut_flurry_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	short result = _actor_action_continue;
	actor_datum *actor = actor_get(actor_index);

	match_assert(THIS_FILE, 79, actor->meta.unit_index != NONE);

	string_id seat;
	string_id state;

	if (unit_animation_get_seat_and_state(actor->meta.unit_index, &seat, &state))
	{
		if (data->juggernaut_flurry.ticks > 0)
		{
			data->juggernaut_flurry.ticks--;
		}

		if (state != _string_id_melee_flurry)
		{
			if (data->juggernaut_flurry.ticks <= 0)
			{
				result = _actor_action_null;
			}
			else
			{
				unit_action_submit(actor->meta.unit_index, _unit_action_flurry);
			}
		}
	}

	return result;
}

static void behavior_juggernaut_flurry_control(long actor_index, behavior_state *data)
{
}
