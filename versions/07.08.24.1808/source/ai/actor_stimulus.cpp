/* ---------- headers */

#include "cseries/cseries.h"
#include "achievements/achievement_manager.h"
#include "ai/actor_moving.h"
#include "ai/actor_perception.h"
#include "ai/actor_structures.h"
#include "ai/actor_type_custom_behavior.h"
#include "ai/actor_types.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_dialogue.h"
#include "ai/ai_player.h"
#include "ai/ai_reference_frame.h"
#include "ai/behavior.h"
#include "ai/character_definitions.h"
#include "ai/clump.h"
#include "ai/event_handling.h"
#include "ai/pathfinding_utilities.h"
#include "ai/props.h"
#include "ai/sector.h"
#include "ai/sector_geometry.h"
#include "ai/squads.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_time.h"
#include "game/players.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "tag_files/string_ids.h"
#include "units/unit_action_system.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "..\\ai\\actor_stimulus.cpp"

/* ---------- macros */

#define squad_get_absolute(index) (DATUM_GET_ABSOLUTE(squad_data, index, squad_datum))

/* ---------- prototypes */

static void vocalize_found_prop(long actor_index, long pref_index);
static void actor_stimulus_prop_sighted(long actor_index, long pref_index, bool initial);
static void actor_stimulus_friend_body_sighted(long actor_index, long prop_index);
void actor_stimulus_acknowledged_danger_zone(long actor_index, long pref_index);
static void actor_stimulus_initiate_combat(long actor_index);

/* ---------- code */

void actor_stimulus_clear(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);

	actor->stimuli.stunned = false;

	for (short stimulus_index = 0; stimulus_index < MAXIMUM_BEHAVIOR_STIMULI; stimulus_index++)
	{
		behavior_stimulus *stimulus = &actor->state.stimuli[stimulus_index];

		if (stimulus->behavior_index != NONE)
		{
			stimulus->ticks--;
			if (stimulus->ticks <= 0)
			{
				stimulus->behavior_index = NONE;
				stimulus->parent_index = NONE;
				stimulus->target_behavior_index = NONE;
				stimulus->desire = _desire_none;
			}
		}
	}
}

void stimuli_refresh(long actor_index, long prop_index)
{
	actor_datum *actor = actor_get(actor_index);

	if (actor->meta.unit_index != NONE)
	{
		prop_ref_datum *pref = PROP_REF_GET(prop_index);
		prop_state *state = prop_state_get(pref);
		prop_datum *cprop = PROP_GET(pref->prop_index);

		if (!state->dead && cprop->ally && cprop->ally_status_changed)
		{
			prop_view *view = prop_view_get(pref);
			bool allegiance_broken = cprop->enemy;
			bool notify = false;
			real distance_tolerance;

			if (allegiance_broken)
			{
				distance_tolerance = 15.0f;
			}
			else
			{
				distance_tolerance = (view != NULL && view->quantized_facing <= _prop_facing_central) ? 10.0f : 3.0f;
			}

			notify = pref->distance < distance_tolerance;
			if (allegiance_broken && view != NULL && view->currently_damaging_me)
			{
				notify = true;
			}

			if (notify)
			{
				actor_say(_dialogue_betray, actor_index, pref->object_index, NONE, NULL);
				cprop->ally_status_changed = false;
			}
		}
	}
}

