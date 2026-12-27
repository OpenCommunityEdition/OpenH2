/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_perception.h"
#include "ai/actor_stimulus.h"
#include "ai/actor_types.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_creatures.h"
#include "ai/ai_debug.h"
#include "ai/ai_dialogue.h"
#include "ai/clump.h"
#include "ai/event_handling.h"
#include "ai/pathfinding_utilities.h"
#include "ai/props.h"
#include "ai/squads.h"
#include "ai/swarms.h"
#include "cache/cache_files.h"
#include "creatures/creatures.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "game/cheats.h"
#include "game/game_time.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "physics/character_physics.h"
#include "saved_games/game_state_allocation.h"
#include "scenario/scenario.h"
#include "tag_files/tag_group_tags.h"
#include "units/bipeds.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "..\\ai\\props.cpp"

/* ---------- macros */

#define SQUAD_GET_ABSOLUTE(index) (DATUM_GET_ABSOLUTE(squad_data, (index), squad_datum))
#define UNIT_TRY_AND_GET(index) ((unit_datum *)object_try_and_get_and_verify_type((index), _object_mask_unit))

/* ---------- types */

class c_allocation_base;
class c_gamestate_allocation;

/* ---------- prototypes */

long prop_new_tracking_datum(long actor_index, long prop_index, short importance);
void prop_reset_search(long pref_index);
static long prop_object_get_actor_index(long object_index);

/* ---------- globals */

s_data_array *prop_data;
s_data_array *prop_ref_data;
s_data_array *tracking_data;

prop_type global_prop_types[k_prop_type_count] =
{
	{ _prop_type_unused, 0, NONE, NONE, NONE, NULL },
	{ _prop_type_enemy, 5, _prop_acknowledge_never, _prop_update_never, _prop_track_always, NULL },
	{ _prop_type_friend, 2, _prop_acknowledge_never, _prop_update_on_observation, _prop_track_never, NULL },
	{ _prop_type_danger_zone, 5, _prop_acknowledge_never, _prop_update_on_observation, _prop_track_never, NULL },
	{ _prop_type_vehicle, 1, _prop_acknowledge_once, _prop_update_always, _prop_track_never, NULL },
	{ _prop_type_neutral_body, 1, _prop_acknowledge_once, _prop_update_always, _prop_track_never, NULL },
	{ _prop_type_enemy_body, 1, _prop_acknowledge_once, _prop_update_always, _prop_track_never, NULL },
	{ _prop_type_friend_body, 1, _prop_acknowledge_once, _prop_update_always, _prop_track_never, NULL },
	{ _prop_type_interesting_object, 1, _prop_acknowledge_once, _prop_update_always, _prop_track_never, NULL }
};

static real const k_prop_orphan_lifespan = 30.0f;
static real const k_active_camouflage_invisible_threshold = 0.8f;
static real const k_player_active_camouflage_invisible_threshold = 0.05f;
static real const k_you_snooze_you_lose_your_tracking_datums_timeout = 15.0f;

static profile_section ai_prop_state_refresh = { "ai_prop_state_refresh", NONE, true };
static profile_section ai_prop_perceive = { "ai_prop_perceive", NONE, true };

/* ---------- code */

void props_initialize(void)
{
	prop_data = data_new("prop", 256, sizeof(prop_datum), 0, THIS_FILE, 70, (c_allocation_base *)g_gamestate_allocation);
	prop_ref_data = data_new("prop_ref", 1024, sizeof(prop_ref_datum), 0, THIS_FILE, 71, (c_allocation_base *)g_gamestate_allocation);
	tracking_data = data_new("tracking", 100, sizeof(tracking_datum), 0, THIS_FILE, 72, (c_allocation_base *)g_gamestate_allocation);

	match_assert(THIS_FILE, 74, prop_data);
	match_assert(THIS_FILE, 75, prop_ref_data);
	match_assert(THIS_FILE, 76, tracking_data);
}

void props_dispose(void)
{
}

void props_initialize_for_new_map(void)
{
	data_make_valid(prop_data);
	data_make_valid(prop_ref_data);
	data_make_valid(tracking_data);
}

void props_dispose_from_old_map(void)
{
	data_make_invalid(prop_data);
	data_make_invalid(prop_ref_data);
	data_make_invalid(tracking_data);
}

void prop_ref_delete(long actor_index, long clump_index, long prop_ref_index)
{
	prop_ref_datum *pref = PROP_REF_GET(prop_ref_index);
	if (actor_index != NONE)
	{
		actor_remove_prop_ref(pref);
	}
	if (clump_index != NONE)
	{
		clump_remove_prop_ref(pref);
	}
	if (pref->tracking_index != NONE)
	{
		datum_delete(tracking_data, pref->tracking_index);
	}
	datum_delete(prop_ref_data, prop_ref_index);
}

