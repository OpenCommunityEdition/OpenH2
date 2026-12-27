/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actions.h"
#include "ai/actor_combat.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/behavior.h"
#include "ai/behavior_engage.h"
#include "ai/behavior_flee.h"
#include "ai/behavior_misc.h"
#include "ai/character_definitions.h"
#include "ai/clump.h"
#include "ai/props.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "math/random_math.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\behavior_engage.cpp"

/* ---------- globals */

long impulse_danger_crouch_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_idle, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);
long impulse_grenade_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_idle, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);
long impulse_evasion_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_visible, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);
long impulse_panic_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_uninspected, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);

child_entry behavior_engage_children[] =
{
	{ _danger_crouch_impulse, true, NONE, NONE },
	{ _evasion_impulse, true, NONE, NONE },
	{ _danger_cover_impulse, true, NONE, NONE },
	{ _panic_impulse, true, NONE, NONE },
	{ _grenade_impulse, true, NONE, NONE },
	{ _surprise_behavior, true, NONE, NONE },
	{ _charge_behavior, true, NONE, NONE },
	{ _vehicle_switch_seats_impulse, true, _vehicle_switch_seats_timer, 105 },
	{ _fight_behavior, true, NONE, NONE },
	{ _vehicle_fight_behavior, true, NONE, NONE },
	{ _presearch_behavior, true, NONE, NONE },
	{ _search_behavior, true, NONE, NONE },
	{ _guard_behavior, true, NONE, NONE }
};

long engage_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_alert, _actor_combat_status_dangerous) | ALL_VEHICLE_CONDITIONS;

Behavior_impulse danger_crouch_impulse(_danger_crouch_impulse, impulse_danger_crouch_condition_flags, danger_crouch_get_impulse);
Behavior_impulse grenade_impulse(_grenade_impulse, impulse_grenade_condition_flags, impulse_grenade_get_impulse);
Behavior_impulse evasion_impulse(_evasion_impulse, impulse_evasion_condition_flags, impulse_evasion_get_impulse);
Behavior_impulse panic_impulse(_panic_impulse, impulse_panic_condition_flags, impulse_panic_get_impulse);
Mutex_group engage_behavior(_engage_behavior, engage_condition_flags, behavior_engage_get_desire, behavior_engage_next, behavior_engage_activate, NULL, NONE, behavior_decide_prioritized, NUMBEROF(behavior_engage_children), behavior_engage_children);

/* ---------- code */

short danger_crouch_get_impulse(long actor_index, behavior_state *new_data)
{
	short result = k_behavior_return_none;
	actor_datum *actor = actor_get(actor_index);
	character_engage_properties *engage_properties = character_definition_engage_properties_get(actor_index, actor->meta.character_definition_index);
	if (engage_properties != NULL)
	{
		real danger = actor->emotions.perceived_danger;
		bool crouch;
		if (!actor->control.crouching && danger > engage_properties->crouch_danger_threshold)
		{
			crouch = true;
		}
		else if (actor->control.crouching && danger < engage_properties->stand_danger_threshold)
		{
			crouch = false;
		}
		else
		{
			crouch = actor->control.crouching;
		}
		actor->orders.move.stationary_crouch = crouch;
		actor->orders.move.moving_crouch = crouch;
		if (crouch)
		{
			character_movement_properties *move_properties = character_definition_movement_properties_get(actor->meta.character_definition_index);
			if (!TEST_BIT(move_properties->flags, _character_movement_allow_movement_danger_crouching_bit))
			{
				actor->orders.move.scripted_disallow_movement = true;
			}
		}
	}
	return result;
}

short impulse_grenade_get_impulse(long actor_index, behavior_state *new_data)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor->control.grenade_trying_to_throw)
	{
		actor_action_try_to_throw_grenade(actor_index, false);
	}
	else if (actor->target.target_prop_index != NONE)
	{
		character_grenade_properties *grenade_properties = actor_grenade_properties_get(actor_index);
		if (ai_globals->grenades_enabled && grenade_properties != NULL && grenade_properties->trajectory_type != NONE)
		{
			long current_time = game_time_get();
			if (actor->control.grenade_last_check_time == NONE ||
				current_time >= actor->control.grenade_last_check_time + grenade_properties->throw_grenade_delay * TICKS_PER_SECOND)
			{
				real grenade_chance = grenade_properties->throw_grenade_chance;
				grenade_chance *= game_difficulty_get_team_value(_game_difficulty_grenade_chance_scale, actor->meta.team_index);
				actor->control.grenade_last_check_time = current_time;
				if (_real_random(get_global_random_seed_address(), THIS_FILE, 0x76) < grenade_chance &&
					clump_request_grenade_throw(actor_index, actor->meta.clump_index))
				{
					prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
					prop_state *state = prop_state_get(pref);
					if (behavior_plan_grenade_throw(actor_index, &state->body_position, actor->target.target_prop_index))
					{
						actor->control.grenade_trying_to_throw = true;
						clump_notify_grenade_throw(actor_index, actor->meta.clump_index);
						actor_action_try_to_throw_grenade(actor_index, true);
					}
				}
			}
		}
	}
	return k_behavior_return_none;
}

short impulse_evasion_get_impulse(long actor_index, behavior_state *new_data)
{
	short result = k_behavior_return_none;
	actor_datum *actor = actor_get(actor_index);
	character_evasion_properties *defense_properties = character_definition_evasion_properties_get(actor_index, actor->meta.character_definition_index);
	if (defense_properties != NULL)
	{
		real threshold = defense_properties->evasion_danger_threshold_attacking;
		if (actor->emotions.perceived_danger > threshold &&
			BEHAVIOR_TIMER_EXPIRED(actor, _evasion_check_timer, defense_properties->evasion_delay_timer))
		{
			real random_number = _real_random(get_global_random_seed_address(), THIS_FILE, 0xa9);
			if (random_number < defense_properties->runtime_evasion_chance_per_tick && actor_action_try_to_evade(actor_index))
			{
				actor->emotions.perceived_danger = 0.0f;
				BEHAVIOR_TIMER_SET(actor, _evasion_check_timer);
				actor->firing_positions.moved_away_from_firing_position = true;
			}
		}
	}
	return result;
}

short impulse_panic_get_impulse(long actor_index, behavior_state *new_data)
{
	if (behavior_flee_get_desire(actor_index) > _desire_possible)
	{
		return _flee_behavior;
	}
	else
	{
		return k_behavior_return_none;
	}
}

short behavior_engage_get_desire(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	short result = _desire_important;
	if (actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		prop_view *view = prop_view_get(pref);
		if (view != NULL && view->scariness > 30.0f)
		{
			result = _desire_none;
		}
	}
	return result;
}

short behavior_engage_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	if (behavior_engage_get_desire(actor_index) > _desire_none)
	{
		return k_behavior_return_continue;
	}
	else
	{
		return k_behavior_return_none;
	}
}

bool behavior_engage_activate(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	actor->state.mode = _actor_mode_combat;
	return true;
}
