/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actions.h"
#include "ai/actor_combat.h"
#include "ai/actor_firing_position.h"
#include "ai/actor_looking.h"
#include "ai/actor_perception.h"
#include "ai/actor_stimulus.h"
#include "ai/actor_types.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_debug.h"
#include "ai/ai_orders.h"
#include "ai/behavior.h"
#include "ai/character_definitions.h"
#include "ai/cl_engine.h"
#include "ai/clump.h"
#include "ai/props.h"
#include "ai/squads.h"
#include "ai/styles.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "game/game_allegiance.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "items/projectiles.h"
#include "items/projectile_definitions.h"
#include "items/weapon_definitions.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/string_ids.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"
#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\actor_perception.cpp"

enum
{
	k_max_trackable_props = 50
};

enum
{
	_actor_knowledge_none = 0,
	_actor_knowledge_combat,
	_actor_knowledge_alert,
	_actor_knowledge_definite,
	NUMBER_OF_ACTOR_KNOWLEDGE_TYPES
};

enum
{
	_actor_acknowledgement_never = 0,
	_actor_acknowledgement_non_combat,
	_actor_acknowledgement_guard,
	_actor_acknowledgement_combat,
	_actor_acknowledgement_instant,
	NUMBER_OF_ACTOR_ACKNOWLEDGEMENT_SPEEDS
};

/* ---------- macros */

#define squad_get(index) (DATUM_GET(squad_data, index, squad_datum))
#define prop_unacknowledged(pref) ((pref)->status <= _prop_status_unacknowledged)
#define prop_orphaned(pref) ((pref)->status >= _prop_status_orphan)
#define pref_dead(pref) (prop_state_get(pref)->dead)

/* ---------- types */

struct trackable_prop
{
	long pref_index;
	short salience;
};

/* ---------- prototypes */

static long actor_perception_unit_from_swarm(long actor_index, actor_position_data *sense_position, long swarm_actor_index, long existing_unit_index, bool mark_units);
static void actor_perception_assess_projectile_danger(long actor_index, long pref_index);
static bool actor_perception_assess_vehicle_danger(long actor_index, long pref_index);
static bool actor_perception_assess_suicide_danger(long actor_index, long pref_index);
static void actor_perception_refresh_danger_zone(long actor_index);
static void actor_emotion_unopposable_retreat(long actor_index);
static int __cdecl perception_qsort_compare_tracks(void const *p1, void const *p2);

/* ---------- globals */

static short const global_combat_status_table[NUMBER_OF_PROP_CLASSES] =
{
	_actor_combat_status_idle,
	_actor_combat_status_idle,
	_actor_combat_status_idle,
	_actor_combat_status_alert,
	_actor_combat_status_alert,
	_actor_combat_status_uninspected,
	_actor_combat_status_certain,
	_actor_combat_status_visible,
	_actor_combat_status_clear_los,
	_actor_combat_status_clear_los,
	_actor_combat_status_dangerous,
	_actor_combat_status_dangerous,
	_actor_combat_status_dangerous,
	_actor_combat_status_dangerous
};

static short const global_acknowledgement_speeds[NUMBER_OF_ACTOR_KNOWLEDGE_TYPES][NUMBER_OF_ACTOR_PERCEPTION_TYPES] =
{
	{ _actor_acknowledgement_never, _actor_acknowledgement_never, _actor_acknowledgement_non_combat, _actor_acknowledgement_combat },
	{ _actor_acknowledgement_never, _actor_acknowledgement_non_combat, _actor_acknowledgement_guard, _actor_acknowledgement_combat },
	{ _actor_acknowledgement_never, _actor_acknowledgement_guard, _actor_acknowledgement_combat, _actor_acknowledgement_instant },
	{ _actor_acknowledgement_never, _actor_acknowledgement_combat, _actor_acknowledgement_instant, _actor_acknowledgement_instant }
};

#ifdef _XBOX
static bool verify_clump_prop_enemies;
#else
static bool const verify_clump_prop_enemies = false;
#endif

/* ---------- code */

void actor_perception_update(long actor_index)
{
	static profile_section profile_section_ai_general_perception_update = { "ai_general_perception_update", NONE, true };

	profile_enter(profile_section_ai_general_perception_update);

	actor_prop_ref_iterator iterator;
	prop_ref_datum *pref;
	actor_datum *actor = actor_get(actor_index);
	long interesting_orphan_index = NONE;
	real interesting_orphan_distance = REAL_MAX;
	short highest_prop_timer;
	bool updated_one;

	if (!actor->meta.dormant)
	{
		if (actor->meta.timeslice)
		{
			actor_acknowledged_props_update(actor_index);
		}
		actor_perception_refresh_danger_zone(actor_index);
	}

	highest_prop_timer = 1;
	updated_one = false;
	actor_prop_ref_iterator_new(&iterator, actor_index);
	while ((pref = actor_prop_ref_iterator_next(&iterator)) != NULL)
	{
		actor_position_data prop_position_data;
		actor_position_data sense_position;
		bool refresh_position = false;
		bool refresh_status = false;

		match_assert(THIS_FILE, 189, pref->actor_index == actor_index);

		update_prop_timers(pref);

		if (actor->meta.dormant)
		{
			pref->salience = 0;
			pref->refresh_weight = 0;
		}
		else
		{
			prop_datum *cprop = prop_get(pref->prop_index);
			short new_state;
			bool just_became_acknowledged;
			bool became_acknowledged_from_orphan;
			short prev_status;
			prop_view *view;

			if (!updated_one && pref->refresh_weight >= actor->meta.highest_prop_timer)
			{
				refresh_position = true;
				refresh_status = true;
				pref->refresh_weight = 0;
				updated_one = true;
				if (ai_debug.debug_prop_refresh && ai_debug.selected_actor_index == actor_index)
				{
					ai_debug.refreshed_prop_index = iterator.index;
				}
			}
			else
			{
				pref->refresh_weight += global_prop_types[pref->type].refresh_weight;
				if (iterator.index == actor->target.target_prop_index)
				{
					pref->refresh_weight += 25;
				}
			}

			if (pref->refresh_weight > highest_prop_timer)
			{
				highest_prop_timer = pref->refresh_weight;
			}

			if (iterator.index == actor->target.target_prop_index)
			{
				pref->salience = 3;
				refresh_position = true;
			}

			if (refresh_position)
			{
				actor_perception_find_target_data(pref->object_index, &prop_position_data);
				actor_perception_find_sense_position(actor_index, &prop_position_data.body_position, &sense_position);
				if (refresh_status && prop_track_status(pref))
				{
					prop_status_refresh(actor_index, iterator.index, &sense_position, &prop_position_data);
				}
			}

			new_state = NONE;
			just_became_acknowledged = false;
			became_acknowledged_from_orphan = false;
			prev_status = pref->status;

			switch (pref->status)
			{
			case _prop_status_unacknowledged:
				match_assert(THIS_FILE, 293, !tracking_prop_ref(pref));

				if (pref->perception > _actor_perception_none)
				{
					real awareness_delta = get_awareness_delta(actor_index, iterator.index, pref->perception);

					pref->awareness += awareness_delta;
					if (pref->awareness >= 1.0f)
					{
						if (prop_acknowledge(actor_index, iterator.index, 0, NULL))
						{
							new_state = _prop_status_acknowledged;
						}
						else
						{
							pref->awareness = 1.0f;
						}
					}

					if (cprop->player && ai_debug.print_acknowledgement)
					{
						char aibuf[256];

						ai_debug_describe_actor(actor_index, actor->meta.unit_index, true, aibuf, sizeof(aibuf));
						error(_error_silent, "%s: start to become aware", aibuf);
					}
				}
				else
				{
					pref->awareness = 0.0f;
				}
				break;

			case _prop_status_becoming_acknowledged:
				{
					match_assert(THIS_FILE, 329, tracking_prop_ref(pref));

					actor_debug_info *actor_debug_info = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];

					if (pref->perception == _actor_perception_none)
					{
						pref->awareness = 0.0f;
						new_state = _prop_status_orphan;

						if (cprop->player)
						{
							actor_debug_info->acknowledgement_player_current_state = NONE;
							if (ai_debug.print_acknowledgement)
							{
								char aibuf[256];

								ai_debug_describe_actor(actor_index, actor->meta.unit_index, true, aibuf, sizeof(aibuf));
								error(_error_silent, "%s: stop becoming aware", aibuf);
							}
						}
					}
					else
					{
						real awareness_delta = get_awareness_delta(actor_index, iterator.index, pref->perception);

						pref->awareness += awareness_delta;
						if (pref->awareness >= 1.0f)
						{
							new_state = _prop_status_acknowledged;

							if (cprop->player)
							{
								actor_debug_info->acknowledgement_player_current_state = NONE;
								if (ai_debug.print_acknowledgement)
								{
									char aibuf[256];

									ai_debug_describe_actor(actor_index, actor->meta.unit_index, true, aibuf, sizeof(aibuf));
									error(_error_silent, "%s: become aware!", aibuf);
								}
							}
						}
					}
				}
				break;

			case _prop_status_becoming_orphaned:
				match_assert(THIS_FILE, 382, tracking_prop_ref(pref));

				if (pref->perception > _actor_perception_none)
				{
					new_state = _prop_status_acknowledged;
				}
				else
				{
					prop_view *view = prop_view_get(pref);
					real_point3d origin;

					object_get_origin(pref->object_index, &origin);
					if (view->ticks_until_orphan == 0 || distance_squared2d((real_point2d *)&origin, (real_point2d *)&prop_state_get(pref)->body_position) > 1.0f)
					{
						prop_orphan(actor_index, iterator.index);
						new_state = _prop_status_orphan;
					}
				}
				break;

			case _prop_status_acknowledged:
				if (pref->perception == _actor_perception_none)
				{
					if (tracking_prop_ref(pref))
					{
						new_state = _prop_status_becoming_orphaned;
					}
					else
					{
						prop_unacknowledge(actor_index, iterator.index);
						new_state = _prop_status_unacknowledged;
					}
				}
				break;

			case _prop_status_orphan:
				match_assert(THIS_FILE, 421, tracking_prop_ref(pref));

				prop_view *view = prop_view_get(iterator.index);

				if (!view->orphan_inspected)
				{
					bool visible = false;
					short inspection_ticks = actor->input.vehicle_gunner_bombardment ? 10 * TICKS_PER_SECOND : 45;

					if (view->orphan_visibility >= _actor_perception_full)
					{
						visible = true;
					}

					if (visible)
					{
						view->orphan_inspection_ticks += 1;
						if (view->orphan_inspection_ticks >= inspection_ticks)
						{
							view->orphan_inspected = true;
						}
					}
					else
					{
						view->orphan_inspection_ticks = 0;
					}
				}

				if (pref->perception > _actor_perception_none)
				{
					new_state = _prop_status_becoming_acknowledged;
				}
				else
				{
					short decay_rate;

					if (iterator.index == actor->emotions.unopposable_retreat_prop_index)
					{
						decay_rate = 0;
					}
					else if (iterator.index == actor->target.target_prop_index)
					{
						decay_rate = view->abandoned_search ? 1 : 0;
					}
					else if (iterator.index == actor->meta.interesting_orphan_index)
					{
						decay_rate = actor->state.combat_status >= _actor_combat_status_certain ? 6 : 1;
					}
					else
					{
						decay_rate = 10;
					}

					view->orphan_lifespan_ticks -= decay_rate;
					if (view->orphan_lifespan_ticks < 0)
					{
						actor_switch_props(actor_index, iterator.index, NONE);
						prop_unacknowledge(actor_index, iterator.index);
					}
				}
				break;
			}

			view = prop_view_get(pref);

			if (new_state != NONE)
			{
				switch (new_state)
				{
				case _prop_status_unacknowledged:
					break;

				case _prop_status_becoming_acknowledged:
					pref->awareness = 0.0f;
					break;

				case _prop_status_becoming_orphaned:
					view->ticks_until_orphan = view->visibility >= _actor_perception_full ? 2 * TICKS_PER_SECOND : 10;
					break;

				case _prop_status_acknowledged:
					break;

				case _prop_status_orphan:
					break;

				default:
					match_halt(THIS_FILE, 528);
					break;
				}

				pref->status = new_state;
				if (view)
				{
					view->unopposable_enemy = actor_compute_prop_unopposable(actor_index, iterator.index);
					view->target_weight = actor_compute_prop_target_weight(actor_index, iterator.index);
				}
			}

			if (refresh_position)
			{
				actor_prop_state_refresh(actor_index, iterator.index, &sense_position, &prop_position_data, false);
			}

			match_assert(THIS_FILE, 552, !(prop_unacknowledged(pref) && tracking_prop_ref(pref)));

			{
				prop_state *state = prop_state_get(iterator.index);

				if (state->needs_update && pref->status >= _prop_status_acknowledged)
				{
					stimuli_refresh(actor_index, iterator.index, just_became_acknowledged, became_acknowledged_from_orphan);
				}
				else if (pref->status >= _prop_status_orphan)
				{
					if (pref->distance < interesting_orphan_distance)
					{
						interesting_orphan_index = iterator.index;
						interesting_orphan_distance = pref->distance;
					}
				}
			}
		}
	}

	if (actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *target_pref = prop_ref_get(actor->target.target_prop_index);

		if (target_pref->status >= _prop_status_orphan)
		{
			interesting_orphan_index = NONE;
		}
	}

	if (target_get_prop_class(actor) >= _prop_class_certain_orphan)
	{
		actor->target.any_target_ever = true;
	}

	if (target_get_prop_class(actor) >= _prop_class_visible_enemy)
	{
		actor->target.since_any_target_visible_timer = 0;
	}
	else if (actor->external_orders.stand_down)
	{
		actor->target.since_any_target_visible_timer = NONE;
	}
	else if (actor->target.since_any_target_visible_timer != NONE)
	{
		actor->target.since_any_target_visible_timer++;
	}

	actor->meta.highest_prop_timer = highest_prop_timer;
	actor->meta.interesting_orphan_index = interesting_orphan_index;

	profile_exit(profile_section_ai_general_perception_update);
}