bool prop_acknowledge(long actor_index, long prop_index, short importance)
{
	prop_ref_datum *pref = PROP_REF_GET(prop_index);
	prop_datum *cprop = PROP_GET(pref->prop_index);
	bool first_acknowledgement = false;
	bool was_immediate = false;

	match_assert(THIS_FILE, 144, pref->actor_index == actor_index);

	pref->type = cprop->type;
	pref->salience = MAX(importance, MAX(cprop->importance, pref->salience));

	first_acknowledgement = pref->status == _prop_status_unacknowledged;
	was_immediate = pref->status >= _prop_status_acknowledged && pref->status <= _prop_status_becoming_orphaned;
	pref->status = _prop_status_acknowledged;

	if (track_prop_ref(pref) && !tracking_prop_ref(pref))
	{
		prop_new_tracking_datum(actor_index, prop_index, pref->salience);
	}

	if (!was_immediate)
	{
		actor_position_data sense_position;
		actor_position_data prop_position_data;

		prop_state_get(pref)->needs_update = true;
		if (cprop->status <= _prop_status_unacknowledged && global_prop_types[cprop->type].acknowledgement_policy == _prop_acknowledge_once)
		{
			clump_prop_acknowledge(cprop, NULL);
		}

		actor_perception_find_target_data(pref->object_index, &prop_position_data);
		if (actor_perception_find_sense_position(actor_index, &prop_position_data.body_position, &sense_position))
		{
			actor_prop_state_refresh(actor_index, prop_index, &sense_position, &prop_position_data, false);
		}

		actor_stimulus_prop_acknowledged(actor_index, prop_index, first_acknowledgement);
	}

	return true;
}

long track_prop_ref(long actor_index, long prop_index, short importance)
{
	long result = NONE;
	prop_ref_datum *pref = PROP_REF_GET(prop_index);

	match_assert(THIS_FILE, 189, !tracking_prop_ref(pref));

	if (pref->status < _prop_status_acknowledged)
	{
		prop_acknowledge(actor_index, prop_index, importance);
		result = pref->tracking_index;
	}
	else
	{
		result = prop_new_tracking_datum(actor_index, prop_index, importance);
	}

	return result;
}

void prop_initialize_state(prop_state *state)
{
	state->parent_object_index = NONE;
	state->dangerous_vehicle_driver = false;
	state->fighting = false;
	state->dead = false;
	state->flying = false;
	state->in_combat = false;
	state->just_died = false;
	state->last_update_time = NONE;
	state->noncombat = true;
	state->shooting = false;
	state->underwater = false;
	state->vehicle_gunner = false;
	state->vehicle_index = NONE;
	state->preferred_target = false;
	state->pathfinding_point.point = *global_origin3d;
	state->pathfinding_point.reference_frame = NONE;
	state->pathfinding_sector_index = NONE;
	state->pathfinding_data_valid = false;
}

void prop_initialize_view(prop_view *view)
{
	view->awareness_of_me = 0.0f;
	view->damage_inflicted_on_me = 0.0f;
	view->damage_inflicted_by_me = 0.0f;
	view->scariness = 0.0f;
	view->last_new_position_valid = false;
	view->last_visible_time = NONE;
	view->first_sighted_time = NONE;
	view->last_unreachable_time = NONE;
	view->line_of_sight = _ai_line_of_sight_obstructed;
	view->orphan_los = _ai_line_of_sight_obstructed;
	view->orphan_visibility = 0;
	view->orphan_hint_vector = *global_zero_vector3d;
	view->orphaned_time = NONE;
	view->advancing = false;
	view->advancing_ticks = 0;
	prop_view_reset_search(view);
}

void prop_view_reset_search(prop_view *view)
{
	view->tried_to_presearch = false;
	view->abandoned_search = false;
	view->abandoned_search_restricted = false;
	view->pursuit_location.type = _pursuit_location_target;
	view->initiate_search = true;
	view->initiate_presearch = true;
	view->orphan_inspected = false;
	view->orphan_inspection_ticks = 0;
	view->orphan_visibility = 0;
}

void prop_reset_search(long pref_index)
{
	prop_ref_datum *pref = PROP_REF_GET(pref_index);
	prop_view *view = prop_view_get(pref);
	if (view != NULL)
	{
		prop_view_reset_search(view);
	}

	prop_datum *prop = PROP_GET(pref->prop_index);
	prop->vocalized_investigate = false;
	prop->vocalized_pursuit = false;
	prop->vocalized_pursuit_failure = false;
}

long prop_new_tracking_datum(long actor_index, long prop_index, short importance)
{
	actor_datum *actor = actor_get(actor_index);
	short lowest_importance;
	short slot;
	prop_ref_datum *pdatum;
	long result;
	long chosen_update_time;

	slot = NONE;
	chosen_update_time = NONE;
	lowest_importance = NONE;
	result = NONE;
	pdatum = PROP_REF_GET(prop_index);

	match_assert(THIS_FILE, 295, track_prop_ref(pdatum));

	for (short i = 0; i < MAXIMUM_TRACKED_PROPS_PER_ACTOR; i++)
	{
		long index = actor->meta.tracks[i];
		if (index != NONE)
		{
			prop_ref_datum *pref = PROP_REF_TRY_AND_GET(index);
			if (pref != NULL)
			{
				if (pref->salience < importance
					&& (slot == NONE
						|| pref->salience < lowest_importance
						|| (pref->salience == lowest_importance
							&& prop_state_get(pref)->last_update_time < chosen_update_time)))
				{
					slot = i;
					lowest_importance = pref->salience;
					chosen_update_time = prop_state_get(pref)->last_update_time;
				}
			}
			else
			{
				actor->meta.tracks[i] = NONE;
				slot = i;
				break;
			}
		}
		else
		{
			slot = i;
			break;
		}
	}

	if (slot != NONE)
	{
		long index = actor->meta.tracks[slot];
		if (index != NONE)
		{
			prop_ref_datum *pref = PROP_REF_GET(index);

			match_assert(THIS_FILE, 340, index != prop_index);

			prop_unacknowledge(pref->actor_index, index);
		}

		result = datum_new(tracking_data);
		if (result == NONE && tracking_data_cleanup())
		{
			result = datum_new(tracking_data);
		}

		if (result != NONE)
		{
			prop_ref_datum *pref = PROP_REF_GET(prop_index);
			pref->tracking_index = result;
			actor->meta.tracks[slot] = prop_index;

			tracking_datum *tracking = TRACKING_GET(result);
			prop_initialize_state(&tracking->state);
			prop_initialize_view(&tracking->view);
		}
		else
		{
			actor->meta.tracks[slot] = NONE;
		}
	}

	return result;
}