void actor_stimulus_surprise(long actor_index, short surprise_level, long prop_index, real_vector3d const *surprise_vector)
{
	actor_datum *actor = actor_get(actor_index);

	if (surprise_level > actor->stimuli.surprise_level)
	{
		actor->stimuli.surprise_level = surprise_level;
		actor->stimuli.surprise_prop_index = prop_index;

		if (surprise_level >= _actor_surprise_unprepared_enemy_close)
		{
			behavior_stimulus_register(actor_index, _surprise_retreat_impulse, 1, _desire_important, _root_behavior, _retreat_behavior, _custom_entry_type_after);

			long object_index = NONE;
			if (prop_index != NONE)
			{
				prop_ref_datum *pref = PROP_REF_GET(prop_index);
				object_index = pref->object_index;
			}

			actor_say(_dialogue_surprised, actor_index, object_index, NONE, NULL);

			if (surprise_vector != NULL && actor->meta.unit_index != NONE && !unit_is_busy(actor->meta.unit_index))
			{
				real_vector2d surprise_vector2d = *(real_vector2d const *)surprise_vector;

				if (normalize2d(&surprise_vector2d) != 0.0f)
				{
					real facing_dot = dot_product2d((real_vector2d const *)&actor->input.facing_vector, &surprise_vector2d);

					if (facing_dot > 0.70710678f)
					{
						actor_impulse_submit(actor_index, _string_id_surprise_front, &surprise_vector2d);
					}
					else if (facing_dot < -0.70710678f)
					{
						scale_vector2d(&surprise_vector2d, -1.0f, &surprise_vector2d);
						actor_impulse_submit(actor_index, _string_id_surprise_back, &surprise_vector2d);
					}
				}
			}
		}
	}
}

void actor_stimulus_prop_acknowledged(long actor_index, long prop_index, bool first_acknowledgement)
{
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *pref = PROP_REF_GET(prop_index);

	if (first_acknowledgement && pref->type == _prop_type_danger_zone)
	{
		actor_stimulus_acknowledged_danger_zone(actor_index, prop_index);
	}
	else if (pref->visibility > _actor_perception_none)
	{
		actor_stimulus_prop_sighted(actor_index, prop_index, first_acknowledgement);
	}
	else if (_glance_priority_look >= actor->control.glance_priority)
	{
		actor->control.glance_timer = (short)game_seconds_to_ticks_round(1.0f);
		actor->control.glance_direction.type = _direction_specification_prop;
		actor->control.glance_direction.prop_index = prop_index;
		actor->control.glance_priority = _glance_priority_look;
	}

#ifdef DEBUG
	prop_state *state = prop_state_get(pref);
	prop_datum *cprop = PROP_GET(pref->prop_index);

	if (cprop->player && cprop->enemy && !state->dead && actor->meta.type != _actor_mounted_weapon && cheat.medusa)
	{
		actor_kill(actor_index, false, true);
	}
#endif

	{
		prop_state *state = prop_state_get(pref);
		prop_datum *cprop = PROP_GET(pref->prop_index);

		if (cprop->player && cprop->enemy && !state->dead)
		{
			s_achievement_event_player_noticed event(actor_index);

			achievement_manager::get()->handle_event(&event);
		}
	}

	if (pref->type == _prop_type_enemy && first_acknowledgement)
	{
		character_perception_properties *perception_properties = actor_perception_properties_get(actor_index);

		if (perception_properties != NULL && pref->distance < perception_properties->first_acknowledgement_surprise_distance)
		{
			prop_state *state = prop_state_get(pref);
			real_vector3d surprise_vector;

			vector_from_points3d(&actor->input.position.body_position, &state->body_position, &surprise_vector);
			actor_stimulus_surprise(actor_index, _actor_surprise_unprepared_enemy_close, prop_index, &surprise_vector);
		}
	}
}