short prop_update_salience(prop_ref_datum *pref)
{
	prop_datum *prop = PROP_GET(pref->prop_index);
	pref->salience = prop->importance;
	return pref->salience;
}

void actor_acknowledged_props_update(long actor_index)
{
	static profile_section profile_section_ai_prop_acknowledged_props_update = { "ai_prop_acknowledged_props_update", NONE, true };

	profile_enter(profile_section_ai_prop_acknowledged_props_update);

	actor_prop_ref_iterator iterator;
	actor_datum *actor = actor_get(actor_index);
	short trackable_prop_count;
	trackable_prop potential_tracks[k_max_trackable_props];
	short pref_count;
	short possible_track_index;
	prop_ref_datum *pref;

	actor_prop_ref_iterator_new(&iterator, actor_index);
	object_marker_begin();
	trackable_prop_count = 0;
	for (short i = 0; i < MAXIMUM_TRACKED_PROPS_PER_ACTOR; i++)
	{
		long pref_index = actor->meta.tracks[i];

		if (pref_index != NONE)
		{
			pref = PROP_REF_TRY_AND_GET(pref_index);
			if (pref && tracking_prop_ref(pref))
			{
				match_assert(THIS_FILE, 683, prop_acknowledged(pref));

				object_mark_function(pref->object_index);

				short salience = prop_update_salience(pref);

				if (salience <= 0 || !track_prop_ref(pref))
				{
					prop_remove_tracking(pref_index);
					actor->meta.tracks[i] = NONE;
				}
				else
				{
					potential_tracks[trackable_prop_count].pref_index = pref_index;
					potential_tracks[trackable_prop_count].salience = salience;
					trackable_prop_count++;
				}
			}
			else
			{
				actor->meta.tracks[i] = NONE;
			}
		}
	}

	while ((pref = actor_prop_ref_iterator_next(&iterator)) != NULL)
	{
		if (pref->status >= _prop_status_acknowledged && object_mark_function(pref->object_index))
		{
			short salience = prop_update_salience(pref);

			if (track_prop_ref(pref) && trackable_prop_count < k_max_trackable_props)
			{
				potential_tracks[trackable_prop_count].pref_index = iterator.index;
				potential_tracks[trackable_prop_count].salience = salience;
				trackable_prop_count++;
			}
		}
	}

	if (trackable_prop_count > MAXIMUM_TRACKED_PROPS_PER_ACTOR)
	{
		qsort(potential_tracks, trackable_prop_count, sizeof(trackable_prop), perception_qsort_compare_tracks);
	}

	pref_count = 0;
	possible_track_index = 0;
	for (; pref_count < MAXIMUM_TRACKED_PROPS_PER_ACTOR && possible_track_index < trackable_prop_count; possible_track_index++)
	{
		long pref_index = potential_tracks[possible_track_index].pref_index;

		pref = prop_ref_get(pref_index);
		if (pref->tracking_index == NONE)
		{
			match_assert(THIS_FILE, 746, prop_acknowledged(pref));
			match_assert(THIS_FILE, 747, track_prop_ref(pref));

			pref->tracking_index = datum_new(tracking_data);
			if (pref->tracking_index != NONE)
			{
				tracking_datum *tracking = TRACKING_GET(pref->tracking_index);
				prop_datum *cprop = prop_get(pref->prop_index);

				csmemcpy(&tracking->state, &cprop->state, sizeof(tracking->state));
			}
		}
		if (pref->tracking_index != NONE)
		{
			actor->meta.tracks[pref_count] = pref_index;
			pref_count++;
		}
	}

	for (; pref_count < MAXIMUM_TRACKED_PROPS_PER_ACTOR; pref_count++)
	{
		actor->meta.tracks[pref_count] = NONE;
	}

	for (; possible_track_index < trackable_prop_count; possible_track_index++)
	{
		long pref_index = potential_tracks[possible_track_index].pref_index;

		pref = prop_ref_get(pref_index);
		if (pref->tracking_index != NONE)
		{
			prop_unacknowledge(actor_index, pref_index);
		}
	}

	object_marker_end();

	profile_exit(profile_section_ai_prop_acknowledged_props_update);
}

static int __cdecl perception_qsort_compare_tracks(void const *p1, void const *p2)
{
	trackable_prop const *tp1 = (trackable_prop const *)p1;
	trackable_prop const *tp2 = (trackable_prop const *)p2;

	if (tp1->salience >= tp2->salience)
	{
		return -1;
	}
	return 1;
}

void update_prop_timers(prop_ref_datum *pref)
{
	if (pref->stimulus_decay_ticks > 0)
	{
		pref->stimulus_decay_ticks -= 1;
		if (!pref->stimulus_decay_ticks)
		{
			pref->stimulus = NONE;
		}
	}

	prop_state *state = prop_state_get(pref);
	prop_view *view = prop_view_get(pref);

	if (state->dead)
	{
		state->dead_ticks += 1;
	}
	else
	{
		state->dead_ticks = 0;
	}

	if (view && view->ticks_since_damage != NONE)
	{
		view->ticks_since_damage += 1;
		if (view->ticks_since_damage >= 45)
		{
			view->currently_damaging_me = false;
			view->ticks_since_damage = NONE;
		}
	}

	if (view)
	{
		if (view->ticks_until_orphan > 0)
		{
			view->ticks_until_orphan -= 1;
		}

		if (view->visibility >= _actor_perception_full)
		{
			if (view->visible_ticks < 32767)
			{
				view->visible_ticks += 1;
			}
		}
		else
		{
			view->visible_ticks = 0;
		}
	}
}

short actor_visibility_at_point(long actor_index, actor_position_data *sense_position, real_point3d const *position, char lighting, short line_of_sight, bool use_frustum, bool store_debugging_information, short combat_knowledge_type)
{
	short result = _actor_perception_none;

	if (line_of_sight == _ai_line_of_sight_clear || line_of_sight == _ai_line_of_sight_occluded)
	{
		actor_datum *actor = actor_get(actor_index);
		character_perception_properties *perception_properties = character_definition_perception_properties_get(actor->meta.character_definition_index);
		real vision_distance = perception_properties->maximum_vision_distance;
		real_vector3d relative_position;
		real distance_squared;
		real knowledge_factor = 1.0f;

		switch (combat_knowledge_type)
		{
		case _actor_knowledge_none:
			knowledge_factor = 0.4f;
			break;

		case _actor_knowledge_combat:
			knowledge_factor = 0.6f;
			break;

		case _actor_knowledge_alert:
			knowledge_factor = 0.8f;
			break;

		case _actor_knowledge_definite:
			knowledge_factor = 1.0f;
			break;

		default:
			match_unreachable(THIS_FILE, 1111);
			break;
		}

		vision_distance *= knowledge_factor;
		vector_from_points3d(&sense_position->head_position, position, &relative_position);
		distance_squared = magnitude_squared3d(&relative_position);
		if (distance_squared < SQR(vision_distance))
		{
			real perception_multiplier = 1.0f;

			if (!TEST_FLAG(perception_properties->flags, _character_perception_see_in_darkness_bit))
			{
				switch (lighting)
				{
				case _prop_lighting_darkness:
					perception_multiplier *= 0.3f;
					break;

				case _prop_lighting_dim:
					perception_multiplier *= 0.7f;
					break;
				}
			}

			real fog_density = scenario_fog_at_point(&sense_position->body_location, &sense_position->head_position, position);

			if (fog_density > 0.8f)
			{
				perception_multiplier = 0.0f;
			}
			else if (fog_density > 0.2f)
			{
				perception_multiplier *= (0.8f - fog_density) / 0.6f;
			}
			perception_multiplier = MAX(perception_multiplier, 0.15f);

			actor_debug_info *actor_debug = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];

			if (store_debugging_information)
			{
				actor_debug->vision_last_time = game_time_get();
				actor_debug->vision_last_maximum_distance = vision_distance;
				actor_debug->vision_last_perception_factor = perception_multiplier;
			}

			if (distance_squared < SQR(vision_distance * perception_multiplier))
			{
				real full_vision_distance;
				real partial_vision_distance;

				if (actor->meta.swarm || !use_frustum)
				{
					partial_vision_distance = vision_distance * perception_multiplier;
					full_vision_distance = 0.7f * partial_vision_distance;
				}
				else
				{
					real_vector3d head_relative_vector;
					real horizontal_distance;
					real vertical_angle;

					head_relative_vector.i = dot_product3d(&relative_position, &actor->input.looking_vector);
					head_relative_vector.j = dot_product3d(&relative_position, &actor->input.looking_left_vector);
					head_relative_vector.k = dot_product3d(&relative_position, &actor->input.looking_up_vector);
					horizontal_distance = magnitude2d((real_vector2d *)&head_relative_vector);
					vertical_angle = arctangent(head_relative_vector.k, horizontal_distance);
					if (vertical_angle > 30.0f * _pi / 180.0f || vertical_angle < -45.0f * _pi / 180.0f)
					{
						full_vision_distance = 0.0f;
						partial_vision_distance = full_vision_distance;
					}
					else
					{
						real horizontal_angle = arctangent(head_relative_vector.j, head_relative_vector.i);

						actor_get_vision_distances(actor_index, vision_distance, perception_multiplier, fabs(horizontal_angle), &full_vision_distance, &partial_vision_distance);
					}
				}

				if (line_of_sight == _ai_line_of_sight_clear && distance_squared < SQR(full_vision_distance))
				{
					result = distance_squared < 36.0f ? _actor_perception_unmistakable : _actor_perception_full;
				}
				else if (distance_squared < SQR(partial_vision_distance))
				{
					result = _actor_perception_partial;
				}
			}
		}
	}

	return result;
}

short actor_get_perception_knowledge(long actor_index, long prop_index)
{
	actor_datum *actor = actor_get(actor_index);
	short result = NONE;

	if (result == NONE)
	{
		if (actor->state.combat_status >= _actor_combat_status_active)
		{
			result = _actor_knowledge_alert;
		}
		else if (actor->state.mode < _actor_mode_combat)
		{
			result = _actor_knowledge_none;
		}
		else
		{
			result = _actor_knowledge_combat;
		}
	}

	return result;
}

void actor_get_vision_distances(long actor_index, real maximum_vision_distance, real perception_factor, real horizontal_angle, real *full_distance_reference, real *partial_distance_reference)
{
	actor_datum *actor = actor_get(actor_index);
	character_perception_properties *perception_properties = character_definition_perception_properties_get(actor->meta.character_definition_index);
	real full_distance;
	real partial_distance;

	if (horizontal_angle > perception_properties->peripheral_vision_angle)
	{
		partial_distance = 0.0f;
		full_distance = partial_distance;
	}
	else
	{
		real maximum_partial_distance = perception_factor * maximum_vision_distance;
		real peripheral_partial_distance = perception_factor * perception_properties->peripheral_distance;
		real maximum_full_distance = 0.7f * maximum_partial_distance;
		real peripheral_full_distance = 0.7f * peripheral_partial_distance;

		peripheral_full_distance = MIN(peripheral_full_distance, 3.5f);

		if (horizontal_angle > perception_properties->maximum_vision_angle)
		{
			partial_distance = peripheral_partial_distance;
			full_distance = peripheral_full_distance;
		}
		else
		{
			real central_partial_angle = perception_properties->central_vision_angle;
			real central_full_angle = central_partial_angle * 0.8f;

			if (horizontal_angle < central_partial_angle)
			{
				partial_distance = maximum_partial_distance;
			}
			else
			{
				real cone_falloff_amount = (horizontal_angle - central_partial_angle) / (perception_properties->maximum_vision_angle - central_partial_angle);

				partial_distance = (1.0f - cone_falloff_amount) * maximum_partial_distance + peripheral_partial_distance * cone_falloff_amount;
			}

			if (horizontal_angle < central_full_angle)
			{
				full_distance = maximum_full_distance;
			}
			else
			{
				real cone_falloff_amount = (horizontal_angle - central_full_angle) / (perception_properties->maximum_vision_angle - central_full_angle);

				full_distance = (1.0f - cone_falloff_amount) * maximum_full_distance + peripheral_full_distance * cone_falloff_amount;
			}
		}
	}

	*partial_distance_reference = partial_distance;
	*full_distance_reference = full_distance;
}