void prop_remove_tracking(long actor_index, long prop_index)
{
	prop_ref_datum *pref = PROP_REF_GET(prop_index);

	match_assert(THIS_FILE, 376, pref->tracking_index != NONE);

	datum_delete(tracking_data, pref->tracking_index);
	pref->tracking_index = NONE;

	actor_datum *actor = actor_get(actor_index);
	for (short i = 0; i < MAXIMUM_TRACKED_PROPS_PER_ACTOR; i++)
	{
		if (actor->meta.tracks[i] == prop_index)
		{
			actor->meta.tracks[i] = NONE;
			break;
		}
	}

	if (track_prop_ref(pref))
	{
		pref->status = _prop_status_unacknowledged;
	}
	else if (pref->status >= _prop_status_orphan || pref->status == _prop_status_becoming_orphaned)
	{
		pref->status = _prop_status_acknowledged;
	}
}

void prop_unacknowledge(long actor_index, long prop_index)
{
	prop_ref_datum *pref = PROP_REF_GET(prop_index);
	if (pref->tracking_index != NONE)
	{
		prop_remove_tracking(actor_index, prop_index);
	}
	pref->status = _prop_status_unacknowledged;
	pref->awareness = 0.0f;
}

void prop_orphan(long actor_index, long orphan_prop_index)
{
	prop_ref_datum *orphan_prop = PROP_REF_GET(orphan_prop_index);
	prop_state *state = prop_state_get(orphan_prop);
	prop_view *view = prop_view_get(orphan_prop);

	match_assert(THIS_FILE, 432, orphan_prop->actor_index == actor_index);

	bool was_orphan_before = orphan_prop->status >= _prop_status_orphan;
	orphan_prop->status = _prop_status_orphan;
	if (view != NULL && !was_orphan_before)
	{
		view->orphan_inspection_ticks = 0;
		view->last_new_position_valid = true;
		view->last_new_position = state->body_position;
		view->orphan_visibility = orphan_prop->visibility;
		view->orphan_los = view->line_of_sight;
		prop_reset_search(orphan_prop_index);
		view->orphan_lifespan_ticks = (short)game_seconds_to_ticks_round(k_prop_orphan_lifespan);
		view->orphaned_time = game_time_get();
		view->advancing = false;
		view->advancing_ticks = 0;
		if (view->last_visible_time >= 0)
		{
			real_point3d origin;

			object_get_origin(orphan_prop->object_index, &origin);
			vector_from_points3d(&state->body_position, &origin, &view->orphan_hint_vector);
			normalize3d(&view->orphan_hint_vector);
		}
		else
		{
			view->orphan_hint_vector = *global_zero_vector3d;
		}
	}
}

short prop_get_visibility(long actor_index, long pref_index, bool player, short line_of_sight, actor_position_data *sense_position, actor_position_data *target_data, bool *out_of_range)
{
	short visibility = 0;
	actor_datum *actor = actor_get(actor_index);
	squad_datum *squad = actor->meta.squad_index != NONE ? SQUAD_GET_ABSOLUTE(DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.squad_index)) : NULL;
	prop_ref_datum *pref = PROP_REF_GET(pref_index);
	unit_datum *prop_unit = UNIT_TRY_AND_GET(pref->object_index);
	bool enemy = pref->type == _prop_type_enemy;
	short lighting = _prop_lighting_bright;
	bool invisible = (squad != NULL && TEST_BIT(squad->flags, _squad_runtime_blind_bit)) || actor->state.mode == _actor_mode_asleep || actor->state.blind;

	if ((ai_behavior_modification_allowed() && AI_DEBUG_ENABLED(blind))
		|| (ai_behavior_modification_allowed() && AI_DEBUG_ENABLED(invisible_player) && player))
	{
		invisible = true;
	}

	if (prop_unit != NULL
		&& ((player && prop_unit->unit.active_camouflage > k_player_active_camouflage_invisible_threshold)
			|| (!player && prop_unit->unit.active_camouflage > k_active_camouflage_invisible_threshold)))
	{
		if (enemy)
		{
			invisible = true;
		}
		else
		{
			invisible |= (player && pref->distance > 4.0f);
		}
	}

	if (invisible)
	{
		visibility = 0;
	}
	else
	{
		bool use_frustum = true;
		if (actor->input.vehicle_driver_type == _actor_vehicle_driver_directional_flying)
		{
			use_frustum = false;
		}
		else if (actor->meta.type == _actor_mounted_weapon)
		{
			use_frustum = false;
		}
		else if (!enemy && pref->type != _prop_type_danger_zone)
		{
			use_frustum = false;
		}
		else if (pref->status >= _prop_status_acknowledged && pref->status <= _prop_status_becoming_orphaned)
		{
			use_frustum = false;
		}
		else if (actor->state.suppress_combat)
		{
			use_frustum = false;
		}

		visibility = actor_visibility_at_point(
			actor_index,
			sense_position,
			&target_data->head_position,
			&target_data->body_position,
			lighting,
			line_of_sight,
			use_frustum,
			player,
			actor_get_perception_knowledge(actor_index, NONE),
			out_of_range);
	}

	return visibility;
}

