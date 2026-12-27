/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_looking.h"
#include "ai/actor_perception.h"
#include "ai/actor_stimulus.h"
#include "ai/actor_types.h"
#include "ai/actors.h"
#include "ai/ai_communication.h"
#include "ai/ai_information.h"
#include "ai/props.h"
#include "game/cheats.h"
#include "game/game_allegiance.h"
#include "game/game_time.h"
#include "game/players.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\actor_stimulus.cpp"

/* ---------- code */

void actor_stimulus_clear(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);

	csmemset(&actor->stimuli, 0, sizeof(actor->stimuli));
}

void stimuli_refresh(long actor_index, long prop_index, bool newly_acknowledged, bool expected)
{
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *pref = prop_ref_get(prop_index);
	prop_state *state = prop_state_get(pref);
	prop_view *view = prop_view_get(pref);
	prop_datum *cprop = prop_get(pref->prop_index);

	if (state->just_died)
	{
		actor_stimulus_prop_just_killed(actor_index, prop_index, pref->actor_index);
		state->just_died = false;
	}

	if (view)
	{
		if (view->just_became_visible || (newly_acknowledged && view->visibility > _actor_perception_none))
		{
			bool new_enemy = newly_acknowledged && !expected;

			actor_stimulus_prop_sighted(actor_index, prop_index, new_enemy);
			view->just_became_visible = false;
		}

		if (!actor->emotions.sighted_friendly_player &&
			!cprop->enemy &&
			cprop->player &&
			view->visibility >= _actor_perception_full &&
			view->quantized_facing <= _prop_facing_central &&
			pref->distance < 7.0f)
		{
			actor->emotions.sighted_friendly_player = true;
			ai_communication_event(_ai_communication_sighted_friend_player, actor->meta.unit_index, pref->object_index, _comm_hostility_friend, NONE, NULL);
			actor_stimulus_prop_sighted(actor_index, prop_index, false);
		}
	}

	if (actor->meta.unit_index != NONE &&
		!state->dead &&
		cprop->ally &&
		state->ally_status_changed)
	{
		real distance_tolerance;
		bool allegiance_broken = game_team_is_enemy(actor->meta.team_index, cprop->team_index);
		bool notify;

		if (allegiance_broken)
		{
			distance_tolerance = 15.0f;
		}
		else
		{
			distance_tolerance = (view && view->quantized_facing <= _prop_facing_central) ? 10.0f : 3.0f;
		}

		notify = pref->distance < distance_tolerance;
		if (allegiance_broken && view && view->currently_damaging_me)
		{
			notify = true;
		}

		if (notify)
		{
			ai_information_data information;

			information.information_type = _ai_information_allegiance;
			information.allegiance.team1_index = actor->meta.team_index;
			information.allegiance.team2_index = cprop->team_index;
			information.allegiance.broken = allegiance_broken;
			ai_communication_event(_ai_communication_allegiance_changed, actor->meta.unit_index, pref->object_index, information.allegiance.broken ? _comm_hostility_traitor : _comm_hostility_friend, NONE, &information);
		}
	}

	if (actor->state.mode < _actor_mode_combat)
	{
		if (state->dead && !cprop->enemy)
		{
			actor_stimulus_enter_combat_found_body(actor_index, prop_index);
		}
		else if (cprop->enemy)
		{
			actor_stimulus_enter_combat_perceived_enemy(actor_index, prop_index);
		}
	}
}

void actor_stimulus_surprise(long actor_index, short surprise_level, long prop_index, real_vector3d const *surprise_vector)
{
}