short actor_audibility_at_point(long actor_index, actor_position_data *sense_position, real_point3d const *position, location const *location, short sound_volume, real perception_factor, short line_of_sight)
{
	actor_datum *actor = actor_get(actor_index);
	character_perception_properties *perception_properties = character_definition_perception_properties_get(actor->meta.character_definition_index);
	short result = _actor_perception_none;

	if (sound_volume != _ai_sound_volume_silent && sense_position->body_location.cluster_index != NONE && location->cluster_index != NONE)
	{
		real perception_distance = perception_properties->hearing_distance;
		real propagation_distance = -1.0f;
		real final_distance = -1.0f;
		real_vector3d actor_to_position;
		real distance_squared;

		vector_from_points3d(&sense_position->head_position, position, &actor_to_position);
		distance_squared = magnitude_squared3d(&actor_to_position);
		if (dot_product3d(&actor_to_position, &sense_position->body_facing) < 0.0f)
		{
			perception_distance *= 0.8f;
		}

		if (actor->state.mode == _actor_mode_alert)
		{
			perception_distance *= 0.7f;
		}
		else if (actor->state.mode == _actor_mode_asleep)
		{
			perception_distance *= 0.4f;
		}

		if (sound_volume == _ai_sound_volume_quiet)
		{
			perception_distance *= 0.2f;
		}
		else if (sound_volume == _ai_sound_volume_medium)
		{
			perception_distance *= 0.45f;
		}
		else if (sound_volume == _ai_sound_volume_shout)
		{
			perception_distance *= 0.7f;
		}

		if (scenario_location_deafening(&sense_position->body_location) || scenario_location_deafening(location))
		{
			perception_distance *= 0.25f;
		}

		if (line_of_sight != _ai_line_of_sight_clear && line_of_sight != _ai_line_of_sight_occluded)
		{
			perception_distance *= 0.7f;
		}

		if (perception_distance * perception_distance > distance_squared)
		{
			byte encoded_distance = structure_bsp_get_cluster_encoded_sound_distance(global_structure_bsp_get(), location->cluster_index, sense_position->body_location.cluster_index);

			if (!(encoded_distance & 0x80))
			{
				propagation_distance = (encoded_distance & ~0x80) * 256.0f / 127.0f;
				final_distance = MAX(propagation_distance / 0.5f, square_root(distance_squared));
				if (final_distance < perception_distance)
				{
					result = sound_volume >= _ai_sound_volume_shout ? _actor_perception_unmistakable : _actor_perception_full;
				}
			}
		}

		{
			actor_debug_info *actor_debug = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];

			actor_debug->audibility_valid = true;
			actor_debug->audibility_result = result;
			actor_debug->audibility_perception_distance = perception_distance;
			actor_debug->audibility_propagation_distance = propagation_distance;
			actor_debug->audibility_straight_distance = square_root(distance_squared);
			actor_debug->audibility_final_distance = final_distance;
		}
	}

	return result;
}

void actor_perception_find_target_data(long object_index, actor_position_data *target_data)
{
	object_datum *object = object_get(object_index);

	object_get_origin(object_index, &target_data->body_position);
	target_data->velocity = object->object.translational_velocity;
	target_data->body_location = object_get(object_get_ultimate_parent(object_index))->object.location;

	unit_datum *unit = unit_try_and_get(object_index);

	if (unit && unit->object.type == _object_type_biped)
	{
		unit_get_head_position(object_index, &target_data->head_position);
	}
	else
	{
		target_data->head_position = target_data->body_position;
	}
}

void actor_perception_find_sense_position(long actor_index, real_point3d const *position, actor_position_data *sense_position)
{
	actor_datum *actor = actor_get(actor_index);

	if (actor->meta.swarm)
	{
		short index;
		swarm_datum *swarm = swarm_get(actor->meta.swarm_cache_index);
		real best_dist_sq = REAL_MAX;
		long best_unit_index = NONE;

		match_assert(THIS_FILE, 1504, actor->meta.swarm_unit_count > 0);
		match_assert(THIS_FILE, 1505, actor->meta.swarm_unit_index != NONE);

		for (index = 0; index < swarm->unit_count; index++)
		{
			swarm_component_datum *component = swarm_component_get(swarm->component_indices[index]);
			real dist_sq = distance_squared3d(&component->position, position);

			if (dist_sq < best_dist_sq)
			{
				best_dist_sq = dist_sq;
				best_unit_index = swarm->unit_indices[index];
			}
		}

		match_assert(THIS_FILE, 1520, best_unit_index != NONE);

		actor_input_sample_position(actor_index, best_unit_index, sense_position);
	}
	else
	{
		*sense_position = actor->input.position;
	}
}

void force_prop_position_refresh(long actor_index, long pref_index)
{
	actor_position_data sense_position;

	actor_perception_find_sense_position(actor_index, &prop_state_get(pref_index)->body_position, &sense_position);
	actor_prop_state_refresh(actor_index, pref_index, &sense_position, NULL, true);
}

void actor_prop_state_refresh(long actor_index, long pref_index, actor_position_data *sense_position, actor_position_data *target_data, bool forced_position_update)
{
	static profile_section profile_section_ai_prop_actor_prop_state_refresh = { "ai_prop_actor_prop_state_refresh", NONE, true };

	profile_enter(profile_section_ai_prop_actor_prop_state_refresh);

	actor_datum *actor = actor_get(actor_index);

	if (actor->meta.active)
	{
		prop_ref_datum *pref = prop_ref_get(pref_index);
		unit_datum *prop_biped_unit = NULL;

		if (object_get(pref->object_index)->object.type == _object_type_biped)
		{
			prop_biped_unit = unit_get(pref->object_index);
		}

		prop_datum *clump_prop = prop_get(pref->prop_index);

		if (pref->status >= _prop_status_acknowledged && pref->status <= _prop_status_becoming_orphaned)
		{
			pref->type = clump_prop->type;
		}

		long current_time = game_time_get();
		prop_state *state = NULL;
		prop_view *view = NULL;
		tracking_datum *track = NULL;

		if (pref->tracking_index != NONE)
		{
			track = TRACKING_GET(pref->tracking_index);
			state = &track->state;
			view = &track->view;
		}
		else if (prop_allow_state_update(clump_prop))
		{
			state = &clump_prop->state;
		}

		if (((pref->status >= _prop_status_acknowledged && pref->status <= _prop_status_becoming_orphaned) || forced_position_update) && state)
		{
			if (view && clump_prop->swarm && clump_prop->actor_index != NONE)
			{
				match_assert(THIS_FILE, 1728, FALSE);

				if (view->swarm_unit_selected_time + 3 * TICKS_PER_SECOND <= current_time)
				{
					view->swarm_unit_selected_time = current_time;

					long unit_index = actor_perception_unit_from_swarm(actor_index, &actor->input.position, clump_prop->actor_index, pref->object_index, false);

					if (unit_index != pref->object_index)
					{
						pref->object_index = unit_index;
						prop_biped_unit = unit_get(pref->object_index);
					}
				}
			}
			prop_state_refresh(state, pref->object_index, pref->stimulus, target_data);
		}

		prop_state *known_state = prop_state_get(pref);

		if (view)
		{
			vector_from_points3d(&sense_position->body_position, &known_state->body_position, &view->actor_to_prop);
			pref->distance = normalize3d(&view->actor_to_prop);
			if (pref->distance == 0.0f)
			{
				view->actor_to_prop = *global_forward3d;
			}
		}
		else
		{
			pref->distance = distance3d(&sense_position->body_position, &known_state->body_position);
		}

		if (((pref->status >= _prop_status_acknowledged && pref->status <= _prop_status_becoming_orphaned) || forced_position_update) && view)
		{
			{
				real_vector3d velocity;
				real_vector3d velocity_delta;
				real speed;
				real closing_speed;

				object_get_velocities(pref->object_index, &velocity, NULL);
				speed = magnitude3d(&velocity);
				if (speed < 0.1f / TICKS_PER_SECOND)
				{
					view->quantized_speed = _prop_speed_stopped;
				}
				else if (speed < 0.5f / TICKS_PER_SECOND)
				{
					view->quantized_speed = _prop_speed_walking;
				}
				else if (speed < 1.0f / TICKS_PER_SECOND)
				{
					view->quantized_speed = _prop_speed_running;
				}
				else
				{
					view->quantized_speed = _prop_speed_driving;
				}

				subtract_vectors3d(&velocity, &sense_position->velocity, &velocity_delta);
				closing_speed = -dot_product3d(&velocity_delta, &view->actor_to_prop);
				if (closing_speed < -1.0f / TICKS_PER_SECOND)
				{
					view->quantized_closing_speed = 0;
				}
				else if (closing_speed < -0.5f / TICKS_PER_SECOND)
				{
					view->quantized_closing_speed = 1;
				}
				else if (closing_speed < -0.1f / TICKS_PER_SECOND)
				{
					view->quantized_closing_speed = 2;
				}
				else if (closing_speed < 0.1f / TICKS_PER_SECOND)
				{
					view->quantized_closing_speed = 3;
				}
				else if (closing_speed < 0.5f / TICKS_PER_SECOND)
				{
					view->quantized_closing_speed = 4;
				}
				else if (closing_speed < 1.0f / TICKS_PER_SECOND)
				{
					view->quantized_closing_speed = 5;
				}
				else
				{
					view->quantized_closing_speed = 6;
				}
			}

			if (pref->distance < 1.0f)
			{
				view->quantized_distance = _prop_distance_melee;
			}
			else if (pref->distance < 6.0f)
			{
				view->quantized_distance = _prop_distance_near;
			}
			else if (pref->distance < 10.0f)
			{
				view->quantized_distance = _prop_distance_middle;
			}
			else if (pref->distance < 30.0f)
			{
				view->quantized_distance = _prop_distance_far;
			}
			else
			{
				view->quantized_distance = _prop_distance_distant;
			}

			{
				real_vector3d aiming_vector;
				real cosine_facing_angle;
				real aiming_distance;

				unit_get_aiming_vector(pref->object_index, &aiming_vector);
				cosine_facing_angle = -dot_product3d(&view->actor_to_prop, &aiming_vector);
				if (cosine_facing_angle <= 0.0f)
				{
					aiming_distance = REAL_MAX;
				}
				else if (cosine_facing_angle >= 1.0f)
				{
					aiming_distance = 0.0f;
				}
				else
				{
					real sine_facing_angle = sqrt(1.0f - cosine_facing_angle * cosine_facing_angle);

					aiming_distance = sine_facing_angle * pref->distance;
				}

				if (cosine_facing_angle > 0.9925f || aiming_distance < 0.5f)
				{
					view->quantized_facing = _prop_facing_direct;
				}
				else if (cosine_facing_angle > 0.9063f || aiming_distance < 1.5f)
				{
					view->quantized_facing = _prop_facing_nearby;
				}
				else if (cosine_facing_angle > 0.5f)
				{
					view->quantized_facing = _prop_facing_central;
				}
				else if (cosine_facing_angle > 0.0f)
				{
					view->quantized_facing = _prop_facing_peripheral;
				}
				else
				{
					view->quantized_facing = _prop_facing_behind;
				}
			}

			if (view->last_unreachable_time != NONE && view->last_unreachable_time + 5 * TICKS_PER_SECOND < current_time)
			{
				actor_perception_unreachable(actor_index, pref_index, false);
			}
		}

		if (known_state->dangerous_vehicle_driver)
		{
			long vehicle_pref_index = prop_ref_get_base_by_unit_index(actor_index, known_state->vehicle_index, false, false);

			if (vehicle_pref_index != NONE)
			{
				real_point3d vehicle_position;
				prop_ref_datum *vehicle_pref = prop_ref_get(vehicle_pref_index);

				object_get_origin(vehicle_pref->object_index, &vehicle_position);
				vehicle_pref->distance = distance3d(&sense_position->body_position, &vehicle_position);
				actor_perception_assess_vehicle_danger(actor_index, vehicle_pref_index);
			}
		}
		else if (prop_biped_unit && (known_state->just_died || prop_biped_unit->unit.animation.action.get_impulse_name(&prop_biped_unit->object.animation) == _string_id_melee))
		{
			actor_perception_assess_suicide_danger(actor_index, pref_index);
		}
		else if (pref->type == _prop_type_danger_zone)
		{
			actor_perception_assess_projectile_danger(actor_index, pref_index);
		}

		if (verify_clump_prop_enemies && actor->meta.unit_index != NONE)
		{
			unit_datum *actor_unit = unit_get(actor->meta.unit_index);
			unit_datum *prop_unit = unit_get(pref->object_index);

			match_assert(THIS_FILE, 1934, clump_prop->enemy == game_team_is_enemy(actor_unit->object.owner_team_index, prop_unit->object.owner_team_index));
		}
	}

	profile_exit(profile_section_ai_prop_actor_prop_state_refresh);
}