static void actor_stimulus_prop_sighted(long actor_index, long pref_index, bool initial)
{
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *pref = PROP_REF_GET(pref_index);
	clump_datum *clump = NULL;
	prop_state *state = prop_state_get(pref);
	prop_view *view = prop_view_get(pref);
	prop_datum *prop = PROP_GET(pref->prop_index);

	match_assert(THIS_FILE, 346, actor->meta.clump_index != NONE);
	match_assert(THIS_FILE, 347, prop_acknowledged(pref));

	clump = clump_get(actor->meta.clump_index);

	if (view != NULL && view->first_sighted_time == NONE)
	{
		initial = true;
		view->first_sighted_time = game_time_get();
	}

	if (prop->player && actor->meta.squad_index != NONE)
	{
		squad_datum *squad = squad_get_absolute(DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.squad_index));
		SET_BIT(squad->flags, _squad_runtime_sighted_player_bit, true);
	}

	if (initial)
	{
		if (pref->type == _prop_type_friend_body)
		{
			actor_stimulus_friend_body_sighted(actor_index, pref_index);
		}
		else
		{
			bool notify = false;
			bool is_vehicle = false;
			bool weapon_scary = false;
			bool is_majorly_scary = false;
			bool enemy;
			bool first_sighting;
			bool should_vocalize;

			if (pref->type == _prop_type_enemy
				&& TEST_BIT(_object_mask_unit, object_get_type(pref->object_index))
				&& unit_get(pref->object_index)->unit.parent_seat_index != NONE)
			{
				notify = true;
				is_vehicle = true;
			}
			else if (PROP_GET(pref->prop_index)->player)
			{
				notify = true;
			}
			else if (pref->type == _prop_type_enemy && actor_prop_is_majorly_scary(pref_index))
			{
				notify = true;
				is_majorly_scary = true;
			}
			else if (pref->type == _prop_type_enemy && state->vehicle_index == NONE && actor_prop_has_scary_weapon(pref_index))
			{
				notify = true;
				weapon_scary = true;
			}
			else if (actor->state.combat_status < _actor_combat_status_certain)
			{
				notify = true;
			}

			if (notify)
			{
				clump_notify_sighted_new_prop(
					actor->meta.clump_index,
					pref->prop_index,
					weapon_scary || is_majorly_scary,
					&enemy,
					&first_sighting,
					&should_vocalize);

				if (enemy && !prop_state_get(pref)->dead && should_vocalize)
				{
					bool said = false;

					if (weapon_scary)
					{
						said = actor_say(_dialogue_sighted_special, actor_index, pref->object_index, NONE, NULL);
					}

					if (!said)
					{
						if (is_vehicle)
						{
							actor_say(_dialogue_sighted_new, actor_index, pref->object_index, NONE, NULL);
						}
						else if (first_sighting)
						{
							actor_say(_dialogue_sighted_first, actor_index, pref->object_index, NONE, NULL);
						}
						else if (is_majorly_scary)
						{
							actor_say(_dialogue_sighted_new_major, actor_index, pref->object_index, NONE, NULL);
						}
						else
						{
							actor_say(_dialogue_sighted_new, actor_index, pref->object_index, NONE, NULL);
						}
					}
				}
			}
		}
	}
	else if (view != NULL)
	{
		if (_glance_priority_look >= actor->control.glance_priority)
		{
			actor->control.glance_timer = (short)game_seconds_to_ticks_round(2.0f);
			actor->control.glance_direction.type = _direction_specification_prop;
			actor->control.glance_direction.prop_index = pref_index;
			actor->control.glance_priority = _glance_priority_look;
		}

		vocalize_found_prop(actor_index, pref_index);
	}
}

static void vocalize_found_prop(long actor_index, long pref_index)
{
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *pref = PROP_REF_GET(pref_index);
	prop_view *view = prop_view_get(pref);

	match_assert(THIS_FILE, 287, view);

	if (game_ticks_to_seconds((real)(game_time_get() - view->orphaned_time)) > 2.0f
		&& pref_index == actor->target.target_prop_index)
	{
		if (actor_executing(actor_index, _cover_behavior))
		{
			if (view->quantized_facing <= _prop_facing_central)
			{
				actor_say(_dialogue_found_unit_self_preserving, actor_index, pref->object_index, NONE, NULL);
			}
		}
		else if (actor_executing(actor_index, _retreat_behavior))
		{
			if (view->quantized_facing <= _prop_facing_central)
			{
				actor_say(_dialogue_found_unit_retreating, actor_index, pref->object_index, NONE, NULL);
			}
		}
		else if (clump_prop_found_allow_vocalization(actor_index, actor->meta.clump_index, pref->prop_index))
		{
			if (view->abandoned_search)
			{
				actor_say(_dialogue_found_unit_pursuit, actor_index, pref->object_index, NONE, NULL);
			}
			else if (actor_executing(actor_index, _presearch_behavior))
			{
				actor_say(_dialogue_found_unit_presearch, actor_index, pref->object_index, NONE, NULL);
			}
			else if (view->pursuit_location.type == _pursuit_location_target)
			{
				actor_say(_dialogue_found_unit, actor_index, pref->object_index, NONE, NULL);
			}
			else
			{
				match_assert(THIS_FILE, 326, view->pursuit_location.type == _pursuit_location_position);
				actor_say(_dialogue_found_unit_pursuit, actor_index, pref->object_index, NONE, NULL);
			}
		}
	}
}