void actor_stimulus_prop_acknowledged(long actor_index, long prop_index, bool reappearance, bool expected)
{
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *pref = prop_ref_get(prop_index);
	prop_state *state = prop_state_get(pref);
	prop_view *view = prop_view_get(pref);
	prop_datum *cprop = prop_get(pref->prop_index);

	if (!state->dead)
	{
		{
			direction_specification direction;

			direction.type = _direction_specification_prop;
			direction.prop_index = prop_index;
			actor_look_secondary(actor_index, _secondary_look_newly_acknowledged_prop, _secondary_look_priority_default, &direction);
		}

		if (cprop->enemy)
		{
			short surprise_level = _actor_surprise_none;
			bool flanked = false;

			if (view)
			{
				flanked = dot_product3d(&view->actor_to_prop, &actor->input.facing_vector) < 0.5f;
			}

			if (actor->state.combat_status == _actor_combat_status_idle)
			{
				expected = false;
				if (actor->state.mode < _actor_mode_combat)
				{
					if (state->shooting)
					{
						surprise_level = MAX(surprise_level, _actor_surprise_unprepared_enemy_shooting);
					}
				}
			}
			else if (actor->state.combat_status >= _actor_combat_status_clear_los && !flanked)
			{
				expected = true;
			}

			if (surprise_level > _actor_surprise_none)
			{
				if (view)
				{
					actor_stimulus_surprise(actor_index, surprise_level, prop_index, &view->actor_to_prop);
				}
				else
				{
					actor_stimulus_surprise(actor_index, surprise_level, prop_index, NULL);
				}
			}

			if (actor->state.combat_status < _actor_combat_status_definite &&
				!expected &&
				pref->perception < _actor_perception_full &&
				actor->meta.unit_index != NONE)
			{
				ai_communication_event(_ai_communication_unexpected_enemy, actor->meta.unit_index, pref->object_index, _comm_hostility_enemy, NONE, NULL);
			}
		}
	}

	if (cprop->player && cprop->enemy && !state->dead && actor->meta.type != _actor_mounted_weapon && cheat.medusa)
	{
		actor_kill(actor_index, false, true);
	}
}

void actor_stimulus_suspicion(long actor_index, short suspicion_combat_status, long suspicion_timer)
{
	actor_datum *actor = actor_get(actor_index);

	if (actor->stimuli.suspicion_combat_status < suspicion_combat_status)
	{
		actor->stimuli.suspicion_combat_status = suspicion_combat_status;
		actor->stimuli.suspicion_timer = suspicion_timer;
	}
	else if (actor->stimuli.suspicion_combat_status == suspicion_combat_status)
	{
		actor->stimuli.suspicion_timer = MAX(actor->stimuli.suspicion_timer, suspicion_timer);
	}
}

void actor_stimulus_prop_sighted(long actor_index, long prop_index, bool new_enemy)
{
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *pref = prop_ref_get(prop_index);
	prop_datum *cprop = prop_get(pref->prop_index);

	if (!prop_state_get(pref)->dead)
	{
		if (actor->meta.unit_index != NONE)
		{
			if (cprop->enemy)
			{
				short communication_type = new_enemy ? _ai_communication_sighted_enemy : _ai_communication_found_enemy;

				ai_communication_event(communication_type, actor->meta.unit_index, cprop->object_index, _comm_hostility_enemy, NONE, NULL);
			}
		}
	}
}

void actor_stimulus_enter_combat_found_body(long actor_index, long prop_index)
{
	actor_datum *actor = actor_get(actor_index);

	actor->emotions.corpse_ignore_time = game_time_get();
}

void actor_stimulus_enter_combat_perceived_enemy(long actor_index, long prop_index)
{
	real_vector3d const *enemy_vector = NULL;
	prop_view *view = prop_view_get(prop_index);

	if (view)
	{
		enemy_vector = &view->actor_to_prop;
	}
}

void actor_stimulus_enter_combat_friend_in_combat(long actor_index, long prop_index, long friend_actor_index)
{
}