static long actor_perception_unit_from_swarm(long actor_index, actor_position_data *sense_position, long swarm_actor_index, long existing_unit_index, bool mark_units)
{
	actor_datum *swarm_actor = actor_get(swarm_actor_index);
	long best_unit_index = NONE;

	match_assert(THIS_FILE, 1542, swarm_actor->meta.swarm);

	if (swarm_actor->meta.swarm_cache_index != NONE)
	{
		short index;
		swarm_datum *swarm = swarm_get(swarm_actor->meta.swarm_cache_index);
		real best_dist_sq = REAL_MAX;

		for (index = 0; index < swarm->unit_count; index++)
		{
			swarm_component_datum *component = swarm_component_get(swarm->component_indices[index]);
			real dist_sq = distance_squared3d(&component->position, &sense_position->body_position);

			if (TEST_FLAG(component->flags, _swarm_component_attached_to_unit_bit))
			{
				dist_sq *= SQR(1.5f);
			}
			else if (swarm->unit_indices[index] == existing_unit_index)
			{
				dist_sq *= SQR(0.6f);
			}

			if (dist_sq < best_dist_sq)
			{
				best_dist_sq = dist_sq;
				best_unit_index = swarm->unit_indices[index];
			}

			if (mark_units)
			{
				object_mark_function(swarm->unit_indices[index]);
			}
		}
	}
	else
	{
		long unit_index = swarm_actor->meta.swarm_unit_index;
		real best_dist_sq = REAL_MAX;

		while (unit_index != NONE)
		{
			real_point3d unit_position;
			unit_datum *unit = unit_get(unit_index);
			real dist_sq;

			object_get_origin(unit_index, &unit_position);
			dist_sq = distance_squared3d(&unit_position, &sense_position->body_position);

			if (unit_index == existing_unit_index)
			{
				dist_sq *= SQR(0.6f);
			}

			if (dist_sq < best_dist_sq)
			{
				best_dist_sq = dist_sq;
				best_unit_index = unit_index;
			}

			if (mark_units)
			{
				object_mark_function(unit_index);
			}

			unit_index = unit->unit.swarm_next_unit_index;
		}
	}

	match_assert(THIS_FILE, 1618, (existing_unit_index == NONE) || (best_unit_index != NONE));

	return best_unit_index;
}

void prop_status_refresh(long actor_index, long pref_index, actor_position_data *sense_position, actor_position_data *target_data)
{
	static profile_section profile_section_ai_prop_status_refresh_los = { "ai_prop_status_refresh_los", NONE, true };
	static profile_section profile_section_ai_prop_status_refresh = { "ai_prop_status_refresh", NONE, true };

	profile_enter(profile_section_ai_prop_status_refresh);

	actor_datum *actor = actor_get(actor_index);

	if (actor->meta.active)
	{
		squad_datum *squad = actor->meta.squad_index == NONE ? NULL : squad_get(actor->meta.squad_index);
		prop_ref_datum *pref = prop_ref_get(pref_index);
		prop_datum *cprop = prop_get(pref->prop_index);
		object_datum *object = object_get(pref->object_index);
		unit_datum *prop_biped_unit = NULL;

		if (object->object.type == _object_type_biped)
		{
			prop_biped_unit = unit_get(pref->object_index);
		}

		long current_time = game_time_get();
		bool blind = (squad && squad->blind) || actor->state.mode == _actor_mode_asleep;
		prop_view *view = prop_view_get(pref);
		long vehicle_index = NONE;
		short line_of_sight;

		if (prop_biped_unit && prop_biped_unit->object.parent_object_index != NONE)
		{
			object_datum *parent = object_get(prop_biped_unit->object.parent_object_index);

			if (parent->object.type == _object_type_vehicle)
			{
				vehicle_index = prop_biped_unit->object.parent_object_index;
			}
		}

		profile_enter(profile_section_ai_prop_status_refresh_los);
		line_of_sight = ai_test_line_of_sight(
			&sense_position->head_position,
			sense_position->body_location.cluster_index,
			&target_data->head_position,
			target_data->body_location.cluster_index,
			cprop->player && cprop->enemy ? _ai_line_of_sight_expand_target : _ai_line_of_sight_normal,
			false,
			vehicle_index,
			actor->input.vehicle_index != NONE,
			actor->target.target_prop_index != pref_index);
		profile_exit(profile_section_ai_prop_status_refresh_los);

		if (view)
		{
			view->line_of_sight = line_of_sight;
		}

		if (cprop->ignore || blind)
		{
			pref->perception = _actor_perception_none;
			if (view)
			{
				view->ineffability = _actor_perception_none;
				view->audibility = _actor_perception_none;
				view->visibility = _actor_perception_none;
			}
		}
		else
		{
			short audibility = _actor_perception_none;
			short ineffability = _actor_perception_none;
			short visibility = prop_get_visibility(actor_index, pref_index, cprop->player, line_of_sight, sense_position, target_data);

			if (pref->status >= _prop_status_orphan)
			{
				match_assert(THIS_FILE, 2046, view);

				prop_state *state = prop_state_get(pref);

				if (!view->orphan_inspected)
				{
					short orphan_line_of_sight = ai_test_line_of_sight(
						&sense_position->head_position,
						sense_position->body_location.cluster_index,
						&state->head_position,
						state->body_location.cluster_index,
						cprop->player && cprop->enemy ? _ai_line_of_sight_expand_target : _ai_line_of_sight_normal,
						false,
						state->vehicle_index,
						actor->input.vehicle_index != NONE,
						true);

					view->orphan_visibility = actor_visibility_at_point(actor_index, sense_position, &state->head_position, _prop_lighting_bright, orphan_line_of_sight, true, false, _actor_knowledge_alert);
				}
				else
				{
					view->orphan_visibility = _actor_perception_unmistakable;
				}
			}
			else
			{
				audibility = prop_get_audibility(actor_index, pref->object_index, pref->stimulus, sense_position, &target_data->body_position, &target_data->body_location, line_of_sight);
				ineffability = prop_get_ineffability(actor_index, pref_index);
			}

			if (view)
			{
				view->just_became_visible = !view->visibility && visibility > _actor_perception_none;
				view->visibility = visibility;
				view->audibility = audibility;
				view->ineffability = ineffability;
				if (view->visibility > _actor_perception_none)
				{
					view->last_visible_time = current_time;
				}
			}

			pref->perception = MAX(visibility, MAX(audibility, ineffability));
			if (pref->perception == _actor_perception_partial && pref->status >= _prop_status_acknowledged)
			{
				pref->perception = _actor_perception_full;
			}

			if (view && pref->perception >= _actor_perception_full)
			{
				view->last_perceived_time = current_time;
			}
		}

		if (view)
		{
			view->unopposable_enemy = actor_compute_prop_unopposable(actor_index, pref_index);
			view->target_weight = actor_compute_prop_target_weight(actor_index, pref_index);
			view->look_interest = actor_look_compute_prop_interest(actor_index, pref_index);
		}

		prop_state *state = prop_state_get(pref);

		state->needs_update = true;
	}

	profile_exit(profile_section_ai_prop_status_refresh);
}

static void actor_perception_assess_projectile_danger(long actor_index, long pref_index)
{
	prop_ref_datum *pref = prop_ref_get(pref_index);

	if (pref->status >= _prop_status_acknowledged)
	{
		actor_datum *actor = actor_get(actor_index);
		projectile_datum *projectile = (projectile_datum *)object_get(pref->object_index);
		projectile_definition *definition = projectile_definition_get(projectile->definition_index);

		if (definition->projectile.danger_radius + 10.0f > pref->distance)
		{
			if (actor->danger_zone.danger_type < _actor_danger_zone_projectile ||
				(actor->danger_zone.danger_type == _actor_danger_zone_projectile &&
				actor->danger_zone.object_index != pref->object_index &&
				pref->distance < actor->danger_zone.current_distance_from_actor))
			{
				long owner_index;

				csmemset(&actor->danger_zone, 0, sizeof(actor->danger_zone));
				actor->danger_zone.danger_type = _actor_danger_zone_projectile;
				actor->danger_zone.object_index = pref->object_index;
				actor->danger_zone.danger_radius = definition->projectile.danger_radius;
				actor->danger_zone.acknowledgement_timer = TICKS_PER_SECOND;
				actor->danger_zone.currently_perceived = pref->status >= _prop_status_acknowledged && pref->status <= _prop_status_becoming_orphaned;
				actor->danger_zone.hostility = _actor_danger_hostility_enemy;
				actor->danger_zone.pref_index = pref_index;
				owner_index = NONE;
				if (projectile->object.owner_object_index != NONE)
				{
					object_datum *parent = object_try_and_get(projectile->object.owner_object_index);

					if (parent && TEST_FLAG(_object_mask_unit, parent->object.type))
					{
						owner_index = projectile->object.owner_object_index;
						if (actor->meta.unit_index != NONE && owner_index == actor->meta.unit_index)
						{
							actor->danger_zone.hostility = _actor_danger_hostility_self;
						}
						else if (!game_team_is_enemy(actor->meta.team_index, projectile->object.owner_team_index))
						{
							actor->danger_zone.hostility = _actor_danger_hostility_friend;
						}
					}
				}
				actor->danger_zone.owner_unit_index = owner_index;
			}
		}
	}
}

static bool actor_perception_assess_vehicle_danger(long actor_index, long pref_index)
{
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *pref = prop_ref_get(pref_index);
	bool result = false;

	if (actor->input.vehicle_index == NONE)
	{
		vehicle_datum *vehicle = vehicle_get(pref->object_index);
		vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);

		if (TEST_FLAG(vehicle_definition->vehicle.flags, _vehicle_causes_collision_damage_bit) &&
			magnitude_squared3d(&vehicle->object.translational_velocity) > SQR(1.0f / TICKS_PER_SECOND))
		{
			if (vehicle_definition->object.bounding_radius + 10.0f > pref->distance &&
				(actor->danger_zone.danger_type < _actor_danger_zone_vehicle ||
				(actor->danger_zone.danger_type == _actor_danger_zone_vehicle &&
				actor->danger_zone.object_index != pref->object_index &&
				pref->distance < actor->danger_zone.current_distance_from_actor)))
			{
				csmemset(&actor->danger_zone, 0, sizeof(actor->danger_zone));
				actor->danger_zone.danger_type = _actor_danger_zone_vehicle;
				actor->danger_zone.object_index = pref->object_index;
				actor->danger_zone.owner_unit_index = vehicle->unit.driver_object_index;
				actor->danger_zone.danger_radius = vehicle_definition->object.bounding_radius;
				actor->danger_zone.acknowledgement_timer = 20;
				actor->danger_zone.currently_perceived = pref->status >= _prop_status_acknowledged && pref->status <= _prop_status_becoming_orphaned;
				actor->danger_zone.hostility = _actor_danger_hostility_enemy;
				actor->danger_zone.pref_index = pref_index;
				if (actor->danger_zone.owner_unit_index != NONE)
				{
					unit_datum *owner_unit = unit_get(vehicle->unit.driver_object_index);

					if (!game_team_is_enemy(actor->meta.team_index, owner_unit->object.owner_team_index))
					{
						actor->danger_zone.hostility = _actor_danger_hostility_friend;
					}
				}
				result = true;
			}
		}
	}

	return result;
}

static bool actor_perception_assess_suicide_danger(long actor_index, long pref_index)
{
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *pref = prop_ref_get(pref_index);
	bool result = false;
	unit_datum *unit = unit_get(pref->object_index);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	real suicide_radius = unit_definition->unit.ai_danger_radius;

	if (suicide_radius > 0.0)
	{
		if (pref->status >= _prop_status_acknowledged && suicide_radius + 10.0f > pref->distance)
		{
			if (actor->danger_zone.danger_type < _actor_danger_zone_suicide ||
				(actor->danger_zone.danger_type == _actor_danger_zone_suicide &&
				actor->danger_zone.object_index != pref->object_index &&
				pref->distance < actor->danger_zone.current_distance_from_actor))
			{
				prop_datum *prop = prop_get(pref->prop_index);

				csmemset(&actor->danger_zone, 0, sizeof(actor->danger_zone));
				actor->danger_zone.danger_type = _actor_danger_zone_suicide;
				actor->danger_zone.object_index = pref->object_index;
				actor->danger_zone.danger_radius = suicide_radius;
				actor->danger_zone.acknowledgement_timer = 6;
				actor->danger_zone.currently_perceived = pref->status >= _prop_status_acknowledged && pref->status <= _prop_status_becoming_orphaned;
				actor->danger_zone.hostility = prop->enemy ? _actor_danger_hostility_enemy : _actor_danger_hostility_friend;
				result = true;
			}
		}
	}

	return result;
}