short prop_get_audibility(long actor_index, long object_index, short stimulus, actor_position_data *sense_position, real_point3d *body_position, location *body_location, short line_of_sight)
{
	actor_datum *actor = actor_get(actor_index);
	squad_datum *squad = actor->meta.squad_index != NONE ? SQUAD_GET_ABSOLUTE(DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.squad_index)) : NULL;
	short audibility = 0;

	if ((ai_behavior_modification_allowed() && AI_DEBUG_ENABLED(deaf))
		|| (squad != NULL && TEST_BIT(squad->flags, _squad_runtime_deaf_bit)))
	{
		audibility = 0;
	}
	else
	{
		if (stimulus == _prop_stimulus_shooting || stimulus == 2)
		{
			audibility = _actor_perception_unmistakable;
		}
		else
		{
			long sound_unit_index = object_index;
			unit_datum *unit = UNIT_TRY_AND_GET(object_index);
			if (unit != NULL)
			{
				if (unit->unit.actor_index != NONE && actor_get(unit->unit.actor_index)->meta.type == _actor_mounted_weapon)
				{
					sound_unit_index = NONE;
				}
				else if (unit->object.parent_object_index != NONE)
				{
					object_datum *parent_object = object_get(unit->object.parent_object_index);
					if (parent_object->object.object_identifier.get_type() == _object_type_vehicle)
					{
						sound_unit_index = unit->object.parent_object_index;
					}
				}
			}

			unit_datum *sound_unit = UNIT_TRY_AND_GET(sound_unit_index);
			if (sound_unit != NULL)
			{
				unit_definition *sound_unit_definition = (unit_definition *)tag_get(UNIT_DEFINITION_TAG, sound_unit->definition_index);
				audibility = actor_audibility_at_point(
					actor_index,
					sense_position,
					body_position,
					body_location,
					ice_cream_flavor_available(_ice_cream_flavor_whuppopotamus) ? 2 : match_assert_return(THIS_FILE, 610, sound_unit_definition)->unit.constant_sound,
					1.0f,
					line_of_sight);
			}
		}
	}

	return audibility;
}

short prop_get_ineffability(long actor_index, long pref_index)
{
	short ineffability = 0;
	prop_ref_datum *pref = PROP_REF_GET(pref_index);
	if (pref->stimulus == _prop_stimulus_magic_sight)
	{
		ineffability = _actor_perception_unmistakable;
	}
	return ineffability;
}

