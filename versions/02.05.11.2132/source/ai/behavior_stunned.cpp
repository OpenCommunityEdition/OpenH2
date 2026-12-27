/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/behavior.h"
#include "ai/behavior_stunned.h"
#include "ai/character_definitions.h"
#include "game/game_time.h"
#include "math/random_math.h"
#include "math/real_math.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\behavior_stunned.cpp"

/* ---------- globals */

long stunned_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_asleep, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);

Primitive_behavior stunned_behavior(_stunned_behavior, stunned_condition_flags, behavior_stunned_get_desire, behavior_stunned_next, behavior_stunned_activate, NULL, NONE, behavior_stunned_perform, behavior_stunned_update, behavior_stunned_control);

/* ---------- code */

short behavior_stunned_get_desire(long actor_index)
{
	long result = _desire_none;
	actor_datum *actor = actor_get(actor_index);
	if (actor->stimuli.stunned)
	{
		result = _desire_important;
	}
	return (short)result;
}

bool behavior_stunned_activate(long actor_index, behavior_state *data)
{
	bool result = false;
	actor_datum *actor = actor_get(actor_index);
	if (actor->stimuli.stunned)
	{
		character_vitality_properties *vitality_properties = character_definition_vitality_properties_get(actor->meta.character_definition_index);
		if (vitality_properties->ai_stun_time_max > 0.0f)
		{
			real stun_range = vitality_properties->ai_stun_time_max - vitality_properties->ai_stun_time_min;
			data->stunned.ticks = (short)(vitality_properties->ai_stun_time_min * TICKS_PER_SECOND + _random_range(get_global_random_seed_address(), THIS_FILE, 59, 0, (short)(stun_range * TICKS_PER_SECOND)) * actor->stimuli.stun_level);
			data->stunned.direction = actor->stimuli.stunned_vector;
			result = true;
		}
	}
	return result;
}

bool behavior_stunned_perform(long actor_index, behavior_state *data)
{
	return true;
}

void behavior_stunned_update(long actor_index, behavior_state *data)
{
	data->stunned.ticks--;
}

void behavior_stunned_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	actor->orders.move.override_movement_type = _actor_movement_mode_stunned;
	if (dot_product3d(&data->stunned.direction, &actor->input.facing_vector) > 0.1)
	{
		actor->orders.move.override_movement_direction = true;
		actor->orders.move.override_movement_direction_vector = data->stunned.direction;
	}
	actor->orders.combat.shoot_at_target = false;
	actor->orders.look.aim_type = _aim_type_default;
	actor->orders.look.aim_direction.type = _direction_specification_movement;
}

short behavior_stunned_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	long result = k_behavior_return_continue;
	if (data->stunned.ticks <= 0)
	{
		result = k_behavior_return_none;
	}
	return (short)result;
}