static void actor_perception_refresh_danger_zone(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);

	if (actor->danger_zone.danger_type > _actor_danger_zone_none)
	{
		object_datum *object = object_try_and_get(actor->danger_zone.object_index);

		if (!object)
		{
			actor->danger_zone.danger_type = _actor_danger_zone_none;
		}
		else
		{
			prop_ref_datum *pref;
			actor_position_data sense_position;
			bool actively_perceived;
			bool attached_to_us;

			match_assert(THIS_FILE, 2305, (actor->danger_zone.danger_type == _actor_danger_zone_projectile) || (actor->danger_zone.danger_type == _actor_danger_zone_vehicle) || (actor->danger_zone.danger_type == _actor_danger_zone_suicide));

			object_get_origin(actor->danger_zone.object_index, &actor->danger_zone.position);
			actor->danger_zone.velocity = object->object.translational_velocity;
			actor_perception_find_sense_position(actor_index, &actor->danger_zone.position, &sense_position);
			actor->danger_zone.current_distance_from_actor = distance3d(&sense_position.body_position, &actor->danger_zone.position);
			actor->danger_zone.current_distance_from_center = distance_squared3d(&actor->input.position.body_position, &actor->danger_zone.bounding_sphere_center);
			point_from_line3d(&actor->danger_zone.position, &actor->danger_zone.velocity, 1.5f * TICKS_PER_SECOND, &actor->danger_zone.predict_danger_position);
			midpoint3d(&actor->danger_zone.position, &actor->danger_zone.predict_danger_position, &actor->danger_zone.bounding_sphere_center);
			actor->danger_zone.bounding_sphere_radius = distance3d(&actor->danger_zone.bounding_sphere_center, &actor->danger_zone.position) + actor->danger_zone.danger_radius;

			pref = PROP_REF_TRY_AND_GET(actor->danger_zone.pref_index);
			if (!pref)
			{
				actor->danger_zone.danger_type = _actor_danger_zone_none;
				return;
			}

			actively_perceived = false;
			attached_to_us = false;

			switch (actor->danger_zone.danger_type)
			{
			case _actor_danger_zone_projectile:
				{
					projectile_datum *projectile = (projectile_datum *)object;

					if (actor->meta.unit_index != NONE && projectile->object.parent_object_index == actor->meta.unit_index)
					{
						attached_to_us = true;
					}

					match_assert(THIS_FILE, 2344, object->object.type == _object_type_projectile);

					if (projectile->projectile.detonation_timer > 0.0f && projectile->projectile.detonation_timer_delta > 0.0f)
					{
						actor->danger_zone.time_until_explosion = (short)real_to_long_round((1.0f - projectile->projectile.detonation_timer) / projectile->projectile.detonation_timer_delta);
					}
					else
					{
						actor->danger_zone.time_until_explosion = NONE;
					}

					actively_perceived = (pref->status >= _prop_status_acknowledged && pref->status <= _prop_status_becoming_orphaned) || attached_to_us;
				}
				break;

			case _actor_danger_zone_vehicle:
				{
					vehicle_datum *vehicle = (vehicle_datum *)object;
					vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);

					if (magnitude_squared3d(&vehicle->object.translational_velocity) < SQR(0.2f / TICKS_PER_SECOND) ||
						vehicle_definition->object.bounding_radius + 10.0f < actor->danger_zone.current_distance_from_actor)
					{
						actor->danger_zone.danger_type = _actor_danger_zone_none;
					}
					else
					{
						actively_perceived = pref->status >= _prop_status_acknowledged && pref->status <= _prop_status_becoming_orphaned;
						if (!actively_perceived)
						{
							long driver_pref_index = NONE;

							if (vehicle->unit.driver_object_index != NONE)
							{
								driver_pref_index = prop_ref_get_active_by_unit_index(actor_index, vehicle->unit.driver_object_index);
							}

							if (driver_pref_index != NONE)
							{
								prop_ref_datum *driver_pref = prop_ref_get(driver_pref_index);

								actively_perceived = driver_pref->status >= _prop_status_acknowledged && driver_pref->status <= _prop_status_becoming_orphaned;
							}
						}
					}
				}
				break;

			case _actor_danger_zone_suicide:
				{
					short animation_state;
					short frames_remaining = unit_get_animation_frames_remaining(actor->danger_zone.object_index, &animation_state);

					actor->danger_zone.time_until_explosion = animation_state == _string_id_landing_dead ? frames_remaining : NONE;
				}
				break;
			}

			actor->danger_zone.currently_perceived = actively_perceived;
			actor->danger_zone.attached_to_us = attached_to_us;
		}
	}

	if (actor->danger_zone.danger_type > _actor_danger_zone_none)
	{
		bool notice = false;

		if (actor->danger_zone.attached_to_us || actor->danger_zone.hostility != _actor_danger_hostility_enemy)
		{
			notice = actor->danger_zone.acknowledgement_timer > 0;
			actor->danger_zone.noticed_danger = true;
			actor->danger_zone.acknowledgement_timer = 0;
		}
		else if (actor->danger_zone.acknowledgement_timer > 0 && actor->danger_zone.currently_perceived)
		{
			if (actor->danger_zone.hostility == _actor_danger_hostility_enemy &&
				!actor->danger_zone.attached_to_us &&
				actor->state.combat_status < _actor_combat_status_active)
			{
				actor->danger_zone.acknowledgement_timer -= 1;
				notice = actor->danger_zone.acknowledgement_timer == 0;
			}
			else
			{
				actor->danger_zone.acknowledgement_timer = 0;
				notice = true;
			}
		}

		if (notice)
		{
			character_perception_properties *perception_properties = character_definition_perception_properties_get(actor->meta.character_definition_index);
			real notice_chance = 0.0f;

			switch (actor->danger_zone.danger_type)
			{
			case _actor_danger_zone_projectile:
				notice_chance = perception_properties->notice_projectile_chance;
				break;

			case _actor_danger_zone_vehicle:
				notice_chance = perception_properties->notice_vehicle_chance;
				break;

			case _actor_danger_zone_suicide:
				actor->danger_zone.noticed_danger = true;
				break;
			}

			if (notice_chance > 0.0f && _real_random(get_global_random_seed_address(), THIS_FILE, 2574) < notice_chance)
			{
				actor->danger_zone.noticed_danger = true;
			}

			if (actor->danger_zone.noticed_danger)
			{
				if (actor->danger_zone.attached_to_us)
				{
					actor->danger_zone.allow_dive_evasion = false;
				}
				else if (actor->danger_zone.hostility != _actor_danger_hostility_enemy ||
					actor->danger_zone.danger_type == _actor_danger_zone_vehicle ||
					actor->danger_zone.danger_type == _actor_danger_zone_suicide)
				{
					actor->danger_zone.allow_dive_evasion = true;
				}
				else
				{
					character_movement_properties *movement_properties = character_definition_movement_properties_get(actor->meta.character_definition_index);

					actor->danger_zone.allow_dive_evasion = _real_random(get_global_random_seed_address(), THIS_FILE, 2595) < movement_properties->grenade_dive_chance;
				}

				actor_stimulus_noticed_danger_zone(
					actor_index,
					actor->danger_zone.danger_type,
					actor->danger_zone.hostility,
					actor->danger_zone.object_index,
					&actor->danger_zone.position);
			}
		}

		if (!actor->danger_zone.acknowledgement_timer)
		{
			if (actor->danger_zone.attached_to_us)
			{
				actor->danger_zone.noticed_danger = true;
				actor->danger_zone.allow_dive_evasion = false;
			}
		}
	}
}

bool actor_expected_acknowledgement(long actor_index, long prop_index)
{
	match_assert(THIS_FILE, 2634, FALSE);

	actor_prop_ref_iterator iterator;
	prop_ref_datum *other_prop_ref;
	prop_ref_datum *pref = prop_ref_get(prop_index);
	prop_state *state = prop_state_get(prop_index);
	bool success = false;
	prop_datum *cprop = prop_get(pref->prop_index);

	actor_prop_ref_iterator_new(&iterator, actor_index);
	while ((other_prop_ref = actor_prop_ref_iterator_next(&iterator)) != NULL)
	{
		if (iterator.index != prop_index &&
			(other_prop_ref->object_index == pref->object_index ||
			prop_get(other_prop_ref->prop_index)->actor_index == cprop->actor_index ||
			(cprop->enemy && prop_get(other_prop_ref->prop_index)->enemy && other_prop_ref->status >= _prop_status_acknowledged)))
		{
			prop_state *other_state = prop_state_get(iterator.index);

			if (distance_squared2d((real_point2d *)&state->body_position, (real_point2d *)&other_state->body_position) < SQR(2.5f) &&
				fabs(other_state->body_position.z - state->body_position.z) < 1.5f &&
				dot_product3d(&prop_view_get(prop_index)->actor_to_prop, &prop_view_get(iterator.index)->actor_to_prop) > 0.5f)
			{
				success = true;
				break;
			}
		}
	}

	return success;
}

long actor_perception_find_killer_prop_index(long actor_index, long killed_unit_index, bool skip_friendlies)
{
	unit_datum *killed_unit = unit_get(killed_unit_index);
	long killer_prop_ref_index = NONE;
	long killer_prop_ref_timestamp = 0;
	long itr;

	for (itr = 0; itr < k_maximum_unit_attackers; itr++)
	{
		long damage_timestamp = killed_unit->unit.attackers[itr].game_time_stamp;
		long damaging_unit_index = ai_get_responsible_unit(killed_unit->unit.attackers[itr].damage_owner_object_index, true);

		if (damaging_unit_index != NONE)
		{
			long this_prop_ref_index = prop_ref_get_active_by_unit_index(actor_index, damaging_unit_index);

			if (this_prop_ref_index != NONE)
			{
				prop_ref_datum *prop_ref = prop_ref_get(this_prop_ref_index);

				if (prop_ref->status >= _prop_status_acknowledged)
				{
					if (prop_get(prop_ref->prop_index)->enemy || !skip_friendlies)
					{
						if (damage_timestamp > killer_prop_ref_timestamp)
						{
							killer_prop_ref_index = this_prop_ref_index;
							killer_prop_ref_timestamp = damage_timestamp;
						}
					}
				}
			}
		}
	}

	return killer_prop_ref_index;
}

long actor_perception_find_recent_damaging_prop_ref_index(long actor_index, bool skip_friendlies)
{
	actor_datum *actor = actor_get(actor_index);
	long damaging_prop_ref_index = NONE;

	if (actor->meta.unit_index != NONE)
	{
		unit_datum *unit = unit_get(actor->meta.unit_index);
		unsigned long latest_time = 0;
		long itr;

		for (itr = 0; itr < k_maximum_unit_attackers; itr++)
		{
			long damaging_unit_index = ai_get_responsible_unit(unit->unit.attackers[itr].damage_owner_object_index, true);

			if (damaging_unit_index != NONE)
			{
				long this_prop_ref_index = prop_ref_get_active_by_unit_index(actor_index, damaging_unit_index);

				if (this_prop_ref_index != NONE)
				{
					prop_ref_datum *pref = prop_ref_get(this_prop_ref_index);

					if (pref->status >= _prop_status_acknowledged)
					{
						if (prop_get(pref->prop_index)->enemy || !skip_friendlies)
						{
							if (unit->unit.attackers[itr].game_time_stamp > latest_time)
							{
								damaging_prop_ref_index = this_prop_ref_index;
								latest_time = unit->unit.attackers[itr].game_time_stamp;
							}
						}
					}
				}
			}
		}

		match_assert(THIS_FILE, 2757, damaging_prop_ref_index != 0x00000000);
	}

	return damaging_prop_ref_index;
}