void actor_stimulus_damage(long actor_index, short damage_type, long prop_index, real damage_fraction, real_vector3d *damage_velocity)
{
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *pref = NULL;
	prop_view *view = NULL;
	real_vector3d const *surprise_vector = NULL;
	bool computed_direction = false;
	real_vector3d damage_direction;

	if (prop_index != NONE)
	{
		pref = prop_ref_get(prop_index);
		view = prop_view_get(pref);
		match_assert(THIS_FILE, 534, prop_acknowledged(pref));
	}

	if (view)
	{
		surprise_vector = &view->actor_to_prop;
	}
	else if (damage_velocity)
	{
		real magnitude_squared = magnitude_squared3d(damage_velocity);

		if (magnitude_squared > 0.25f)
		{
			scale_vector3d(damage_velocity, -1.0f / square_root(magnitude_squared), &damage_direction);
			surprise_vector = &damage_direction;
			computed_direction = true;
		}
	}

	actor->stimuli.was_damaged = true;

	if ((!pref || prop_get(pref->prop_index)->enemy) && actor->state.mode < _actor_mode_combat)
	{
		actor_stimulus_surprise(actor_index, _actor_surprise_unprepared_damage, prop_index, surprise_vector);
	}

	{
		direction_specification direction;
		bool look = true;

		if (prop_index != NONE)
		{
			direction.type = _direction_specification_prop;
			direction.prop_index = prop_index;
		}
		else if (computed_direction)
		{
			direction.type = _direction_specification_vector;
			direction.vector = damage_direction;
		}
		else
		{
			look = false;
		}

		if (look)
		{
			actor_look_secondary(actor_index, _secondary_look_damage, _secondary_look_priority_default, &direction);
		}
	}
}

void actor_stimulus_bumped(long actor_index, long prop_index)
{
	direction_specification direction;

	direction.type = _direction_specification_prop;
	direction.prop_index = prop_index;
	actor_look_secondary(actor_index, _secondary_look_bumped_prop, _secondary_look_priority_default, &direction);
}

void actor_stimulus_environmental_noise(long actor_index, long object_index, real_point3d const *position, short count)
{
	actor_datum *actor = actor_get(actor_index);

	if (actor->state.mode != _actor_mode_asleep)
	{
		direction_specification direction;

		direction.type = _direction_specification_point;
		direction.point = *position;
		actor_look_secondary(actor_index, _secondary_look_environmental_noise, _secondary_look_priority_default, &direction);
	}
}

void actor_stimulus_weapon_impact(long actor_index, long object_index, real_point3d const *position, short count)
{
	actor_datum *actor = actor_get(actor_index);

	if (actor->danger_zone.danger_type > _actor_danger_zone_none &&
		actor->danger_zone.object_index == object_index &&
		actor->danger_zone.acknowledgement_timer > 0)
	{
		ai_communication_event(_ai_communication_grenade_startle, actor->meta.unit_index, NONE, NONE, NONE, NULL);
	}
	else
	{
		real_vector3d impact_vector;
		real distance;

		vector_from_points3d(&actor->input.position.head_position, position, &impact_vector);
		distance = normalize3d(&impact_vector);
		if (realcmp(distance, 0.0f))
		{
			impact_vector = actor->input.facing_vector;
		}
	}

	{
		direction_specification direction;

		direction.type = _direction_specification_point;
		direction.point = *position;
		actor_look_secondary(actor_index, _secondary_look_weapon_impact, _secondary_look_priority_default, &direction);
	}
}

void actor_stimulus_weapon_detonation(long actor_index, long object_index, real_point3d const *position, short count)
{
	real_vector3d impact_vector;
	actor_datum *actor = actor_get(actor_index);
	real distance;

	vector_from_points3d(&actor->input.position.head_position, position, &impact_vector);
	distance = normalize3d(&impact_vector);
	if (realcmp(distance, 0.0f))
	{
		impact_vector = actor->input.facing_vector;
	}

	if (object_index != NONE && game_team_is_enemy(actor->meta.team_index, object_get(object_index)->object.owner_team_index))
	{
		actor_stimulus_suspicion(actor_index, _actor_combat_status_active, 30 * TICKS_PER_SECOND);
	}

	{
		direction_specification direction;

		direction.type = _direction_specification_point;
		direction.point = *position;
		actor_look_secondary(actor_index, _secondary_look_detonation, _secondary_look_priority_default, &direction);
	}
}