static void actor_stimulus_friend_body_sighted(long actor_index, long prop_index)
{
	actor_datum *actor = actor_get(actor_index);

	if (actor->state.combat_status < _actor_combat_status_active)
	{
		prop_ref_datum *pref = PROP_REF_GET(prop_index);
		long blame_index = NONE;
		actor_prop_ref_iterator iterator;
		bool found_enemy_prop = false;
		real closest_distance = k_real_max;
		prop_ref_datum *other_pref;

		actor_prop_ref_iterator_new(&iterator, actor_index);
		while ((other_pref = actor_prop_ref_iterator_next(&iterator)) != NULL)
		{
			if (other_pref->type == _prop_type_enemy)
			{
				prop_datum *cprop = PROP_GET(other_pref->prop_index);

				if (cprop->player)
				{
					blame_index = iterator.index;
					break;
				}

				/* an original bug: closest_distance is never updated, so the last enemy is blamed, not the closest one */
				if (other_pref->distance < closest_distance)
				{
					blame_index = iterator.index;
				}
			}
		}

		if (blame_index != NONE)
		{
			other_pref = PROP_REF_GET(blame_index);

			if (prop_perceive(actor_index, other_pref->object_index, _perception_modality_intuition, blame_index, NONE, NONE))
			{
				prop_state *state = prop_state_get(pref);
				prop_state *other_state = prop_state_get(other_pref);

				if (state != NULL && other_state != NULL)
				{
					prop_find_pathfinding_location(prop_index);

					other_state->head_position = state->head_position;
					other_state->body_position = state->body_position;
					other_state->body_location = state->body_location;
					other_state->pathfinding_sector_index = state->pathfinding_sector_index;
					other_state->pathfinding_point = state->pathfinding_point;

					found_enemy_prop = true;
				}
			}
		}

		if (found_enemy_prop)
		{
			behavior_stimulus_register(actor_index, _check_friend_behavior, (short)game_seconds_to_ticks_round(2.0f), _desire_important, _engage_behavior, _vehicle_fight_behavior, _custom_entry_type_after);
		}
		else
		{
			actor_force_combat_status(actor_index, _actor_combat_status_active);
			behavior_stimulus_register(actor_index, _check_friend_behavior, (short)game_seconds_to_ticks_round(2.0f), _desire_important, _alert_behavior, NONE, _custom_entry_type_pre);
		}
	}
}

void actor_stimulus_prop_sound(long actor_index, long pref_index, bool first_acknowledgement)
{
	prop_ref_datum *pref = PROP_REF_GET(pref_index);
	actor_datum *actor = actor_get(actor_index);

	if (actor->meta.clump_index != NONE)
	{
		clump_datum *clump = clump_get(actor->meta.clump_index);

		if (!clump->enemy_sighted_vocalized)
		{
			if (first_acknowledgement)
			{
				actor_say(_dialogue_heard_new, actor_index, pref->object_index, NONE, NULL);
			}
			else
			{
				actor_say(_dialogue_heard_old, actor_index, pref->object_index, NONE, NULL);
			}
		}
	}
}