bool actor_perception_perceive_prop(long actor_index, long object_index, long pref_index, long friend_actor_index, long friend_pref_index)
{
	static profile_section profile_section_ai_prop_perceive = { "ai_prop_perceive", NONE, true };

	bool created_new_orphan = false;

	profile_enter(profile_section_ai_prop_perceive);

	prop_ref_datum *friend_pref = NULL;
	short importance = 2;

	if (friend_pref_index != NONE)
	{
		friend_pref = prop_ref_get(friend_pref_index);
		importance = friend_pref->salience;
	}

	if (pref_index == NONE)
	{
		pref_index = prop_ref_get_base_by_unit_index(actor_index, object_index, true, false);
	}

	if (pref_index != NONE)
	{
		prop_ref_datum *current_prop = prop_ref_get(pref_index);
		prop_state *state = prop_state_get(current_prop);
		prop_view *view = prop_view_get(current_prop);

		if (!(current_prop->status >= _prop_status_acknowledged && current_prop->status <= _prop_status_becoming_orphaned))
		{
			if (current_prop->status < _prop_status_acknowledged)
			{
				match_assert(THIS_FILE, 2803, !tracking_prop_ref(current_prop));

				prop_acknowledge(actor_index, pref_index, importance, NULL);
				view = prop_view_get(current_prop);
				state = prop_state_get(current_prop);
			}

			if (tracking_prop_ref(current_prop))
			{
				match_assert(THIS_FILE, 2813, view);
				match_assert(THIS_FILE, 2814, current_prop->actor_index == actor_index);

				if (view->last_perceived_time == game_time_get())
				{
					goto exit;
				}

				bool new_position = true;

				if (friend_pref_index != NONE)
				{
					long unit_index = current_prop->object_index;

					prop_setup_orphan(actor_index, pref_index, friend_pref_index);
					current_prop->object_index = unit_index;
					created_new_orphan = true;
				}
				else
				{
					actor_position_data sense_position;
					actor_position_data target_data;

					current_prop->status = _prop_status_orphan;
					actor_perception_find_sense_position(actor_index, &prop_state_get(current_prop)->body_position, &sense_position);
					actor_perception_find_target_data(current_prop->object_index, &target_data);
					actor_prop_state_refresh(actor_index, pref_index, &sense_position, &target_data, true);
				}

				if (view->last_new_position_valid)
				{
					if (distance3d(&state->body_position, &view->last_new_position) < 1.5f)
					{
						new_position = false;
					}
				}

				if (new_position)
				{
					view->orphan_inspected = false;
					view->orphan_inspection_ticks = 0;
					view->tried_to_uncover = false;
					view->tried_to_search = false;
					view->abandoned_search = false;
					view->last_new_position = state->body_position;
					view->last_new_position_valid = true;
				}

				view->orphan_lifespan_ticks = 30 * TICKS_PER_SECOND;
			}
		}

		if (current_prop)
		{
			bool perceived = false;

			if (friend_actor_index == NONE)
			{
				perceived = true;
			}
			else if (friend_pref_index != NONE)
			{
				prop_ref_datum *friend_prop = prop_ref_get(friend_pref_index);
				prop_view *friend_view = prop_view_get(friend_prop);

				if (friend_view && friend_view->visibility >= _actor_perception_full)
				{
					perceived = true;
				}
			}

			if (perceived && view)
			{
				view->last_perceived_time = game_time_get();
			}

			if (view)
			{
				view->unopposable_enemy = actor_compute_prop_unopposable(actor_index, pref_index);
				view->target_weight = actor_compute_prop_target_weight(actor_index, pref_index);
			}
		}
	}

exit:
	profile_exit(profile_section_ai_prop_perceive);

	return created_new_orphan;
}

void actor_perception_forget_recent_damage(long actor_index)
{
	actor_prop_ref_iterator iterator;
	prop_ref_datum *pref;

	actor_prop_ref_iterator_new(&iterator, actor_index);
	while ((pref = actor_prop_ref_iterator_next(&iterator)) != NULL)
	{
		prop_view *view = prop_view_get(iterator.index);

		if (view)
		{
			view->currently_damaging_me = false;
			view->ticks_since_damage = NONE;
		}
	}
}

void actor_perception_retreat_successful(long actor_index)
{
	actor_prop_ref_iterator iterator;
	prop_ref_datum *pref;

	actor_prop_ref_iterator_new(&iterator, actor_index);
	while ((pref = actor_prop_ref_iterator_next(&iterator)) != NULL)
	{
		prop_view *view = prop_view_get(pref);

		if (view)
		{
			view->unopposable_trigger_hysteresis = 0;
			view->unopposable_trigger_threshold = 0;
			view->unopposable_trigger_timer = 0;
		}
	}
}

void actor_perception_unreachable(long actor_index, long pref_index, bool unreachable)
{
	prop_ref_datum *pref = prop_ref_get(pref_index);
	prop_view *view = prop_view_get(pref);

	if (view)
	{
		if (unreachable)
		{
			if (!view->unreachable_ticks)
			{
				view->unreachable_ticks = 1;
			}
			view->last_unreachable_time = game_time_get();
		}
		else
		{
			view->unreachable_ticks = 0;
			view->last_unreachable_time = NONE;
		}
		view->unopposable_enemy = actor_compute_prop_unopposable(actor_index, pref_index);
		view->target_weight = actor_compute_prop_target_weight(actor_index, pref_index);
	}
}

void actor_perception_tried_to_uncover(long actor_index, long prop_index)
{
	if (prop_index != NONE)
	{
		prop_view_get(prop_index)->tried_to_uncover = true;
	}
}

void actor_perception_tried_to_search(long actor_index, long prop_index)
{
	if (prop_index != NONE)
	{
		prop_view_get(prop_index)->tried_to_search = true;
	}
}

void actor_perception_abandoned_search(long actor_index, long prop_index)
{
	if (prop_index == NONE)
	{
		actor_datum *actor = actor_get(actor_index);

		actor->firing_positions.pursuit_positions_count = 0;
		actor->firing_positions.pursuit_communicated_lost_contact = false;
	}
	else
	{
		prop_view *view = prop_view_get(prop_index);

		if (view)
		{
			if (prop_ref_get(prop_index)->status == _prop_status_orphan)
			{
				view->orphan_inspected = true;
			}
			view->abandoned_search = true;
		}
	}
}

bool actor_compute_prop_unopposable(long actor_index, long prop_index)
{
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *pref = prop_ref_get(prop_index);
	prop_state *state = prop_state_get(pref);
	prop_view *view = prop_view_get(pref);
	bool unopposable = false;

	if (pref->status >= _prop_status_acknowledged &&
		view &&
		prop_get(pref->prop_index)->enemy &&
		!state->dead)
	{
		if (view->unreachable_ticks)
		{
			unopposable = true;
		}
		else if (pref->type == _actor_mounted_weapon)
		{
			unopposable = true;
		}
	}

	if (view && view->unopposable_enemy && !unopposable)
	{
		view->unopposable_trigger_hysteresis = 0;
		view->unopposable_trigger_threshold = 0;
		view->unopposable_trigger_timer = 0;
		view->unopposable_enemy = unopposable;
	}

	if (pref->status >= _prop_status_acknowledged &&
		!unopposable &&
		actor->emotions.unopposable_retreat_timer > 0 &&
		actor->emotions.unopposable_retreat_prop_index == prop_index)
	{
		actor->emotions.unopposable_retreat_timer = 0;
		actor->emotions.unopposable_retreat_prop_index = NONE;
	}

	return unopposable;
}

real actor_compute_prop_target_weight(long actor_index, long pref_index)
{
	real weight;
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *pref = prop_ref_get(pref_index);
	prop_datum *cprop = prop_get(pref->prop_index);
	prop_state *state = prop_state_get(pref);
	prop_view *view = prop_view_get(pref);

	if (cprop->ignore ||
		!cprop->enemy ||
		pref->status <= _prop_status_unacknowledged ||
		(state->dead && state->dead_ticks >= 5 * TICKS_PER_SECOND) ||
		object_get(pref->object_index)->object.type == _actor_mounted_weapon ||
		(pref->type != _prop_type_enemy && pref->type != _prop_type_enemy_body))
	{
		weight = 0.0f;
	}
	else
	{
		short status = 0;
		short distance_weight = 0;
		short current_target_weight = 0;
		short preferred_target_bonus = 0;
		short scariness_weight = 0;
		real distance_bonus = 0.0f;

		if (actor->meta.swarm)
		{
			distance_weight = 0;
		}
		else if (view)
		{
			if (view->unreachable_ticks > 0)
			{
				distance_weight = 0;
			}
			else if (!actor_has_ranged_weapon(actor_index))
			{
				real melee_range = 1.5f;

				if (pref->distance < 1.0f && !(pref->status == _prop_status_orphan && view->orphan_inspected))
				{
					distance_weight = 5;
				}
				else if (state->vehicle_index != NONE)
				{
					distance_weight = 0;
				}
				else if (state->flying && false)
				{
					distance_weight = 0;
				}
				else if (state->underwater != actor->input.underwater)
				{
					distance_weight = 1;
				}
				else if (pref->distance < melee_range)
				{
					distance_weight = 3;
				}
				else
				{
					distance_weight = 2;
				}
			}
			else
			{
				weapon_definition *weapon_definition = actor_get_weapon_definition(actor_index);
				character_weapon_properties *weapon_properties = actor_weapon_properties_get(actor_index);

				if (weapon_definition && pref->distance < weapon_definition->weapon.ai_minimum_target_range)
				{
					distance_weight = 2;
				}
				else if (state->underwater != actor->input.underwater)
				{
					distance_weight = 2;
				}
				else if (pref->distance < 1.0f && !(pref->status == _prop_status_orphan && view->orphan_inspected))
				{
					distance_weight = 5;
				}
				else if (weapon_properties && pref->distance < weapon_properties->normal_combat_range_upper_bound)
				{
					distance_weight = 3;
				}
				else if (weapon_properties && pref->distance < weapon_properties->maximum_firing_range)
				{
					distance_weight = 2;
				}
				else
				{
					distance_weight = 1;
				}
			}
		}

		if (state->dead)
		{
			status = 1;
		}
		else if (view && !actor->meta.swarm && view->currently_damaging_me && !view->unreachable_ticks)
		{
			status = 6;
		}
		else if (pref->status >= _prop_status_acknowledged)
		{
			if (actor->meta.swarm)
			{
				status = 4;
			}
			else if (view && view->unreachable_ticks > 0)
			{
				status = 3;
			}
			else if (view && (view->line_of_sight == _ai_line_of_sight_clear || view->line_of_sight == _ai_line_of_sight_occluded))
			{
				if (state->shooting && view->quantized_facing <= _prop_facing_nearby)
				{
					status = 5;
				}
				else
				{
					status = 4;
				}
			}
			else
			{
				status = 3;
			}
		}
		else
		{
			match_assert(THIS_FILE, 3263, prop_orphaned(pref));

			if (pref->status == _prop_status_orphan && !view->orphan_inspected)
			{
				status = 2;
			}
			else
			{
				status = 1;
			}
		}

		if (actor->target.target_prop_index == NONE)
		{
			if (cprop->player || pref_index == actor->meta.interesting_orphan_index)
			{
				distance_bonus += 3.0f;
			}
		}
		else if (pref_index == actor->target.target_prop_index && actor->state.combat_status >= _actor_combat_status_definite)
		{
			current_target_weight = 1;
		}

		if (state->preferred_target)
		{
			preferred_target_bonus = 2;
		}

		if (view)
		{
			scariness_weight = (short)(view->scariness * 0.3);
		}

		distance_bonus += 5.0f / (0.1f * pref->distance + 1.0f);
		weight = (distance_weight + status + current_target_weight + preferred_target_bonus) * 10.0f + distance_bonus + scariness_weight;
	}

	return weight;
}

void actor_situation_update_target_status(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	unit_datum *unit = unit_get(actor->meta.unit_index);

	if (actor->target.target_prop_index == NONE)
	{
		actor->target.target_really_alive = false;
	}
	else
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);

		if (pref->status >= _prop_status_acknowledged)
		{
			actor->target.target_really_alive = !prop_state_get(pref)->dead;
		}
		else
		{
			actor->target.target_really_alive = !TEST_FLAG(unit->object.damage_flags, _object_dead_bit);
		}
	}
}

void actor_situation_combat_status_update(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	short new_combat_status = _actor_combat_status_idle;
	short perception_combat_status = global_combat_status_table[actor->situation.highest_prop_class];
	short clump_combat_status = _actor_combat_status_idle;

	if (actor->meta.clump_index != NONE)
	{
		clump_datum *clump = clump_get(actor->meta.clump_index);

		clump_combat_status = global_clump_state_combat_status_mapping[clump->behavior_state];
	}

	new_combat_status = MAX(perception_combat_status, clump_combat_status);

	if (new_combat_status < _actor_combat_status_active)
	{
		if (actor->state.combat_status > _actor_combat_status_active)
		{
			actor->state.combat_status = _actor_combat_status_active;
			actor->state.combat_status_timer = 0;
		}

		if (actor->meta.squad_index != NONE)
		{
			squad_datum *squad = squad_get(actor->meta.squad_index);
			orders_definition *orders = squad_get_orders(squad);

			if (orders && new_combat_status < orders->force_combat_status - 1)
			{
				new_combat_status = orders->force_combat_status - 1;
			}
		}

		style_definition *style = actor_get_style(actor_index);

		if (style)
		{
			short style_status = global_style_status_mapping[style->status_decay_option];

			if (actor->state.combat_status >= style_status && new_combat_status < style_status)
			{
				new_combat_status = style_status;
			}
		}

		if (actor->commands.first_command_script_index != NONE)
		{
			command_script_datum *cs = command_script_get(actor->commands.first_command_script_index);

			if (cs->forced_combat_status > 0 && new_combat_status < cs->forced_combat_status - 1)
			{
				new_combat_status = cs->forced_combat_status - 1;
			}
		}

		if (new_combat_status < actor->state.combat_status)
		{
			short ticks = actor->state.combat_status_timer;

			switch (actor->state.combat_status)
			{
			case _actor_combat_status_active:
				if (ticks >= 5 * TICKS_PER_SECOND)
				{
					new_combat_status = _actor_combat_status_alert;
					ticks = 0;
				}
				else
				{
					break;
				}

			case _actor_combat_status_alert:
				if (ticks >= 15 * TICKS_PER_SECOND)
				{
					new_combat_status = _actor_combat_status_idle;
					ticks = 0;
				}
				break;
			}
		}
	}

	if (actor->state.combat_status != new_combat_status)
	{
		actor->state.combat_status_timer = 0;
		actor->state.combat_status = new_combat_status;
	}
	else
	{
		actor->state.combat_status_timer++;
	}

	if (actor->state.combat_status >= _actor_combat_status_visible)
	{
		actor->state.had_visible_enemy = true;
	}
}