void actor_stimulus_heard_shooting(long actor_index, long prop_index, long actor_source_index)
{
	prop_ref_datum *pref = NULL;

	if (prop_index != NONE)
	{
		pref = prop_ref_get(prop_index);
	}

	if (pref && prop_get(pref->prop_index)->enemy)
	{
		actor_stimulus_enter_combat_perceived_enemy(actor_index, prop_index);
		actor_perception_perceive_prop(actor_index, pref->object_index, prop_index, NONE, NONE);
	}
	else
	{
		actor_datum *friend_actor = NULL;
		unit_datum *unit;

		if (actor_source_index != NONE)
		{
			friend_actor = actor_get(actor_source_index);
		}

		unit = NULL;
		if (pref)
		{
			unit = unit_get(pref->object_index);
		}
		else if (friend_actor)
		{
			unit = unit_get(friend_actor->meta.unit_index);
		}
		else
		{
			return;
		}

		actor_stimulus_enter_combat_friend_in_combat(actor_index, prop_index, actor_source_index);

		if (unit->unit.player_index != NONE)
		{
			player_datum *friend_player = player_get(unit->unit.player_index);

			if (friend_player->aim_assist_unit_index != NONE && friend_player->aim_assist_timestamp + 3 * TICKS_PER_SECOND >= game_time_get())
			{
				actor_datum *actor = actor_get(actor_index);
				unit_datum *target_unit = unit_get(friend_player->aim_assist_unit_index);

				if (game_team_is_enemy(actor->meta.team_index, target_unit->object.owner_team_index))
				{
					actor_perception_perceive_prop(actor_index, friend_player->aim_assist_unit_index, NONE, NONE, NONE);
				}
			}
		}
		else if (unit->unit.actor_index != NONE)
		{
			if (!friend_actor)
			{
				friend_actor = actor_get(unit->unit.actor_index);
			}

			if (friend_actor->state.combat_status >= _actor_combat_status_certain)
			{
				long friend_target_prop_index = friend_actor->target.target_prop_index;

				if (friend_target_prop_index != NONE)
				{
					prop_ref_datum *friend_target_prop = prop_ref_get(friend_target_prop_index);

					actor_perception_perceive_prop(actor_index, friend_target_prop->object_index, NONE, unit->unit.actor_index, friend_target_prop_index);
				}
			}
		}
	}

	if (prop_index != NONE)
	{
		direction_specification direction;

		direction.type = _direction_specification_prop;
		direction.prop_index = prop_index;
		actor_look_secondary(actor_index, _secondary_look_shooting_prop, _secondary_look_priority_default, &direction);
	}
}

void actor_stimulus_was_surprised(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);

	actor->stimuli.was_surprised = true;
}

