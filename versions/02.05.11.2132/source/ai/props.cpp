/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_perception.h"
#include "ai/actor_stimulus.h"
#include "ai/actor_types.h"
#include "ai/actors.h"
#include "ai/ai_debug.h"
#include "ai/clump.h"
#include "ai/props.h"
#include "ai/sector.h"
#include "ai/squads.h"
#include "cseries/profile.h"
#include "game/game.h"
#include "game/game_time.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/biped_definitions.h"
#include "units/bipeds.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\props.cpp"

enum
{
	MAXIMUM_NUMBER_OF_PROPS = 256,
	MAXIMUM_NUMBER_OF_PROP_REFS = 1024,
	MAXIMUM_NUMBER_OF_TRACKED_PROPS = 100,
	ORPHAN_PROP_LIFESPAN_SECONDS = 30
};

/* ---------- globals */

s_data_array *prop_data;
s_data_array *prop_ref_data;
s_data_array *tracking_data;

prop_type global_prop_types[k_prop_type_count] =
{
	{ _prop_type_unused, 0, NONE, NONE, NONE, NULL },
	{ _prop_type_enemy, 5, _prop_acknowledge_never, _prop_update_never, _prop_track_always, NULL },
	{ _prop_type_friend, 2, _prop_acknowledge_once, _prop_update_on_observation, _prop_track_never, NULL },
	{ _prop_type_danger_zone, 5, _prop_acknowledge_once, _prop_update_always, _prop_track_never, NULL },
	{ _prop_type_vehicle, 1, _prop_acknowledge_once, _prop_update_always, _prop_track_never, NULL },
	{ _prop_type_unknown5, 1, _prop_acknowledge_always, _prop_update_on_observation, _prop_track_never, NULL },
	{ _prop_type_neutral_body, 1, _prop_acknowledge_once, _prop_update_always, _prop_track_never, NULL },
	{ _prop_type_enemy_body, 1, _prop_acknowledge_once, _prop_update_always, _prop_track_never, NULL },
	{ _prop_type_friend_body, 1, _prop_acknowledge_once, _prop_update_always, _prop_track_never, NULL },
	{ _prop_type_interesting_object, 1, _prop_acknowledge_once, _prop_update_always, _prop_track_never, NULL }
};

/* ---------- code */