void actor_situation_update(long actor_index)
{
	actor_prop_ref_iterator iterator;
	prop_ref_datum *pref;
	actor_datum *actor = actor_get(actor_index);
	long best_target_prop_index = NONE;
	real best_target_weight = 0.0f;
	short highest_pclass = _prop_class_none;

	csmemset(&actor->situation, 0, sizeof(actor->situation));

	actor_prop_ref_iterator_new(&iterator, actor_index);
	while ((pref = actor_prop_ref_iterator_next(&iterator)) != NULL)
	{
		prop_view *view = prop_view_get(pref);
		prop_state *state = prop_state_get(pref);

		if (pref->status >= _prop_status_acknowledged && view && !prop_state_get(pref)->dead)
		{
			if (prop_get(pref->prop_index)->enemy)
			{
				short pclass = set_prop_class(pref);

				if (pclass > highest_pclass)
				{
					highest_pclass = pclass;
				}

				prop_datum *cprop = prop_get(pref->prop_index);

				set_awareness(pref, view);
				set_scariness(actor_index, pref, cprop, view);

				if (view->visibility >= _actor_perception_full)
				{
					actor->situation.visible_enemies += 1;
				}
				actor->situation.known_enemies++;
			}
			else
			{
				unit_datum *unit = unit_get(pref->object_index);
				actor_datum *friend_actor = unit->unit.actor_index == NONE ? NULL : actor_get(unit->unit.actor_index);
				short actor_type = unit->unit.player_index != NONE ? _actor_player : (friend_actor ? friend_actor->meta.type : _actor_none);
				bool near_friend = false;
				bool friend_los = false;
				bool very_close_friend = false;

				match_assert(THIS_FILE, 3509, (actor_type >= 0) && (actor_type < NUMBER_OF_ACTOR_TYPES));

				if (view && pref->distance < 8.0f)
				{
					near_friend = true;
				}
				else if (state->fighting && friend_actor && actor->target.target_prop_index != NONE && friend_actor->target.target_prop_index != NONE)
				{
					prop_ref_datum *my_target_prop_ref = prop_ref_get(actor->target.target_prop_index);
					prop_ref_datum *friend_target_prop_ref = prop_ref_get(friend_actor->target.target_prop_index);

					if (my_target_prop_ref->object_index == friend_target_prop_ref->object_index)
					{
						near_friend = true;
					}
				}

				if ((view && view->line_of_sight == _ai_line_of_sight_clear) || view->line_of_sight == _ai_line_of_sight_occluded)
				{
					friend_los = true;
					very_close_friend = pref->distance < 3.0f;
				}

				if (near_friend)
				{
					actor->situation.area_friends += 1;
				}
				if (very_close_friend)
				{
					actor->situation.close_friends += 1;
				}
			}
		}

		if (view && view->target_weight > best_target_weight)
		{
			best_target_prop_index = iterator.index;
			best_target_weight = view->target_weight;
		}
	}

	actor->situation.highest_prop_class = highest_pclass;

	if (best_target_prop_index != actor->target.target_prop_index)
	{
		actor_perception_set_target(actor_index, best_target_prop_index);
	}

	actor_situation_update_target_status(actor_index);
	actor_situation_combat_status_update(actor_index);
}

short set_prop_class(prop_ref_datum *pref)
{
	short prop_class;
	prop_view *view = prop_view_get(pref);

	match_assert(THIS_FILE, 3583, pref_enemy(pref));

	if (!pref->status)
	{
		prop_class = _prop_class_none;
	}
	else if (prop_state_get(pref)->dead)
	{
		prop_class = _prop_class_dead_enemy;
	}
	else if (view->currently_damaging_me)
	{
		prop_class = _prop_class_damaging_enemy;
	}
	else if (pref->status >= _prop_status_acknowledged && pref->status <= _prop_status_becoming_orphaned)
	{
		prop_class = _prop_class_visible_enemy;
		if (view && view->visibility >= _actor_perception_partial)
		{
			if (pref->distance < 1.0f)
			{
				prop_class = _prop_class_very_close_enemy;
			}
			else if (pref->distance < 12.0f)
			{
				prop_class = _prop_class_nearby_enemy;
				if (view->quantized_facing <= _prop_facing_central)
				{
					prop_class = _prop_class_potentially_dangerous_enemy;
					if (prop_state_get(pref)->shooting)
					{
						prop_class = _prop_class_dangerous_enemy;
						if (view->quantized_facing <= _prop_facing_nearby)
						{
							prop_class = _prop_class_attacking_enemy;
						}
					}
				}
			}
		}
	}
	else if (pref->status >= _prop_status_orphan)
	{
		prop_view *view = prop_view_get(pref);

		match_assert(THIS_FILE, 3620, view);

		if (view->orphan_inspected)
		{
			if (view->abandoned_search)
			{
				prop_class = _prop_class_disregarded_orphan;
			}
			else
			{
				prop_class = _prop_class_inspected_orphan;
			}
		}
		else if (game_time_get() - view->last_perceived_time < TICKS_PER_SECOND && view->prop_class >= _prop_class_certain_orphan)
		{
			prop_class = _prop_class_certain_orphan;
		}
		else
		{
			prop_class = _prop_class_uninspected_orphan;
		}
	}

	if (view)
	{
		view->prop_class = prop_class;
	}

	return prop_class;
}

void set_awareness(prop_ref_datum *pref, prop_view *view)
{
	real target_awareness;

	match_assert(THIS_FILE, 3649, view != NULL);

	if (view->awareness_of_me > 1.0f)
	{
		view->awareness_of_me = 1.0f;
	}

	if (view->currently_damaging_me)
	{
		target_awareness = 1.0f;
	}
	else if (view->visibility >= _actor_perception_full)
	{
		if (view->quantized_facing == _prop_facing_behind)
		{
			target_awareness = 0.0f;
		}
		else if (view->quantized_facing == _prop_facing_peripheral)
		{
			target_awareness = 0.3f;
		}
		else if (view->quantized_facing == _prop_facing_central)
		{
			target_awareness = 0.6f;
		}
		else
		{
			target_awareness = 0.8f;
		}
	}
	else
	{
		target_awareness = 0.0f;
	}

	if (target_awareness >= view->awareness_of_me)
	{
		view->awareness_of_me = target_awareness;
	}
	else
	{
		view->awareness_of_me = 0.995f * view->awareness_of_me + (1.0f - 0.995f) * target_awareness;
	}
}

real actor_get_inherent_scariness(long object_index)
{
	real scariness = 0.0f;
	unit_datum *unit = unit_try_and_get(object_index);

	if (unit && unit->unit.actor_index != NONE)
	{
		actor_datum *actor = actor_get(unit->unit.actor_index);
		character_general_properties *general_properties = character_definition_general_properties_get(actor->meta.character_definition_index);

		scariness += general_properties->scariness;

		if (actor->input.vehicle_index != NONE)
		{
			vehicle_datum *vehicle = vehicle_get(actor->input.vehicle_index);
			vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
			short seat_index = unit->unit.parent_seat_index;

			if (seat_index != NONE)
			{
				unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&vehicle_definition->unit.seats, seat_index, unit_seat);

				scariness += seat->scariness;
			}
		}

		weapon_definition *weapon_definition = actor_get_weapon_definition(unit->unit.actor_index);

		if (weapon_definition)
		{
			scariness += weapon_definition->weapon.scariness;
		}
	}

	return scariness;
}

void set_scariness(long actor_index, prop_ref_datum const *pref, prop_datum const *cprop, prop_view *view)
{
	real target_scariness;
	actor_datum *actor;

	match_assert(THIS_FILE, 3727, view!= NULL);
	match_assert(THIS_FILE, 3728, cprop != NULL);

	target_scariness = 0.0f;
	if (cprop->actor_index != NONE)
	{
		actor_datum *other_actor = actor_get(cprop->actor_index);

		target_scariness = other_actor->input.scariness;
	}
	else
	{
		target_scariness = actor_get_inherent_scariness(pref->object_index);
	}

	actor = actor_get(actor_index);
	view->scariness = target_scariness - actor->input.scariness;
}

void actor_perception_set_target(long actor_index, long best_target_prop_index)
{
	actor_datum *actor = actor_get(actor_index);
	long old_target_prop_index = actor->target.target_prop_index;

	actor->target.target_prop_index = best_target_prop_index;

	if (old_target_prop_index != NONE)
	{
		prop_ref_datum *old_pref = prop_ref_get(old_target_prop_index);
		prop_view *old_view = prop_view_get(old_pref);

		if (old_view)
		{
			old_view->target_weight = actor_compute_prop_target_weight(actor_index, old_target_prop_index);
		}
	}

	if (best_target_prop_index != NONE)
	{
		prop_ref_datum *new_pref = prop_ref_get(best_target_prop_index);
		prop_view *new_view = prop_view_get(new_pref);

		if (new_view)
		{
			new_view->target_weight = actor_compute_prop_target_weight(actor_index, actor->target.target_prop_index);
		}
	}
}

bool actor_situation_try_new_target(long actor_index, long prop_index)
{
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *new_pref = prop_ref_get(prop_index);
	prop_ref_datum *target_pref = actor->target.target_prop_index == NONE ? NULL : prop_ref_get(actor->target.target_prop_index);
	bool changed_target = false;
	prop_view *view = prop_view_get(new_pref);

	if (view)
	{
		view->target_weight = actor_compute_prop_target_weight(actor_index, prop_index);
		if (view->target_weight > 0.0f)
		{
			match_assert(THIS_FILE, 3804, pref_enemy(new_pref));

			if (!target_pref || pref_target_weight(target_pref) <= view->target_weight)
			{
				actor_perception_set_target(actor_index, prop_index);
				actor_situation_update_target_status(actor_index);
				changed_target = true;
			}
		}
	}

	return changed_target;
}

bool actor_perception_friend_prop_is_attacking(long actor_index, long friend_prop_index, real_vector3d *attack_vector)
{
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *friend_pref = prop_ref_get(friend_prop_index);
	bool attacking = false;
	prop_datum *friend_prop = prop_get(friend_pref->prop_index);
	prop_state *state = prop_state_get(friend_pref);

	match_assert(THIS_FILE, 3830, prop_acknowledged(friend_pref) && !pref_enemy(friend_pref) && !pref_dead(friend_pref));

	if (friend_prop->swarm)
	{
		attacking = false;
	}
	else if (friend_prop->player)
	{
		attacking = state->shooting;
		unit_get_aiming_vector(friend_pref->object_index, attack_vector);

		if (!attacking && actor->situation.known_enemies > 0)
		{
			actor_prop_ref_iterator enemy_iterator;
			prop_ref_datum *enemy_pref;

			actor_prop_ref_iterator_new(&enemy_iterator, actor_index);
			while ((enemy_pref = actor_prop_ref_iterator_next(&enemy_iterator)) != NULL)
			{
				if (enemy_pref->status >= _prop_status_acknowledged && prop_get(enemy_pref->prop_index)->enemy)
				{
					real_vector3d vector_from_friend_to_enemy;

					/* an original bug: the second point should be the position of the enemy, so that the vector is always zero */
					vector_from_points3d(&state->body_position, &state->body_position, &vector_from_friend_to_enemy);
					if (normalize3d(&vector_from_friend_to_enemy) > 0.0f && dot_product3d(attack_vector, &vector_from_friend_to_enemy) > 0.5f)
					{
						attacking = true;
						break;
					}
				}
			}
		}
	}
	else if (friend_prop->actor_index != NONE)
	{
		attacking = actor_attacking_target(friend_prop->actor_index, attack_vector);
	}

	return attacking;
}