bool prop_state_refresh(prop_state *state, long object_index, short stimulus, actor_position_data *target_data)
{
	bool refresh_prop = true;
	long current_time = game_time_get();

	profile_enter(ai_prop_state_refresh);

	if (state->last_update_time == current_time)
	{
		refresh_prop = false;
	}

	if (refresh_prop)
	{
		actor_position_data prop_position_data;
		object_datum *prop_object = object_get(object_index);
		unit_datum *prop_unit = NULL;
		creature_datum *prop_creature = NULL;
		actor_datum *actor = NULL;
		long prop_actor_index = NONE;

		if (TEST_FLAG(_object_mask_unit, prop_object->object.object_identifier.get_type()))
		{
			prop_unit = (unit_datum *)prop_object;
		}
		else if (prop_object->object.object_identifier.get_type() == _object_type_creature)
		{
			prop_creature = (creature_datum *)prop_object;
		}

		if (prop_unit != NULL && prop_unit->unit.actor_index != NONE)
		{
			actor = actor_get(prop_unit->unit.actor_index);
			prop_actor_index = prop_unit->unit.actor_index;
		}
		else if (prop_creature != NULL && prop_creature->creature.ai_state_type == _ai_creature_state_swarm)
		{
			swarm_creature_state *creature_state = prop_creature->creature.ai_state_type == _ai_creature_state_swarm
				? (swarm_creature_state *)OBJECT_HEADER_BLOCK_GET(object_index, prop_creature, &prop_creature->creature.ai_state_storage)
				: NULL;
			if (creature_state != NULL && creature_state->actor_index != NONE)
			{
				actor = actor_get(creature_state->actor_index);
				prop_actor_index = creature_state->actor_index;
			}
		}

		if (target_data == NULL)
		{
			actor_perception_find_target_data(object_index, &prop_position_data);
			target_data = &prop_position_data;
		}

		if (target_data != NULL)
		{
			state->head_position = target_data->head_position;
			state->body_position = target_data->body_position;
			state->body_location = target_data->body_location;
			state->velocity = target_data->velocity;
		}
		else
		{
			unit_get_head_position(object_index, &state->head_position);
			object_get_origin(object_index, &state->body_position);
			state->velocity = prop_object->object.translational_velocity;
			state->body_location = object_get(object_get_ultimate_parent(object_index))->object.location;
		}

		if (prop_unit != NULL)
		{
			unit_get_body_position(object_index, &state->center_of_mass);
			state->preferred_target = prop_unit->unit.flags.test(_unit_preferred_target_bit);
		}
		else if (prop_creature != NULL)
		{
			creature_get_center_of_mass(object_index, &state->center_of_mass);
		}
		else
		{
			state->center_of_mass = state->body_position;
		}

		state->underwater = scenario_location_underwater(&state->body_location, &state->center_of_mass, NULL);
		state->vehicle_index = NONE;
		state->vehicle_gunner = false;
		state->dangerous_vehicle_driver = false;
		state->parent_object_index = NONE;
		state->shooting = stimulus == _prop_stimulus_shooting;

		if (prop_object->object.parent_object_index != NONE)
		{
			object_datum *parent_object = object_get(prop_object->object.parent_object_index);
			if (prop_unit != NULL && parent_object->object.object_identifier.get_type() == _object_type_vehicle)
			{
				vehicle_datum *parent_unit = (vehicle_datum *)parent_object;
				state->vehicle_index = ai_get_root_vehicle(prop_unit->object.parent_object_index);
				state->vehicle_gunner = parent_unit->unit.weapon_control_unit_index == object_index
					|| prop_unit->object.object_identifier.get_type() == _actor_mounted_weapon; /* an original bug: this is no object type */
				state->dangerous_vehicle_driver = parent_unit->unit.motion_control_unit_index == object_index
					&& vehicle_causes_collision_damage(state->vehicle_index);
			}
			else if (TEST_FLAG(_object_mask_unit, parent_object->object.object_identifier.get_type()))
			{
				state->parent_object_index = prop_object->object.parent_object_index;
			}
		}

		if (object_pathfinding_immediate(object_index))
		{
			prop_find_pathfinding_location_internal(object_index, state);
		}
		else
		{
			state->pathfinding_data_valid = false;
		}

		{
			long parent_object_index = object_get_ultimate_parent(object_index);
			object_datum *parent_object = object_get(parent_object_index);
			short parent_object_type = parent_object->object.object_identifier.get_type();
			switch (parent_object_type)
			{
			case _object_type_biped:
				state->flying = ((biped_datum *)parent_object)->biped.physics.get_mode() == c_character_physics_component::_mode_flying;
				break;
			case _object_type_vehicle:
				{
					struct vehicle_definition *vehicle_definition = (struct vehicle_definition *)tag_get(VEHICLE_DEFINITION_TAG, parent_object->definition_index);
					if (match_assert_return(THIS_FILE, 775, vehicle_definition)->vehicle.flags.test(_vehicle_ai_driver_flying_bit))
					{
						state->flying = true;
					}
					else
					{
						state->flying = false;
					}
				}
				break;
			case _object_type_creature:
				state->flying = ((creature_datum *)parent_object)->creature.physics.get_mode() == c_character_physics_component::_mode_flying;
				break;
			default:
				state->flying = false;
				break;
			}
		}

		{
			bool died = prop_object->object.damage_flags.test(_object_dead_bit);
			state->just_died = died && !state->dead;
			state->dead = died;

			bool noncombat;
			bool in_combat;
			bool fighting;
			if (prop_actor_index == NONE)
			{
				noncombat = false;
				in_combat = false;
				fighting = !state->dead;
			}
			else
			{
				noncombat = actor_is_noncombat(prop_actor_index);
				in_combat = actor_in_combat(prop_actor_index);
				fighting = actor_is_fighting(prop_actor_index);
			}

			state->noncombat = noncombat;
			state->in_combat = in_combat;
			state->fighting = fighting;
		}
		state->last_update_time = current_time;
	}

	profile_exit(ai_prop_state_refresh);

	return refresh_prop;
}