void actor_stimulus_prop_just_killed(long actor_index, long prop_index, long prop_actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *pref = NULL;

	if (prop_index != NONE)
	{
		pref = prop_ref_get(prop_index);
	}

	actor->state.been_in_combat = true;

	bool enemy = false;
	actor_datum *other_prop_actor = NULL;

	if (pref)
	{
		enemy = prop_get(pref->prop_index)->enemy;
	}
	else
	{
		other_prop_actor = actor_get(prop_actor_index);
		enemy = game_team_is_enemy(actor->meta.team_index, other_prop_actor->meta.team_index);
	}

	if (!enemy)
	{
		unit_datum *victim_unit = NULL;
		actor_datum *victim_actor = NULL;
		long victim_unit_index = NONE;
		real distance = 0.0f;

		if (pref)
		{
			victim_unit = unit_get(pref->object_index);
			victim_unit_index = pref->object_index;
			distance = pref->distance;
		}
		else if (other_prop_actor)
		{
			real_point3d actor_position;
			real_point3d other_actor_position;

			victim_unit = unit_get(other_prop_actor->meta.unit_index);
			victim_unit_index = other_prop_actor->meta.unit_index;
			object_get_origin(actor->meta.unit_index, &actor_position);
			object_get_origin(other_prop_actor->meta.unit_index, &other_actor_position);
			distance = distance3d(&actor_position, &other_actor_position);
		}

		if (victim_unit->unit.actor_index != NONE)
		{
			victim_actor = actor_try_and_get(victim_unit->unit.actor_index);
		}

		actor_datum *actor = actor_get(actor_index);
		long killer_prop_index = actor_perception_find_killer_prop_index(actor_index, victim_unit_index, true);

		if (distance < 8.0f && killer_prop_index != NONE)
		{
			prop_ref_datum *killer_pref = prop_ref_get(killer_prop_index);

			if (prop_get(killer_pref->prop_index)->enemy)
			{
				prop_view *killer_view = prop_view_get(killer_pref);

				if (killer_view && killer_view->visibility > _actor_perception_none && killer_view->quantized_facing <= _prop_facing_central)
				{
					real panic_chance = 0.0f;
					bool panic = false;

					if (panic || _real_random(get_global_random_seed_address(), THIS_FILE, 907) < panic_chance)
					{
						if (actor->stimuli.panic_type < _actor_panic_friend_same_type_killed)
						{
							actor->stimuli.panic_type = _actor_panic_friend_same_type_killed;
							actor->stimuli.panic_prop_index = killer_prop_index;
						}
					}
				}

				if (killer_view && killer_view->unopposable_enemy)
				{
					killer_view->unopposable_casualties_inflicted = killer_view->unopposable_casualties_inflicted + 1;
					killer_view->unopposable_casualty_decay_timer = 25 * TICKS_PER_SECOND;
				}
			}
		}
	}
}

void actor_stimulus_prop_fleeing(long actor_index, long friend_index)
{
}

void actor_stimulus_noticed_danger_zone(long actor_index, short danger_type, short danger_hostility, long danger_object_index, real_point3d const *position)
{
	actor_datum *actor = actor_get(actor_index);

	if (actor->meta.unit_index != NONE)
	{
		if (danger_type == _actor_danger_zone_projectile)
		{
			short hostility = NONE;

			switch (danger_hostility)
			{
			case _actor_danger_hostility_enemy:
				hostility = _comm_hostility_enemy;
				break;

			case _actor_danger_hostility_friend:
				hostility = _comm_hostility_friend;
				break;

			case _actor_danger_hostility_self:
				hostility = _comm_hostility_self;
				break;
			}

			ai_communication_event(_ai_communication_grenade_sighted, actor->meta.unit_index, NONE, hostility, NONE, NULL);
		}

		{
			real_vector3d danger_vector;
			real distance;

			vector_from_points3d(&actor->input.position.head_position, position, &danger_vector);
			distance = normalize3d(&danger_vector);
		}
	}
}

void actor_stimulus_maneuvering(long actor_index, bool advancing, bool flee)
{
	actor_datum *actor = actor_get(actor_index);

	if (actor->meta.unit_index != NONE)
	{
		short communication_type = advancing ? _ai_communication_advance : _ai_communication_retreat;

		ai_communication_event(communication_type, actor->meta.unit_index, NONE, NONE, NONE, NULL);
	}

	if (flee && actor->stimuli.panic_type < _actor_panic_platoon_retreating)
	{
		actor->stimuli.panic_type = _actor_panic_platoon_retreating;
		actor->stimuli.panic_prop_index = NONE;
	}
}

void actor_stimulus_vehicle_eviction(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);

	actor->stimuli.vehicle_eviction = true;
}

void actor_stimulus_abandon_stationary_facing(long actor_index)
{
}