short actor_perception_aiming_vector_test_blockage(real_point3d const *source_position, real_vector3d const *source_vector, real_point3d const *friend_position, real_vector3d *friend_direction_to_aiming_vector)
{
	short occlusion = _actor_aiming_clear;
	real_vector2d source_planar_direction = *(real_vector2d *)source_vector;

	if (normalize2d(&source_planar_direction) > 0.0f)
	{
		real_vector3d friend_vector;
		real planar_dist_to_friend;
		real t_to_friend;

		vector_from_points3d(source_position, friend_position, &friend_vector);
		planar_dist_to_friend = magnitude2d((real_vector2d *)&friend_vector);
		t_to_friend = dot_product2d((real_vector2d *)&friend_vector, &source_planar_direction);
		if (t_to_friend > 0.8660254f * planar_dist_to_friend)
		{
			real_vector3d friend_perpendicular_vector;

			point_from_line3d((real_point3d *)&friend_vector, source_vector, -t_to_friend, (real_point3d *)&friend_perpendicular_vector);
			if (friend_direction_to_aiming_vector)
			{
				negate_vector3d(&friend_perpendicular_vector, friend_direction_to_aiming_vector);
			}

			if (friend_perpendicular_vector.k > -0.5f && friend_perpendicular_vector.k < 0.9f)
			{
				occlusion = _actor_aiming_blocked;
			}
			else if (friend_perpendicular_vector.k > -0.8f && friend_perpendicular_vector.k < 1.2f)
			{
				occlusion = _actor_aiming_occluded;
			}
			else
			{
				occlusion = _actor_aiming_clear;
			}

			if (occlusion > _actor_aiming_clear)
			{
				real distance_squared = magnitude_squared2d((real_vector2d *)&friend_perpendicular_vector);

				if (distance_squared < 0.36f)
				{
				}
				else if (distance_squared < 1.21f)
				{
					occlusion = _actor_aiming_occluded;
				}
				else
				{
					occlusion = _actor_aiming_clear;
				}
			}
		}
	}

	return occlusion;
}

void actor_emotion_update(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	short threat_level = actor->situation.highest_prop_class;
	real fear_approach_fraction;

	actor->emotions.instantaneous_danger = 0.0f;

	s_game_globals *game_globals_data = scenario_get_game_globals();

	if (game_globals_data && game_globals_data->ai_globals.count > 0)
	{
		s_ai_globals_definition *ai_globals_definition = TAG_BLOCK_GET_ELEMENT(&game_globals_data->ai_globals, 0, s_ai_globals_definition);

		if (threat_level >= _prop_class_damaging_enemy)
		{
			if (actor->input.recent_body_damage > 0.0f)
			{
				actor->emotions.instantaneous_danger = ai_globals_definition->danger_body_damage;
			}
			else
			{
				actor->emotions.instantaneous_danger = ai_globals_definition->danger_shield_damage;
			}
		}
		else if (threat_level >= _prop_class_very_close_enemy)
		{
			actor->emotions.instantaneous_danger = ai_globals_definition->danger_extremely_close;
		}
		else if (threat_level >= _prop_class_attacking_enemy)
		{
			actor->emotions.instantaneous_danger = ai_globals_definition->danger_shooting_at;
		}
		else if (threat_level >= _prop_class_dangerous_enemy)
		{
			actor->emotions.instantaneous_danger = ai_globals_definition->danger_shooting_near;
		}
		else if (threat_level >= _prop_class_potentially_dangerous_enemy)
		{
			actor->emotions.instantaneous_danger = ai_globals_definition->danger_broadly_facing;
		}
		else
		{
			actor->emotions.instantaneous_danger = 0.0f;
		}
	}

	if (actor->emotions.instantaneous_danger > actor->emotions.perceived_danger)
	{
		fear_approach_fraction = exp(-0.6931472f / (TICKS_PER_SECOND / 4));
	}
	else
	{
		fear_approach_fraction = exp(-0.6931472f / TICKS_PER_SECOND);
	}
	actor->emotions.perceived_danger += (1.0f - fear_approach_fraction) * (actor->emotions.instantaneous_danger - actor->emotions.perceived_danger);

	if (actor->input.vehicle_index != NONE || actor->state.combat_status < _actor_combat_status_definite)
	{
		actor->emotions.crouch_blocking_line_of_fire = false;
		actor->emotions.crouch_blocking_player_line_of_fire = false;
		actor->emotions.crouch_friends_in_line_of_fire = false;
		actor->emotions.moving_into_player_line_of_fire = false;
	}
	else
	{
		actor_prop_ref_iterator iterator;
		prop_ref_datum *pref;
		real_vector3d attack_vector;
		bool attacking;

		actor->emotions.crouch_blocking_line_of_fire = false;
		actor->emotions.crouch_blocking_player_line_of_fire = false;
		actor->emotions.crouch_friends_in_line_of_fire = false;
		actor->emotions.moving_into_player_line_of_fire = false;

		attacking = target_get_prop_class(actor) > _prop_class_visible_enemy;
		if (attacking)
		{
			prop_view *target_view = prop_view_get(actor->target.target_prop_index);

			if (target_view)
			{
				attack_vector = target_view->actor_to_prop;
			}
		}

		actor_prop_ref_iterator_new(&iterator, actor_index);
		while ((pref = actor_prop_ref_iterator_next(&iterator)) != NULL)
		{
			prop_state *state = prop_state_get(pref);

			if (pref->status >= _prop_status_acknowledged &&
				!prop_get(pref->prop_index)->enemy &&
				!prop_state_get(pref)->dead &&
				!prop_get(pref->prop_index)->swarm &&
				(prop_get(pref->prop_index)->player || state->vehicle_index == NONE))
			{
				real_vector3d friend_attack_vector;
				bool friend_attacking = actor_perception_friend_prop_is_attacking(actor_index, iterator.index, &friend_attack_vector);

				if (friend_attacking)
				{
					real_vector3d vector_to_line_of_fire = { 0.0f, 0.0f, 0.0f };
					short occlusion = actor_perception_aiming_vector_test_blockage(&state->body_position, &friend_attack_vector, &actor->input.position.body_position, &vector_to_line_of_fire);

					if (occlusion >= _actor_aiming_occluded)
					{
						actor->emotions.crouch_blocking_line_of_fire = true;
						if (prop_get(pref->prop_index)->player)
						{
							actor->emotions.crouch_blocking_player_line_of_fire = true;
						}
					}

					if (prop_get(pref->prop_index)->player && state->shooting)
					{
						if (magnitude_squared3d(&vector_to_line_of_fire) < 1.0f && (actor->control.moving || actor->emotions.moving_into_fire_timer > 0))
						{
							real_vector3d movement_direction = actor->control.moving_towards_vector;

							if (normalize3d(&movement_direction) > 0.0f)
							{
								real_point3d future_point;
								short future_occlusion;
								short combined_occlusion;

								point_from_line3d(&actor->input.position.body_position, &movement_direction, 0.4f, &future_point);
								future_occlusion = actor_perception_aiming_vector_test_blockage(&state->body_position, &friend_attack_vector, &future_point, NULL);
								combined_occlusion = MAX(future_occlusion, occlusion);
								if (combined_occlusion >= _actor_aiming_occluded)
								{
									real movement_towards_aiming_vector = dot_product3d(&movement_direction, &vector_to_line_of_fire);
									real dot_threshold = magnitude_squared3d(&vector_to_line_of_fire) < SQR(0.5f) ? 0.0f : 0.8660254f;

									if (movement_towards_aiming_vector > dot_threshold)
									{
										actor->emotions.moving_into_player_line_of_fire = true;
									}
								}
							}
						}
					}
				}

				if (attacking && actor_perception_aiming_vector_test_blockage(&actor->input.position.body_position, &attack_vector, &state->body_position, NULL) >= _actor_aiming_blocked)
				{
					actor->emotions.crouch_friends_in_line_of_fire = true;
				}
			}
		}
	}

	if (actor->emotions.moving_into_player_line_of_fire)
	{
		actor_discard_firing_position(actor_index, actor->firing_positions.current_position_index, true);
		actor->emotions.moving_into_fire_timer = 22;
	}
	else if (actor->emotions.moving_into_fire_timer > 0)
	{
		actor->emotions.moving_into_fire_timer -= 1;
	}

	actor_emotion_unopposable_retreat(actor_index);
	actor_action_handle_panic_from_surprise(actor_index);
	actor_action_handle_panic_from_damage(actor_index);
	actor_action_handle_panic_from_attached_projectiles(actor_index);
	actor_action_handle_panic_from_attached_melee_attackers(actor_index);
	actor_action_handle_panic_from_burning_to_death(actor_index);

	if (actor->state.combat_status >= _actor_combat_status_alert)
	{
		actor->state.mode = _actor_mode_combat;
	}
	else if (actor->state.combat_status >= _actor_combat_status_idle)
	{
		actor->state.mode = _actor_mode_alert;
	}
	else
	{
		actor->state.mode = _actor_mode_asleep;
	}
}

static void actor_emotion_unopposable_retreat(long actor_index)
{
}

void actor_berserk(long actor_index, bool berserk)
{
	actor_datum *actor = actor_get(actor_index);

	if (berserk != actor->emotions.berserk)
	{
		actor->emotions.berserk = berserk;
		actor->emotions.played_berserk_animation = false;

		if (actor->meta.swarm)
		{
			long unit_index = actor->meta.swarm_unit_index;

			while (unit_index != NONE)
			{
				unit_datum *unit = unit_get(unit_index);

				SET_FLAG(unit->object.damage_flags, _unit_ignore_hard_pings_bit, true);
				unit_index = unit->unit.swarm_next_unit_index;
			}
		}
		else
		{
			unit_datum *unit = unit_get(actor->meta.unit_index);

			SET_FLAG(unit->unit.flags, _unit_ignore_hard_pings_bit, berserk);
		}
	}
}

real get_awareness_delta(long actor_index, long prop_index, short perception)
{
	real awareness_delta = 0.0f;
	actor_datum *actor = actor_get(actor_index);
	character_perception_properties *perception_properties = character_definition_perception_properties_get(actor->meta.character_definition_index);
	short knowledge_type = actor_get_perception_knowledge(actor_index, prop_index);
	short acknowledgement_speed;

	match_assert(THIS_FILE, 4740, (knowledge_type >= 0) && (knowledge_type < NUMBER_OF_ACTOR_KNOWLEDGE_TYPES));
	match_assert(THIS_FILE, 4741, (perception >= 0) && (perception < NUMBER_OF_ACTOR_PERCEPTION_TYPES));

	acknowledgement_speed = global_acknowledgement_speeds[knowledge_type][perception];

	switch (acknowledgement_speed)
	{
	case _actor_acknowledgement_never:
		awareness_delta = 0.0f;
		break;

	case _actor_acknowledgement_non_combat:
		awareness_delta = perception_properties->runtime_awareness_delta_non_combat;
		break;

	case _actor_acknowledgement_guard:
		awareness_delta = perception_properties->runtime_awareness_delta_guard;
		break;

	case _actor_acknowledgement_combat:
		awareness_delta = perception_properties->runtime_awareness_delta_combat;
		break;

	case _actor_acknowledgement_instant:
		awareness_delta = 1.0f;
		break;

	default:
		match_unreachable(THIS_FILE, 4767);
	}

	actor_debug_info *actor_debug = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];
	prop_ref_datum *pref = prop_ref_get(prop_index);

	if (prop_get(pref->prop_index)->player && actor_debug->acknowledgement_player_current_state != acknowledgement_speed)
	{
		actor_debug->acknowledgement_player_current_state = acknowledgement_speed;
		if (ai_debug.print_acknowledgement)
		{
			char const *acknowledgement_names[NUMBER_OF_ACTOR_ACKNOWLEDGEMENT_SPEEDS] =
			{
				"never",
				"noncombat",
				"guard",
				"combat",
				"instant"
			};
			char const *knowledge_names[NUMBER_OF_ACTOR_KNOWLEDGE_TYPES] =
			{
				"noncombat",
				"guard",
				"searching",
				"definite"
			};
			char const *perception_names[NUMBER_OF_ACTOR_PERCEPTION_TYPES] =
			{
				"none",
				"partial",
				"full",
				"unmistakable"
			};
			char aibuf[256];

			ai_debug_describe_actor(actor_index, actor->meta.unit_index, true, aibuf, sizeof(aibuf));
			error(_error_silent, "%s: knowledge %s percep %s -> awareness %s", aibuf, knowledge_names[knowledge_type], perception_names[pref->perception], acknowledgement_names[acknowledgement_speed]);
			if (awareness_delta > 0.0f && awareness_delta < 1.0f)
			{
				error(_error_silent, "  awareness delta: %.2f (current awareness %.2f -> time %.2fsec)", awareness_delta, pref->awareness, (1.0f - pref->awareness) / (30.0f * awareness_delta));
			}
		}
	}

	return awareness_delta;
}

short target_get_prop_class(actor_datum *actor)
{
	long target_index = actor->target.target_prop_index;

	if (target_index != NONE)
	{
		prop_view *view = prop_view_get(target_index);

		if (view)
		{
			return view->prop_class;
		}
	}

	return _prop_class_none;
}

short target_get_last_visible_time(actor_datum *actor)
{
	long target_prop_index = actor->target.target_prop_index;

	if (target_prop_index != NONE)
	{
		prop_view *view = prop_view_get(target_prop_index);

		if (view)
		{
			return view->last_visible_time;
		}
	}

	return NONE;
}