void props_initialize(void)
{
	prop_data = game_state_data_new("prop", MAXIMUM_NUMBER_OF_PROPS, sizeof(prop_datum));
	prop_ref_data = game_state_data_new("prop_ref", MAXIMUM_NUMBER_OF_PROP_REFS, sizeof(prop_ref_datum));
	tracking_data = game_state_data_new("tracking", MAXIMUM_NUMBER_OF_TRACKED_PROPS, sizeof(tracking_datum));

	match_assert(THIS_FILE, 86, prop_data);
	match_assert(THIS_FILE, 87, prop_ref_data);
	match_assert(THIS_FILE, 88, tracking_data);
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

bool prop_acknowledge(long actor_index, long prop_index, short importance, bool *orphan_reference)
{
	prop_ref_datum *pref = PROP_REF_GET(prop_index);

	match_assert(THIS_FILE, 154, pref->status == _prop_status_unacknowledged);
	match_assert(THIS_FILE, 155, pref->actor_index == actor_index);

	bool first_acknowledgement = false;
	prop_datum *cprop = PROP_GET(pref->prop_index);

	pref->type = cprop->type;
	pref->salience = MAX(importance, MAX(cprop->importance, pref->salience));
	pref->status = _prop_status_acknowledged;
	prop_state_get(pref)->needs_update = true;

	if (orphan_reference != NULL)
	{
		*orphan_reference = false;
	}

	actor_stimulus_prop_acknowledged(actor_index, prop_index, first_acknowledgement, false);

	if (track_prop_ref(pref))
	{
		match_assert(THIS_FILE, 174, !tracking_prop_ref(pref));

		long tracking_index = prop_new_tracking_datum(actor_index, prop_index, pref->salience);
		if (tracking_index != NONE)
		{
			actor_position_data sense_position;
			actor_position_data prop_position_data;

			actor_perception_find_target_data(pref->object_index, &prop_position_data);
			actor_perception_find_sense_position(actor_index, &prop_position_data.body_position, &sense_position);
			actor_prop_state_refresh(actor_index, prop_index, &sense_position, NULL, false);
		}
	}

	if (cprop->status <= _prop_status_unacknowledged && global_prop_types[cprop->type].acknowledgement_policy == _prop_acknowledge_once)
	{
		prop_state *state = prop_state_get(pref);

		if (state == &cprop->state)
		{
			state = NULL;
		}

		clump_prop_acknowledge(cprop, state);
	}

	return true;
}

long track_prop_ref(long actor_index, long prop_index, short importance)
{
	long result = NONE;
	prop_ref_datum *pref = PROP_REF_GET(prop_index);

	match_assert(THIS_FILE, 209, !tracking_prop_ref(pref));

	if (pref->status < _prop_status_acknowledged)
	{
		prop_acknowledge(actor_index, prop_index, importance, NULL);
		result = pref->tracking_index;
	}
	else
	{
		result = prop_new_tracking_datum(actor_index, prop_index, importance);
	}

	return result;
}

long prop_new_tracking_datum(long actor_index, long prop_index, short importance)
{
	actor_datum *actor = actor_get(actor_index);
	short lowest_importance;
	short slot;
	prop_ref_datum *pdatum;
	long result;
	long chosen_update_time;

	result = NONE;
	pdatum = PROP_REF_GET(prop_index);

	match_assert(THIS_FILE, 231, track_prop_ref(pdatum));

	slot = NONE;
	chosen_update_time = NONE;
	lowest_importance = NONE;

	for (short i = 0; i < MAXIMUM_TRACKED_PROPS_PER_ACTOR; i++)
	{
		long index = actor->meta.tracks[i];

		if (index != NONE)
		{
			prop_ref_datum *pref = PROP_REF_TRY_AND_GET(index);

			if (pref != NULL)
			{
				if (pref->salience < importance &&
					(slot == NONE ||
					pref->salience < lowest_importance ||
					(pref->salience == lowest_importance && prop_state_get(pref)->last_update_time < chosen_update_time)))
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

			prop_unacknowledge(pref->actor_index, index);
		}

		result = datum_new(tracking_data);

		if (result != NONE)
		{
			prop_ref_datum *pref = PROP_REF_GET(prop_index);

			pref->tracking_index = result;
			actor->meta.tracks[slot] = prop_index;

			tracking_datum *tracking = TRACKING_GET(result);

			tracking->view.awareness_of_me = 0.0f;
			tracking->view.damage_inflicted_on_me = 0.0f;
			tracking->view.damage_inflicted_by_me = 0.0f;
			tracking->view.scariness = 0.0f;
			tracking->view.last_new_position_valid = false;
			tracking->view.definitely_located = false;
			tracking->view.tried_to_uncover = false;
			tracking->view.tried_to_search = false;
			tracking->view.abandoned_search = false;
		}
	}

	return result;
}

void prop_remove_tracking(long prop_index)
{
	prop_ref_datum *pref = PROP_REF_GET(prop_index);

	match_assert(THIS_FILE, 313, pref->tracking_index != NONE);

	datum_delete(tracking_data, pref->tracking_index);
	pref->tracking_index = NONE;
	actor_switch_props(pref->actor_index, prop_index, NONE);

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
		prop_remove_tracking(prop_index);
	}

	pref->status = _prop_status_unacknowledged;
}

void prop_setup_orphan(long actor_index, long orphan_prop_index, long acknowledged_prop_index)
{
	prop_ref_datum *orphan_prop = PROP_REF_GET(orphan_prop_index);

	match_assert(THIS_FILE, 359, orphan_prop->actor_index == actor_index);
	match_assert(THIS_FILE, 360, tracking_prop_ref(orphan_prop));

	bool was_orphan_before = orphan_prop->status >= _prop_status_orphan;

	if (acknowledged_prop_index != NONE)
	{
		prop_ref_datum *acknowledged_prop = PROP_REF_GET(acknowledged_prop_index);
		prop_state *orphan_state = prop_state_get(orphan_prop);
		prop_state *acknowledged_state = prop_state_get(acknowledged_prop);

		if (orphan_state != acknowledged_state && acknowledged_state->last_update_time > orphan_state->last_update_time)
		{
			csmemcpy(orphan_state, acknowledged_state, sizeof(prop_state));
		}
	}

	orphan_prop->status = _prop_status_orphan;

	prop_state *state = prop_state_get(orphan_prop);
	prop_view *view = prop_view_get(orphan_prop);

	if (!was_orphan_before)
	{
		view->orphan_lifespan_ticks = ORPHAN_PROP_LIFESPAN_SECONDS * TICKS_PER_SECOND;
		view->orphan_inspection_ticks = 0;
		view->definitely_located = false;
		view->tried_to_uncover = false;
		view->tried_to_search = false;
		view->abandoned_search = false;
		view->last_new_position_valid = false;
	}

	view->orphan_inspected = false;

	real_point3d origin;
	object_get_origin(orphan_prop->object_index, &origin);
	vector_from_points3d(&origin, &state->body_position, &view->orphan_hint_vector);
	state->velocity = *global_zero_vector3d;
	view->quantized_speed = _prop_speed_stopped;
}

void prop_orphan(long actor_index, long orphan_prop_index)
{
	prop_ref_datum *pref = PROP_REF_GET(orphan_prop_index);

	match_assert(THIS_FILE, 423, tracking_prop_ref(pref));

	prop_setup_orphan(actor_index, orphan_prop_index, NONE);
}

void prop_orphan_from_friend(long actor_index, long unacknowledged_prop_index, long friend_acknowledged_prop_index)
{
	prop_ref_datum *pref = PROP_REF_GET(unacknowledged_prop_index);
	prop_ref_datum *friend_pref = PROP_REF_GET(friend_acknowledged_prop_index);

	match_assert(THIS_FILE, 437, tracking_prop_ref(pref));
	match_assert(THIS_FILE, 438, prop_acknowledged(friend_pref));

	prop_setup_orphan(actor_index, unacknowledged_prop_index, friend_acknowledged_prop_index);
}

short prop_get_visibility(long actor_index, long pref_index, bool player, short line_of_sight, actor_position_data *sense_position, actor_position_data *target_data)
{
	short visibility = _actor_perception_none;
	actor_datum *actor = actor_get(actor_index);
	squad_datum *squad = DATUM_GET(squad_data, actor->meta.squad_index, squad_datum);
	prop_ref_datum *pref = PROP_REF_GET(pref_index);
	unit_datum *prop_unit = unit_try_and_get(pref->object_index);
	bool enemy = pref->type == _prop_type_enemy;
	bool flashlight_on = false;
	short lighting = _prop_lighting_bright;

	if (prop_unit != NULL)
	{
		flashlight_on = TEST_FLAG(prop_unit->unit.flags, _unit_integrated_light_on_bit);

		if (flashlight_on)
		{
			lighting = _prop_lighting_bright;
		}
	}

	bool invisible = (squad != NULL && squad->blind) || actor->state.mode == _actor_mode_asleep;

	if (AI_BEHAVIOR(blind) || (AI_BEHAVIOR(invisible_player) && player))
	{
		invisible = true;
	}

	if (prop_unit != NULL && prop_unit->unit.active_camouflage > 0.5f)
	{
		if (enemy)
		{
			invisible = true;
		}
		else
		{
			invisible = player && pref->distance > 4.0f;
		}
	}

	if (invisible)
	{
		visibility = _actor_perception_none;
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
		else if (!enemy)
		{
			use_frustum = false;
		}
		else if (pref->status >= _prop_status_acknowledged && pref->status <= _prop_status_becoming_orphaned)
		{
			use_frustum = false;
		}

		visibility = actor_visibility_at_point(
			actor_index,
			sense_position,
			&target_data->head_position,
			lighting,
			line_of_sight,
			use_frustum,
			player,
			actor_get_perception_knowledge(actor_index, NONE));
	}

	return visibility;
}

short prop_get_audibility(long actor_index, long object_index, short stimulus, actor_position_data *sense_position, real_point3d *body_position, location *body_location, short line_of_sight)
{
	actor_datum *actor = actor_get(actor_index);
	squad_datum *squad = DATUM_GET(squad_data, actor->meta.squad_index, squad_datum);
	short audibility = _actor_perception_none;

	if (AI_BEHAVIOR(deaf) || (squad != NULL && squad->deaf))
	{
		audibility = _actor_perception_none;
	}
	else if (stimulus == _prop_stimulus_shooting || stimulus == 2)
	{
		audibility = _actor_perception_unmistakable;
	}
	else
	{
		long sound_unit_index = object_index;
		unit_datum *unit = unit_try_and_get(object_index);

		if (unit != NULL && unit->object.parent_object_index != NONE)
		{
			object_datum *parent_object = object_get(unit->object.parent_object_index);

			if (parent_object->object.type == _object_type_vehicle)
			{
				sound_unit_index = unit->object.parent_object_index;
			}
		}

		unit_datum *sound_unit = unit_try_and_get(sound_unit_index);

		if (sound_unit != NULL)
		{
			unit_definition *sound_unit_definition = unit_definition_get(sound_unit->definition_index);

			audibility = actor_audibility_at_point(
				actor_index,
				sense_position,
				body_position,
				body_location,
				sound_unit_definition->unit.constant_sound,
				1.0f,
				line_of_sight);
		}
	}

	return audibility;
}

short prop_get_ineffability(long actor_index, long pref_index)
{
	short ineffability = _actor_perception_none;
	prop_ref_datum *pref = PROP_REF_GET(pref_index);

	if (pref->stimulus == _prop_stimulus_bump || pref->stimulus == _prop_stimulus_magic_sight)
	{
		ineffability = _actor_perception_unmistakable;
	}

	return ineffability;
}

bool prop_state_refresh(prop_state *state, long object_index, short stimulus, actor_position_data *target_data)
{
	static profile_section profile_section_ai_prop_state_refresh = { "ai_prop_state_refresh", NONE, true };

	unit_datum *prop_unit;
	object_datum *prop_object;
	actor_datum *actor;
	long current_time;
	bool refresh_prop = true;

	profile_enter(profile_section_ai_prop_state_refresh);

	prop_unit = unit_try_and_get(object_index);
	prop_object = object_get(object_index);
	actor = NULL;

	if (prop_unit != NULL && prop_unit->unit.actor_index != NONE)
	{
		actor = actor_get(prop_unit->unit.actor_index);
	}

	current_time = game_time_get();

	if (state->last_update_time == current_time)
	{
		refresh_prop = false;
	}
	else
	{
		actor_position_data prop_position_data;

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
			state->velocity = prop_unit->object.translational_velocity;
			state->body_location = object_get(object_get_ultimate_parent(object_index))->object.location;
		}

		unit_get_center_of_mass(object_index, &state->center_of_mass);
		state->underwater = scenario_location_underwater(&state->body_location, &state->center_of_mass, NULL);
		state->vehicle_index = NONE;
		state->vehicle_gunner = false;
		state->dangerous_vehicle_driver = false;
		state->parent_object_index = NONE;
		state->shooting = stimulus == _prop_stimulus_shooting;

		if (prop_unit != NULL && prop_unit->object.parent_object_index != NONE)
		{
			object_datum *parent_object = object_get(prop_unit->object.parent_object_index);

			if (parent_object->object.type == _object_type_vehicle)
			{
				vehicle_datum *parent_unit = (vehicle_datum *)parent_object;

				state->vehicle_index = prop_unit->object.parent_object_index;
				state->vehicle_gunner = parent_unit->unit.gunner_object_index == object_index
					|| prop_unit->object.type == _actor_mounted_weapon; /* an original bug: this is no object type */
				state->dangerous_vehicle_driver = parent_unit->unit.driver_object_index == object_index
					&& vehicle_causes_collision_damage(state->vehicle_index);
			}
			else if (TEST_FLAG(_object_mask_unit, parent_object->object.type))
			{
				state->parent_object_index = prop_unit->object.parent_object_index;
			}
		}

		if (actor != NULL)
		{
			actor_find_pathfinding_location(prop_unit->unit.actor_index);
			state->pathfinding_surface_index = actor->input.pathfinding_surface_index;
			state->pathfinding_sector_index = actor->input.pathfinding_sector_index;
		}
		else
		{
			state->pathfinding_surface_index = NONE;
			state->pathfinding_sector_index = NONE;

			if (state->vehicle_index != NONE)
			{
				state->pathfinding_surface_index = vehicle_find_pathfinding_surface_index(state->vehicle_index, &state->pathfinding_point);
				state->pathfinding_sector_index = collision_surface_get_sector(state->pathfinding_surface_index, NONE, NONE, &state->pathfinding_point);
			}
			else if (prop_object->object.type == _object_type_biped)
			{
				biped_find_pathfinding_location(object_index, &state->pathfinding_surface_index, &state->pathfinding_sector_index, &state->pathfinding_point);
			}
		}

		state->attached_unit_count = 0;

		for (long child_object_index = prop_object->object.first_child_object_index; child_object_index != NONE; )
		{
			object_datum *child_object = object_get(child_object_index);

			if (TEST_FLAG(_object_mask_unit, child_object->object.type))
			{
				state->attached_unit_count = state->attached_unit_count + 1;
			}

			child_object_index = child_object->object.next_object_index;
		}

		if (prop_unit != NULL && prop_unit->object.type == _object_type_biped)
		{
			biped_definition *biped_definition = biped_definition_get(prop_unit->definition_index);

			state->flying = TEST_FLAG(biped_definition->biped.flags, _biped_flying_bit);
		}
		else
		{
			state->flying = false;
		}

		if (prop_unit != NULL)
		{
			bool swarm;
			long prop_actor_index;
			bool in_combat;
			bool fighting;
			bool dead = TEST_FLAG(prop_unit->object.damage_flags, _object_dead_bit);
			bool noncombat;

			state->just_died = dead && !state->dead;
			state->dead = dead;

			if (prop_unit->unit.swarm_actor_index != NONE)
			{
				prop_actor_index = prop_unit->unit.swarm_actor_index;
				swarm = true;
			}
			else
			{
				prop_actor_index = prop_unit->unit.actor_index;
				swarm = false;
			}

			if (prop_actor_index != prop_unit->unit.actor_index)
			{
			}

			if (prop_actor_index == NONE)
			{
				noncombat = false;
				in_combat = false;
				fighting = !state->dead;
			}
			else
			{
				noncombat = actor_is_noncombat(prop_unit->unit.actor_index);
				in_combat = actor_in_combat(prop_unit->unit.actor_index);
				fighting = actor_is_fighting(prop_unit->unit.actor_index);
			}

			state->noncombat = noncombat;
			state->in_combat = in_combat;
			state->fighting = fighting;
		}

		state->last_update_time = current_time;
	}

	profile_exit(profile_section_ai_prop_state_refresh);

	return refresh_prop;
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

			match_assert(THIS_FILE, 836, view);

			view->abandoned_search = true;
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

void prop_find_pathfinding_location(long pref_index)
{
	prop_ref_datum *pref = PROP_REF_GET(pref_index);

	if (pref->status >= _prop_status_acknowledged && pref->status <= _prop_status_becoming_orphaned)
	{
		prop_state *state = prop_state_get(pref);
		unit_datum *prop_unit = unit_try_and_get(pref->object_index);
		actor_datum *actor = NULL;

		if (prop_unit != NULL && prop_unit->unit.actor_index != NONE)
		{
			actor = actor_get(prop_unit->unit.actor_index);
		}

		if (actor != NULL)
		{
			actor_find_pathfinding_location(prop_unit->unit.actor_index);
			state->pathfinding_surface_index = actor->input.pathfinding_surface_index;
			state->pathfinding_sector_index = actor->input.pathfinding_sector_index;
			state->pathfinding_point = actor->input.pathfinding_point;
		}
		else
		{
			state->pathfinding_surface_index = NONE;
			state->pathfinding_sector_index = NONE;

			if (state->vehicle_index != NONE)
			{
				state->pathfinding_surface_index = vehicle_find_pathfinding_surface_index(state->vehicle_index, &state->pathfinding_point);
				state->pathfinding_sector_index = collision_surface_get_sector(state->pathfinding_surface_index, NONE, NONE, &state->pathfinding_point);
			}
			else
			{
				biped_datum *biped = biped_try_and_get(pref->object_index);

				if (biped != NULL)
				{
					biped_find_pathfinding_location(pref->object_index, &state->pathfinding_surface_index, &state->pathfinding_sector_index, &state->pathfinding_point);
				}
			}
		}
	}
}

bool prop_ref_in_use(long actor_index, long pref_index)
{
	actor_datum *actor = actor_get(actor_index);

	return actor->target.target_prop_index == pref_index ||
		actor->meta.interesting_orphan_index == pref_index ||
		actor->emotions.unopposable_retreat_prop_index == pref_index ||
		(actor->control.idle_major_active && actor->control.idle_major_direction.type == _direction_specification_prop && actor->control.idle_major_direction.prop_index == pref_index) ||
		(actor->control.idle_minor_active && actor->control.idle_minor_direction.type == _direction_specification_prop && actor->control.idle_minor_direction.prop_index == pref_index);
}

bool prop_track_status(prop_ref_datum *pref)
{
	prop_type *type = &global_prop_types[pref->type];
	prop_datum *prop = PROP_GET(pref->prop_index);

	if ((type->acknowledgement_policy == _prop_acknowledge_once && prop->status != _prop_status_acknowledged) ||
		(type->acknowledgement_policy == _prop_acknowledge_never && pref->status != _prop_status_acknowledged) ||
		type->track_policy >= _prop_track_always)
	{
		return true;
	}

	return false;
}

bool prop_represent_individually(prop_datum *prop)
{
	prop_type *type = &global_prop_types[prop->type];

	if (prop->status == _prop_status_acknowledged && type->update_policy == _prop_update_always)
	{
		return false;
	}

	return true;
}

prop_state *prop_state_get(long prop_ref_index)
{
	prop_ref_datum *pref = PROP_REF_GET(prop_ref_index);

	return prop_state_get(pref);
}

prop_state *prop_state_get(prop_ref_datum *pref)
{
	prop_state *result = NULL;

	if (global_prop_types[pref->type].update_policy == _prop_update_on_observation)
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

	match_assert(THIS_FILE, 1006, result != NULL);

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

long prop_ref_get_active_by_unit_index(long actor_index, long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	long unit_actor_index = unit->unit.swarm_actor_index != NONE ? unit->unit.swarm_actor_index : unit->unit.actor_index;
	long pref_index = NONE;
	actor_prop_ref_iterator iterator;
	prop_ref_datum *pref;

	actor_prop_ref_iterator_new(&iterator, actor_index);
	while ((pref = actor_prop_ref_iterator_next(&iterator)) != NULL)
	{
		prop_datum *cprop = PROP_GET(pref->prop_index);

		if (pref->status >= _prop_status_acknowledged &&
			(pref->object_index == unit_index || (cprop->swarm && cprop->actor_index != NONE && cprop->actor_index == unit_actor_index)))
		{
			pref_index = iterator.index;
			break;
		}
	}

	return pref_index;
}

long prop_ref_get_base_by_unit_index(long actor_index, long unit_index, bool acquire, bool refresh_upon_acquisition)
{
	long pref_index = NONE;

	if (unit_index != NONE)
	{
		actor_datum *actor = actor_get(actor_index);
		unit_datum *unit = unit_try_and_get(unit_index);
		long unit_actor_index = NONE;

		if (unit != NULL)
		{
			unit_actor_index = unit->unit.swarm_actor_index != NONE ? unit->unit.swarm_actor_index : unit->unit.actor_index;
		}

		if (unit_actor_index != actor_index)
		{
			actor_prop_ref_iterator iterator;
			prop_ref_datum *pref;

			actor_prop_ref_iterator_new(&iterator, actor_index);
			while ((pref = actor_prop_ref_iterator_next(&iterator)) != NULL)
			{
				prop_datum *cprop = PROP_GET(pref->prop_index);

				if (pref->object_index == unit_index || (cprop->swarm && cprop->actor_index != NONE && cprop->actor_index == unit_actor_index))
				{
					pref_index = iterator.index;
					break;
				}
			}

			if (pref_index == NONE && acquire && actor->meta.active && actor->meta.clump_index != NONE)
			{
				clump_datum *clump = clump_get(actor->meta.clump_index);

				if (clump_consider_object(unit_index, clump, NONE, NULL) > 0)
				{
					pref_index = clump_create_new_prop_ref(actor_index, unit_index, _clump_importance_extreme);

					if (pref_index != NONE)
					{
						prop_ref_datum *new_pref = PROP_REF_GET(pref_index);

						if (refresh_upon_acquisition)
						{
							actor_position_data sense_position;
							actor_position_data target_data;

							actor_perception_find_sense_position(actor_index, &prop_state_get(new_pref)->body_position, &sense_position);
							actor_perception_find_target_data(new_pref->object_index, &target_data);
							prop_status_refresh(actor_index, pref_index, &sense_position, &target_data);

							if (new_pref->perception >= _actor_perception_full)
							{
								prop_acknowledge(actor_index, pref_index, _clump_importance_ignore, NULL);
							}

							actor_prop_state_refresh(actor_index, pref_index, &sense_position, &target_data, false);
						}
					}
				}
			}
		}
	}

	return pref_index;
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

bool prop_types_compatible(short type0, short type1)
{
	if (type0 == type1)
	{
		return true;
	}

	if (type1 < type0)
	{
		short temp = type1;

		type1 = type0;
		type0 = temp;
	}

	return (type0 == _prop_type_enemy && type1 == _prop_type_enemy_body) ||
		(type0 == _prop_type_friend && type1 == _prop_type_friend_body) ||
		(type0 == _prop_type_enemy && type1 == _prop_type_friend) ||
		(type0 == _prop_type_friend && type1 == _prop_type_enemy_body);
}