bool prop_perceive(long actor_index, long object_index, short modality, long current_prop_index, long friend_actor_index, long friend_prop_index)
{
	bool res = false;

	profile_enter(ai_prop_perceive);

	prop_ref_datum *friend_prop = NULL;
	short importance = _clump_importance_moderate;
	bool newly_acknowledged = false;

	if (friend_prop_index != NONE)
	{
		friend_prop = PROP_REF_GET(friend_prop_index);
		importance = friend_prop->salience;
	}

	if (current_prop_index == NONE)
	{
		current_prop_index = prop_ref_get_by_object_index(actor_index, object_index, true);
	}

	if (current_prop_index != NONE)
	{
		prop_ref_datum *current_prop = PROP_REF_GET(current_prop_index);
		prop_state *state = prop_state_get(current_prop);
		prop_view *view = prop_view_get(current_prop);

		if (current_prop->status < _prop_status_acknowledged || current_prop->status > _prop_status_becoming_orphaned)
		{
			if (current_prop->status < _prop_status_acknowledged)
			{
				match_assert(THIS_FILE, 875, !tracking_prop_ref(current_prop));

				prop_acknowledge(actor_index, current_prop_index, importance);
				view = prop_view_get(current_prop);
				state = prop_state_get(current_prop);
				newly_acknowledged = true;
			}

			if (allow_orphanhood(current_prop))
			{
				if (newly_acknowledged)
				{
					prop_orphan(actor_index, current_prop_index);
				}

				if (friend_prop_index != NONE)
				{
					prop_state *friend_state = prop_state_get(friend_prop);
					prop_view *friend_view;
					if (state != friend_state && friend_state->last_update_time > state->last_update_time)
					{
						csmemcpy(state, friend_state, sizeof(prop_state));
						if (view != NULL)
						{
							friend_view = prop_view_get(friend_prop);
							if (friend_view != NULL)
							{
								view->orphan_hint_vector = friend_view->orphan_hint_vector;
							}
						}

						actor_position_data sense_position;
						if (actor_perception_find_sense_position(actor_index, &state->body_position, &sense_position))
						{
							current_prop->distance = distance3d(&sense_position.body_position, &state->body_position);
						}
					}
				}
				else if (state->last_update_time < game_time_get())
				{
					actor_position_data target_data;
					actor_perception_find_target_data(current_prop->object_index, &target_data);

					actor_position_data sense_position;
					if (actor_perception_find_sense_position(actor_index, &prop_state_get(current_prop)->body_position, &sense_position))
					{
						actor_prop_state_refresh(actor_index, current_prop_index, &sense_position, &target_data, true);
					}
				}

				if (view != NULL)
				{
					view->orphan_lifespan_ticks = (short)game_seconds_to_ticks_round(k_prop_orphan_lifespan);

					real min_distance;
					if (current_prop->distance < 10.0f)
					{
						min_distance = 1.5f;
					}
					else
					{
						min_distance = (real)((current_prop->distance - 10.0f) * 0.5 + 1.5);
					}

					if (!newly_acknowledged
						&& (!view->last_new_position_valid
							|| distance_squared3d(&state->body_position, &view->last_new_position) > min_distance * min_distance))
					{
						prop_reset_search(current_prop_index);
						if (view->last_new_position_valid)
						{
							vector_from_points3d(&view->last_new_position, &state->body_position, &view->orphan_hint_vector);
							normalize3d(&view->orphan_hint_vector);
						}
						else
						{
							view->orphan_hint_vector = *global_zero_vector3d;
						}
						view->last_new_position = state->body_position;
						view->last_new_position_valid = true;
					}
				}
			}

			switch (modality)
			{
			case _perception_modality_sound:
				actor_stimulus_prop_sound(actor_index, current_prop_index, newly_acknowledged);
				break;
			default:
				break;
			}
		}

		if (current_prop != NULL && view != NULL)
		{
			view->target_weight = actor_compute_prop_target_weight(actor_index, current_prop_index);
		}
		res = true;
	}

	profile_exit(ai_prop_perceive);

	return res;
}

void actor_prop_abandon_search(long actor_index, long pref_index, short reason)
{
	actor_datum *actor = actor_get(actor_index);
	if (pref_index != NONE)
	{
		prop_ref_datum *pref = PROP_REF_GET(pref_index);
		prop_view *view = prop_view_get(pref_index);
		if (view != NULL)
		{
			view->abandoned_search = true;
			if (reason == _pursuit_failure_restricted)
			{
				view->abandoned_search_restricted = true;
			}
			if (clump_prop_search_allow_vocalization(actor_index, actor->meta.clump_index, pref->prop_index))
			{
				bool said = false;
				switch (reason)
				{
				case _pursuit_failure_time:
					said = actor_say(_dialogue_abandoned_search_time, actor_index, pref->object_index, NONE, NULL);
					break;
				case _pursuit_failure_space:
					said = actor_say(_dialogue_abandoned_search_space, actor_index, pref->object_index, NONE, NULL);
					break;
				case _pursuit_failure_restricted:
					said = actor_say(_dialogue_abandoned_search_restricted, actor_index, pref->object_index, NONE, NULL);
					if (!said)
					{
						said = actor_say(_dialogue_taunt, actor_index, pref->object_index, NONE, NULL);
					}
					break;
				default:
					break;
				}

				if (said)
				{
					prop_datum *cprop = PROP_GET(pref->prop_index);
					cprop->vocalized_pursuit_failure = true;
				}
			}
		}
	}
}

void actor_disregard_orphans(long actor_index)
{
	actor_prop_ref_iterator iterator;
	prop_ref_datum *pref;

	actor_prop_ref_iterator_new(&iterator, actor_index);
	while ((pref = actor_prop_ref_iterator_next(&iterator)) != NULL)
	{
		if (pref->status >= _prop_status_orphan)
		{
			prop_view *view = prop_view_get(pref);
			if (view != NULL)
			{
				view->abandoned_search = true;
			}
		}
	}
}

void actor_unacknowledge_orphans(long actor_index)
{
	actor_prop_ref_iterator iterator;
	prop_ref_datum *pref;

	actor_prop_ref_iterator_new(&iterator, actor_index);
	while ((pref = actor_prop_ref_iterator_next(&iterator)) != NULL)
	{
		if (pref->status >= _prop_status_orphan)
		{
			prop_unacknowledge(actor_index, iterator.index);
		}
	}
}