void actor_stimulus_acknowledged_danger_zone(long actor_index, long pref_index)
{
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *pref = PROP_REF_GET(pref_index);
	long object_index = pref->object_index;
	object_datum *object = object_get(object_index);

	if (object->object.object_identifier.get_type() == _object_type_projectile && pref->visibility > _actor_perception_none)
	{
		actor_say(_dialogue_sighted_new, actor_index, object_index, NONE, NULL);
	}

	if (object->object.object_identifier.get_type() == _object_type_projectile
		&& object->object.owner_object_index != NONE
		&& object_try_and_get(object->object.owner_object_index) != NULL)
	{
		object_datum *projectile_obj = object;
		long owner_object_index = projectile_obj->object.owner_object_index;

		if (game_team_is_enemy(actor->meta.team_index, projectile_obj->object.owner_team_index))
		{
			long owner_pref_index = prop_ref_get_by_object_index(actor_index, owner_object_index, false);

			if (owner_pref_index != NONE)
			{
				bool update_owner = false;
				prop_ref_datum *owner_pref = PROP_REF_GET(owner_pref_index);
				prop_view *owner_view = prop_view_get(owner_pref);

				if (owner_pref->status < _prop_status_acknowledged)
				{
					update_owner = true;
				}
				else
				{
					if (owner_view != NULL)
					{
						update_owner = game_seconds_integer_to_ticks(3) + owner_view->last_perceived_time < game_time_get();
					}
				}

				if (update_owner && prop_perceive(actor_index, owner_object_index, _perception_modality_intuition, owner_pref_index, NONE, NONE))
				{
					prop_state *owner_state = prop_state_get(owner_pref);

					if (owner_state != NULL)
					{
						real_point3d bomb_position;
						ai_point3d ai_bomb_position;

						object_get_origin(object_index, &bomb_position);
						owner_state->head_position = bomb_position;
						owner_state->body_position = bomb_position;
						owner_state->body_location = object_get(object_get_ultimate_parent(object_index))->object.location;
						owner_state->pathfinding_sector_index = sector_index_from_point(global_pathfinding_data_get(), &bomb_position, &ai_bomb_position);
						owner_state->pathfinding_point = ai_bomb_position;
					}

					if (owner_view != NULL && object->object.parent_object_index == NONE)
					{
						scale_vector3d(&object->object.translational_velocity, -1.0f, &owner_view->orphan_hint_vector);
						owner_view->orphan_hint_vector.k = 0.0f;
						normalize3d(&owner_view->orphan_hint_vector);
					}
				}
			}
		}
	}
}

void actor_stimulus_switched_danger_zone(long actor_index, long pref_index)
{
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *pref = PROP_REF_GET(pref_index);
	long object_index = pref->object_index;

	if (pref_index == actor->danger_zone.pref_index)
	{
		match_assert(THIS_FILE, 693, actor->danger_zone.object_index == object_index);

		if (actor->danger_zone.attached_to_us)
		{
			actor->danger_zone.allow_dive_evasion = false;
			actor_say(_dialogue_panic_grenade_attached, actor_index, object_index, NONE, NULL);
		}
		else if (actor->danger_zone.hostility != _actor_danger_hostility_enemy
			|| actor->danger_zone.danger_type == _actor_danger_zone_suicide
			|| actor->danger_zone.danger_type == _actor_danger_vehicle_explosion)
		{
			actor->danger_zone.allow_dive_evasion = true;
		}
		else
		{
			character_movement_properties *movement_properties = character_definition_movement_properties_get(actor->meta.character_definition_index);
			if (movement_properties)
			{
				actor->danger_zone.allow_dive_evasion = _real_random(get_random_seed_address(), "ai-dive-evasion", THIS_FILE, 714) < movement_properties->grenade_dive_chance;
			}
			else
			{
				actor->danger_zone.allow_dive_evasion = false;
			}
		}
	}
}