bool prop_should_refresh_status(prop_ref_datum *pref)
{
	bool result = false;
	prop_type *type = &global_prop_types[pref->type];
	prop_datum *prop = PROP_GET(pref->prop_index);

	if (prop->status == _prop_status_acknowledged && type->update_policy == _prop_update_always)
	{
	}
	else if (prop->status != _prop_status_acknowledged || type->track_policy >= _prop_track_always || prop->player)
	{
		result = true;
	}

	return result;
}

bool prop_acknowledged_once(prop_ref_datum *pref)
{
	bool result = false;
	prop_type *type = &global_prop_types[pref->type];
	prop_datum *prop = PROP_GET(pref->prop_index);

	if (prop->status == _prop_status_acknowledged && type->update_policy == _prop_update_always)
	{
		result = true;
	}

	return result;
}

prop_state *prop_state_get(long prop_ref_index)
{
	prop_ref_datum *pref = PROP_REF_GET(prop_ref_index);
	return prop_state_get(pref);
}

prop_state *prop_state_get(prop_ref_datum *pref)
{
	prop_state *result = NULL;
	if (global_prop_types[match_assert_return(THIS_FILE, 1142, pref)->type].update_policy == _prop_update_on_observation)
	{
		prop_datum *cprop = PROP_GET(pref->prop_index);
		result = &cprop->state;
	}
	else if (pref->tracking_index != NONE)
	{
		tracking_datum *tracking = TRACKING_GET(pref->tracking_index);
		result = &tracking->state;
	}
	else
	{
		prop_datum *cprop = PROP_GET(pref->prop_index);
		result = &cprop->state;
	}

	match_assert(THIS_FILE, 1165, result != NULL);

	return result;
}

prop_view *prop_view_get(long prop_ref_index)
{
	prop_view *result = NULL;
	prop_ref_datum *pref = PROP_REF_GET(prop_ref_index);
	if (pref->tracking_index != NONE)
	{
		tracking_datum *tracking = TRACKING_GET(pref->tracking_index);
		if (tracking != NULL)
		{
			result = &tracking->view;
		}
	}
	return result;
}

prop_view *prop_view_get(prop_ref_datum *pref)
{
	prop_view *result = NULL;
	if (match_assert_return(THIS_FILE, 1188, pref)->tracking_index != NONE)
	{
		tracking_datum *tracking = TRACKING_GET(pref->tracking_index);
		if (tracking != NULL)
		{
			result = &tracking->view;
		}
	}
	return result;
}

long prop_ref_get_acknowledged_by_object_index(long actor_index, long object_index)
{
	long prop_actor_index = NONE;
	long pref_index = NONE;
	prop_actor_index = prop_object_get_actor_index(object_index);
	actor_prop_ref_iterator iterator;
	prop_ref_datum *pref;

	actor_prop_ref_iterator_new(&iterator, actor_index);
	while ((pref = actor_prop_ref_iterator_next(&iterator)) != NULL)
	{
		prop_datum *cprop = PROP_GET(pref->prop_index);
		if (pref->status >= _prop_status_acknowledged
			&& (pref->object_index == object_index
				|| (cprop->swarm && cprop->actor_index != NONE && cprop->actor_index == prop_actor_index)))
		{
			pref_index = iterator.index;
			break;
		}
	}

	return pref_index;
}

static long prop_object_get_actor_index(long object_index)
{
	long actor_index = NONE;
	object_datum *object = object_get(object_index);

	if (TEST_FLAG(_object_mask_unit, object->object.object_identifier.get_type()))
	{
		unit_datum *unit = (unit_datum *)object;
		actor_index = unit->unit.actor_index;
	}
	else if (object->object.object_identifier.get_type() == _object_type_creature)
	{
		creature_datum *creature = (creature_datum *)object;
		swarm_creature_state *creature_state = creature->creature.ai_state_type == _ai_creature_state_swarm
			? (swarm_creature_state *)OBJECT_HEADER_BLOCK_GET(object_index, creature, &creature->creature.ai_state_storage)
			: NULL;
		if (creature_state != NULL)
		{
			actor_index = creature_state->actor_index;
		}
	}

	return actor_index;
}

long prop_ref_get_by_object_index(long actor_index, long object_index, bool acquire)
{
	long result = NONE;
	if (object_index != NONE)
	{
		actor_datum *actor = actor_get(actor_index);
		long target_actor_index = NONE;
		target_actor_index = prop_object_get_actor_index(object_index);
		if (target_actor_index != actor_index)
		{
			actor_prop_ref_iterator iterator;
			prop_ref_datum *pref;

			actor_prop_ref_iterator_new(&iterator, actor_index);
			while ((pref = actor_prop_ref_iterator_next(&iterator)) != NULL)
			{
				prop_datum *cprop = PROP_GET(pref->prop_index);
				if (pref->object_index == object_index
					|| (cprop->swarm && cprop->actor_index != NONE && cprop->actor_index == target_actor_index))
				{
					result = iterator.index;
					break;
				}
			}

			if (result == NONE && acquire && actor->meta.active && actor->meta.clump_index != NONE)
			{
				result = clump_create_new_prop_ref(actor_index, object_index, _clump_importance_extreme);
				if (result != NONE)
				{
					prop_ref_datum *pref = PROP_REF_GET(result);
					prop_datum *cprop = PROP_GET(pref->prop_index);
					cprop->forced_retention_time = game_time_get() + game_seconds_integer_to_ticks(60);
				}
			}
		}
	}

	return result;
}