void actor_stimulus_damage(long actor_index, short damage_type, long prop_index, real damage_fraction, real_vector3d const *damage_velocity)
{
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *pref = NULL;
	prop_view *view = NULL;
	real_vector3d const *surprise_vector = NULL;
	bool damage_direction_valid = false;
	real_vector3d damage_direction;

	if (prop_index != NONE)
	{
		pref = PROP_REF_GET(prop_index);
		view = prop_view_get(pref);
		match_assert(THIS_FILE, 748, prop_acknowledged(pref));
	}

	if (view != NULL)
	{
		surprise_vector = &view->actor_to_prop;
	}
	else if (damage_velocity != NULL)
	{
		real mag_sq = magnitude_squared3d(damage_velocity);
		if (mag_sq > 0.25f)
		{
			scale_vector3d(damage_velocity, -1.0f / square_root(mag_sq), &damage_direction);
			surprise_vector = &damage_direction;
			damage_direction_valid = true;
		}
	}

	if (pref == NULL || PROP_GET(pref->prop_index)->enemy)
	{
		if (actor->state.mode < _actor_mode_combat)
		{
			actor_stimulus_surprise(actor_index, _actor_surprise_unprepared_damage, prop_index, surprise_vector);
		}
	}

	if (pref != NULL && PROP_GET(pref->prop_index)->enemy)
	{
		actor_stimulus_initiate_combat(actor_index);
	}

	if (prop_index != NONE && _glance_priority_look >= actor->control.glance_priority)
	{
		actor->control.glance_timer = (short)game_seconds_to_ticks_round(2.0f);
		actor->control.glance_direction.type = _direction_specification_prop;
		actor->control.glance_direction.prop_index = prop_index;
		actor->control.glance_priority = _glance_priority_look;
	}
}

static void actor_stimulus_initiate_combat(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	actor->state.suppress_combat = false;
}

void actor_stimulus_bumped(long actor_index, long prop_index)
{
	actor_datum *actor = actor_get(actor_index);

	if (_glance_priority_look >= actor->control.glance_priority)
	{
		actor->control.glance_timer = (short)game_seconds_to_ticks_round(1.5f);
		actor->control.glance_direction.type = _direction_specification_prop;
		actor->control.glance_direction.prop_index = prop_index;
		actor->control.glance_priority = _glance_priority_look;
	}
}

void actor_stimulus_environmental_noise(long actor_index, long object_index, real_point3d const *position, short count)
{
	if (_glance_priority_look >= actor_get(actor_index)->control.glance_priority)
	{
		actor_get(actor_index)->control.glance_timer = (short)game_seconds_to_ticks_round(4.0f);
		actor_get(actor_index)->control.glance_direction.type = _direction_specification_object;
		actor_get(actor_index)->control.glance_direction.object_index = object_index;
		actor_get(actor_index)->control.glance_priority = _glance_priority_look;
	}
}

void actor_stimulus_weapon_impact(long actor_index, long object_index, real_point3d const *position, short count)
{
}

void actor_stimulus_weapon_detonation(long actor_index, long object_index, real_point3d const *position, short count)
{
	prop_perceive(actor_index, object_index, _perception_modality_sound, NONE, NONE, NONE);
	actor_stimulus_initiate_combat(actor_index);
}

void actor_stimulus_heard_shooting(long actor_index, long prop_index, long actor_source_index)
{
	prop_ref_datum *pref = NULL;

	if (prop_index != NONE)
	{
		pref = PROP_REF_GET(prop_index);
	}

	actor_stimulus_initiate_combat(actor_index);

	if (pref != NULL && PROP_GET(pref->prop_index)->enemy)
	{
		prop_perceive(actor_index, pref->object_index, _perception_modality_sound, prop_index, NONE, NONE);
	}
	else
	{
		unit_datum *unit = NULL;
		actor_datum *friend_actor = NULL;

		if (actor_source_index != NONE)
		{
			friend_actor = actor_get(actor_source_index);
		}

		if (pref != NULL)
		{
			unit = unit_get(pref->object_index);
		}
		else if (friend_actor != NULL)
		{
			unit = unit_get(friend_actor->meta.unit_index);
		}

		if (unit != NULL)
		{
			if (unit->unit.player_index != NONE)
			{
				player_datum *friend_player = player_get(unit->unit.player_index);

				if (friend_player->aim_assist_object_index != NONE
					&& friend_player->aim_assist_timestamp + game_seconds_to_ticks_round(3.0f) >= game_time_get()
					&& TEST_BIT(_object_mask_unit, object_get_type(friend_player->aim_assist_object_index)))
				{
					actor_datum *actor = actor_get(actor_index);
					unit_datum *target_unit = unit_get(friend_player->aim_assist_object_index);

					if (game_team_is_enemy(actor->meta.team_index, target_unit->unit.team_index))
					{
						prop_perceive(actor_index, friend_player->aim_assist_object_index, _perception_modality_sound, NONE, NONE, NONE);
					}
				}
			}
			else if (unit->unit.actor_index != NONE)
			{
				if (friend_actor == NULL)
				{
					friend_actor = actor_get(unit->unit.actor_index);
				}

				if (friend_actor->state.combat_status >= _actor_combat_status_certain)
				{
					long friend_target_prop_index = friend_actor->target.target_prop_index;

					if (friend_target_prop_index != NONE)
					{
						prop_ref_datum *friend_target_prop = PROP_REF_GET(friend_target_prop_index);
						prop_perceive(actor_index, friend_target_prop->object_index, _perception_modality_sound, NONE, unit->unit.actor_index, friend_target_prop_index);
					}
				}
			}
		}
	}
}

void actor_stimulus_prop_just_killed(long actor_index, long prop_index, long prop_actor_index)
{
	bool enemy = false;
	actor_datum *actor = actor_get(actor_index);
	actor_datum *other_actor = actor_get(prop_actor_index);
	prop_ref_datum *pref = NULL;

	match_assert(THIS_FILE, 928, prop_actor_index != NONE);

	if (prop_index != NONE)
	{
		pref = PROP_REF_GET(prop_index);
		enemy = PROP_GET(pref->prop_index)->enemy;
	}
	else
	{
		enemy = game_team_is_enemy(actor->meta.team_index, other_actor->meta.team_index);
	}

	if (!enemy)
	{
		if (distance_squared3d(&other_actor->input.position.body_position, &actor->input.position.body_position) < 64.0f && other_actor != NULL)
		{
			actor_type_definition *type_definition = actor_type_definition_get(actor->meta.type);

			if (other_actor->meta.type == type_definition->leader_type)
			{
				behavior_stimulus_register(actor_index, _leader_dead_retreat_impulse, 1, _desire_important, _root_behavior, _dive_impulse, _custom_entry_type_after);
			}
			else if (other_actor->meta.type == actor->meta.type)
			{
				behavior_stimulus_register(actor_index, _peer_dead_retreat_impulse, 1, _desire_important, _root_behavior, _dive_impulse, _custom_entry_type_after);
			}
		}

		if (other_actor != NULL && other_actor->meta.type == actor->meta.type)
		{
			behavior_stimulus_register(actor_index, _last_man_berserk_impulse, 1, _desire_important, _root_behavior, NONE, _custom_entry_type_pre);
		}
	}
}

void actor_stimulus_prop_fleeing(long actor_index, long friend_index)
{
}

void actor_stimulus_vehicle_eviction(long actor_index, long player_index)
{
	actor_datum *actor = actor_get(actor_index);

	if (actor->input.root_vehicle_index != NONE)
	{
		match_assert(THIS_FILE, 1014, actor->meta.unit_index != NONE);

		unit_datum *unit = unit_get(actor->meta.unit_index);
		long vehicle_index = unit->object.parent_object_index;
		long seat_index = unit->unit.parent_seat_index;

		if (actor->input.driver)
		{
			actor_say(_dialogue_evict_driver, actor_index, actor->input.root_vehicle_index, NONE, NULL);
		}
		else if (actor->input.gunner)
		{
			actor_say(_dialogue_evict_gunner, actor_index, actor->input.root_vehicle_index, NONE, NULL);
		}
		else
		{
			actor_say(_dialogue_evict_passenger, actor_index, actor->input.root_vehicle_index, NONE, NULL);
		}

		if (unit_action_submit(actor->meta.unit_index, _unit_action_vehicle_exit))
		{
			actor->memory.recent_vehicle_disallow_ticks = (short)game_seconds_integer_to_ticks(15);

			if (player_index != NONE)
			{
				ai_player_state *player_state = ai_player_state_get(player_index);

				if (player_state != NULL)
				{
					player_state->recent_vehicle_index = vehicle_index;
					player_state->recent_seat_index = (short)seat_index;
					player_state->recent_vehicle_ticks = (short)game_seconds_integer_to_ticks(5);
				}
			}
		}
	}
}