bool prop_allow_state_update(prop_datum *prop)
{
	if (global_prop_types[prop->type].update_policy == _prop_update_on_observation)
	{
		long game_time = game_time_get();
		if (game_time > prop->state.last_update_time)
		{
			return true;
		}
	}
	return false;
}

bool uninspected_orphan(prop_ref_datum *pref)
{
	if (pref->status >= _prop_status_orphan)
	{
		prop_view *view = prop_view_get(pref);
		if (view != NULL)
		{
			return !view->orphan_inspected;
		}
	}
	return false;
}

bool pref_unreachable(long pref_index)
{
	bool result = false;
	prop_ref_datum *pref = PROP_REF_GET(pref_index);
	prop_view *view = prop_view_get(pref);
	if (view != NULL)
	{
		result = view->last_unreachable_time != NONE;
	}
	return result;
}

real pref_target_weight(prop_ref_datum *pref)
{
	prop_view *view = prop_view_get(pref);
	if (view != NULL)
	{
		return view->target_weight;
	}
	return 0.0f;
}

bool pref_inspected_orphan(prop_ref_datum *pref)
{
	if (pref->status >= _prop_status_orphan)
	{
		prop_view *view = prop_view_get(pref);
		if (view != NULL)
		{
			return view->orphan_inspected;
		}
		return false;
	}
	return false;
}

bool track_prop_ref(prop_ref_datum *pref)
{
	return global_prop_types[pref->type].track_policy == _prop_track_always;
}

bool allow_orphanhood(prop_ref_datum *pref)
{
	prop_datum *cprop = PROP_GET(pref->prop_index);
	bool result = false;

	if (tracking_prop_ref(pref))
	{
		result = true;
		if (cprop->actor_index != NONE)
		{
			actor_datum *other_actor = actor_get(cprop->actor_index);
			if (other_actor->meta.type == _actor_mounted_weapon)
			{
				result = false;
			}
			else if (other_actor->input.passenger && !other_actor->input.gunner)
			{
				result = false;
			}
		}
	}
	else
	{
		result = cprop->player && !cprop->enemy;
	}

	return result;
}

bool prop_types_compatible(short type0, short type1)
{
	return true;
}

void tracking_datum_iterator_new(tracking_datum_iterator *iterator)
{
	iterator->iterator.begin(tracking_data);
}

tracking_datum *tracking_datum_iterator_next(tracking_datum_iterator *iterator)
{
	tracking_datum *track = NULL;
	if (iterator->iterator.next())
	{
		track = iterator->iterator.get_datum();
	}
	iterator->index = iterator->iterator.get_index();
	return track;
}

short actor_flush_prop_tracks(long actor_index)
{
	short deleted_count = 0;
	actor_prop_ref_iterator iterator;
	prop_ref_datum *pref;

	actor_prop_ref_iterator_new(&iterator, actor_index);
	while ((pref = actor_prop_ref_iterator_next(&iterator)) != NULL)
	{
		if (pref->tracking_index != NONE)
		{
			prop_unacknowledge(actor_index, iterator.index);

			match_assert(THIS_FILE, 1466, !tracking_prop_ref(pref));

			deleted_count++;
		}
	}

	return deleted_count;
}

bool tracking_data_cleanup(void)
{
	short deleted_count = 0;
	if (ai_globals->last_prop_track_cleanup_time < game_time_get())
	{
		long time = game_time_get();
		actor_datum *actor;
		actor_iterator iterator;

		actor_iterator_new(&iterator, false);
		while ((actor = actor_iterator_next(&iterator)) != NULL)
		{
			if (!actor->meta.active
				&& actor->meta.structure_bsp_index != global_structure_bsp_index_get()
				&& time - actor->meta.last_active_time > game_seconds_to_ticks_round(k_you_snooze_you_lose_your_tracking_datums_timeout))
			{
				deleted_count += actor_flush_prop_tracks(iterator.index);
			}
		}

		if (deleted_count < 5)
		{
			actor_iterator_new(&iterator, false);
			while ((actor = actor_iterator_next(&iterator)) != NULL)
			{
				if (!actor->meta.active
					&& (actor->meta.structure_bsp_index != global_structure_bsp_index_get()
						|| time - actor->meta.last_active_time > game_seconds_to_ticks_round(k_you_snooze_you_lose_your_tracking_datums_timeout)))
				{
					deleted_count += actor_flush_prop_tracks(iterator.index);
				}
			}
		}

		if (deleted_count < 5)
		{
			actor_iterator_new(&iterator, false);
			while ((actor = actor_iterator_next(&iterator)) != NULL)
			{
				if (!actor->meta.active)
				{
					deleted_count += actor_flush_prop_tracks(iterator.index);
				}
			}
		}

		if (AI_DEBUG_ENABLED(naimad_spew))
		{
			error(_error_silent, "AI TRACKING: Freed %i tracking datums", deleted_count);
		}
	}

	return deleted_count > 0;
}
