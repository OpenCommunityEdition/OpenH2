/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_firing_position.h"
#include "ai/actor_looking.h"
#include "ai/actor_moving.h"
#include "ai/actor_perception.h"
#include "ai/actor_stimulus.h"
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
#include "ai/cl_engine.h"
#include "ai/clump.h"
#include "ai/event_handling.h"
#include "ai/firing_positions.h"
#include "ai/pathfinding_utilities.h"
#include "ai/props.h"
#include "ai/sector_geometry.h"
#include "ai/squads.h"
#include "ai/styles.h"
#include "ai/swarms.h"
#include "cache/cache_files.h"
#include "creatures/creatures.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "ai/ai_debug.h"
#include "ai/ai_orders.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/players.h"
#include "items/projectile_definitions.h"
#include "items/projectiles.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "objects/objects.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "scenario/scenario_fog.h"
#include "structures/structure_audibility.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/unit_animation.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"

#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE "..\\ai\\actor_perception.cpp"

enum
{
	_actor_knowledge_none = 0,
	_actor_knowledge_combat,
	_actor_knowledge_alert,
	_actor_knowledge_unused,
	NUMBER_OF_ACTOR_KNOWLEDGE_TYPES
};

enum
{
	_actor_acknowledgement_never = 0,
	_actor_acknowledgement_slow,
	_actor_acknowledgement_default,
	_actor_acknowledgement_fast,
	_actor_acknowledgement_instant
};

enum
{
	k_max_trackable_props = 50,
	k_max_vehicle_seats = 64
};

/* ---------- macros */

#define command_script_get(index) (DATUM_GET(command_script_data, index, command_script_datum))
#define squad_get_absolute(index) (DATUM_GET_ABSOLUTE(squad_data, index, squad_datum))
#define prop_acknowledged_living(pref) ((pref)->status >= _prop_status_acknowledged && (pref)->status <= _prop_status_becoming_orphaned)
#define pref_enemy(pref) (PROP_GET((pref)->prop_index)->enemy)
#define pref_dead(pref) (prop_state_get(pref)->dead)

/* ---------- types */

struct trackable_prop
{
	long pref_index;
	short salience;
};

/* ---------- prototypes */

short prop_update_salience(prop_ref_datum *pref);
void actor_acknowledged_props_update(long actor_index);
static int __cdecl perception_qsort_compare_tracks(void const *p1, void const *p2);
void update_prop_timers(prop_ref_datum *pref);
void actor_visibility_test_frustum(long actor_index, real_vector3d *relative_position, real_vector3d *forward, real_vector3d *left, real_vector3d *up, real vision_distance, real perception_factor, real *full_vision_distance, real *partial_vision_distance);
static short facing_category(real_vector3d *actor_to_prop, real_vector3d *facing_vector, real distance);
static void actor_perception_player_state_refresh(long actor_index, long pref_index);
void prop_status_refresh(long actor_index, long pref_index, actor_position_data *sense_position, actor_position_data *target_data);
static void actor_perception_assess_projectile_danger(long actor_index, long pref_index);
static bool actor_perception_assess_vehicle_danger(long actor_index, long pref_index);
static bool destroyed_vehicle_is_dangerous(long object_index, short *ticks);
static bool actor_perception_assess_suicide_danger(long actor_index, long pref_index);
static void actor_perception_refresh_danger_zone(long actor_index);
long actor_perception_find_killer_prop_index(long actor_index, long killed_unit_index, bool skip_friendlies);
long actor_perception_find_recent_damaging_prop_ref_index(long actor_index, bool skip_friendlies);
void actor_situation_combat_status_update(long actor_index);
static void actor_target_update(long actor_index);
short set_prop_class(prop_ref_datum *pref);
void set_awareness(prop_ref_datum *pref, prop_view *view);
static bool unit_has_scary_weapon(long unit_index);
void set_scariness(long actor_index, prop_ref_datum const *pref, prop_datum const *cprop, prop_view *view);
bool actor_situation_try_new_target(long actor_index, long new_pref_index);
real get_awareness_delta(long actor_index, long prop_index, short perception);

/* ---------- globals */

static real const k_vehicle_interest_min_seconds = 2.0f;
static real const k_vehicle_interest_max_seconds = 4.0f;

static short const global_combat_status_table[NUMBER_OF_PROP_CLASSES] =
{
	_actor_combat_status_idle,
	_actor_combat_status_idle,
	_actor_combat_status_alert,
	_actor_combat_status_active,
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

static short const global_awareness_delta_table[NUMBER_OF_ACTOR_KNOWLEDGE_TYPES][NUMBER_OF_ACTOR_PERCEPTION_TYPES] =
{
	{ _actor_acknowledgement_never, _actor_acknowledgement_never, _actor_acknowledgement_slow, _actor_acknowledgement_fast },
	{ _actor_acknowledgement_never, _actor_acknowledgement_slow, _actor_acknowledgement_default, _actor_acknowledgement_fast },
	{ _actor_acknowledgement_never, _actor_acknowledgement_default, _actor_acknowledgement_fast, _actor_acknowledgement_instant },
	{ _actor_acknowledgement_never, _actor_acknowledgement_fast, _actor_acknowledgement_instant, _actor_acknowledgement_instant }
};

static real const k_prop_awareness_extreme = 1.0f;
static real const k_prop_awareness_high = 0.8f;
static real const k_prop_awareness_moderate = 0.6f;
static real const k_prop_awareness_low = 0.3f;
static real const k_prop_awareness_none = 0.0f;
static real const k_clump_relevance_distance = 25.0f;

static profile_section ai_props_state_machine = { "ai_props_state_machine", NONE, true };
static profile_section ai_general_perception_update = { "ai_general_perception_update", NONE, true };
static profile_section ai_prop_acknowledged_props_update = { "ai_prop_acknowledged_props_update", NONE, true };
static profile_section ai_prop_actor_prop_state_refresh = { "ai_prop_actor_prop_state_refresh", NONE, true };
static profile_section ai_prop_status_refresh_los = { "ai_prop_status_refresh_los", NONE, true };
static profile_section ai_prop_status_refresh = { "ai_prop_status_refresh", NONE, true };
static profile_section ai_prop_target_weight = { "ai_prop_target_weight", NONE, true };

/* ---------- code */

void actor_perception_update(long actor_index)
{
	profile_enter(ai_general_perception_update);

	actor_datum *actor = actor_get(actor_index);
	short max_refresh_weight = 1;
	bool updated_one = false;

	if (actor->meta.perception_timeslice)
	{
		actor_acknowledged_props_update(actor_index);
	}

	actor_perception_refresh_danger_zone(actor_index);

	actor_prop_ref_iterator iterator;
	actor_prop_ref_iterator_new(&iterator, actor_index);
	prop_ref_datum *pref;

	while ((pref = actor_prop_ref_iterator_next(&iterator)) != NULL)
	{
		actor_position_data sense_position;
		actor_position_data prop_position_data;
		bool refresh_position = false;
		bool refresh_status = false;
		short previous_status = pref->status;

		match_assert(THIS_FILE, 182, pref->actor_index == actor_index);

		update_prop_timers(pref);

		if (!updated_one && pref->refresh_weight >= actor->meta.highest_prop_status_timer && actor->meta.allowed_to_refresh_status)
		{
			refresh_position = true;
			refresh_status = true;
			pref->refresh_weight = 0;
			updated_one = true;

#ifdef DEBUG
			if (ai_debug.debug_prop_refresh && ai_debug.selected_actor_index == actor_index)
			{
				ai_debug.refreshed_prop_index = iterator.index;
			}
#endif
		}
		else
		{
			pref->refresh_weight += global_prop_types[pref->type].refresh_weight;

			if (iterator.index == actor->target.target_prop_index)
			{
				pref->refresh_weight += 25;
			}
		}

		if (pref->refresh_weight > max_refresh_weight)
		{
			max_refresh_weight = pref->refresh_weight;
		}

		if (iterator.index == actor->target.target_prop_index)
		{
			pref->salience = 3;
			refresh_position = true;
		}

		if (refresh_position)
		{
			actor_perception_find_target_data(pref->object_index, &prop_position_data);

			if (actor_perception_find_sense_position(actor_index, &prop_position_data.body_position, &sense_position))
			{
				if (refresh_status && prop_should_refresh_status(pref))
				{
					prop_status_refresh(actor_index, iterator.index, &sense_position, &prop_position_data);
				}
			}
			else
			{
				refresh_position = false;
			}
		}

		profile_enter(ai_props_state_machine);

		switch (pref->status)
		{
		case _prop_status_unacknowledged:
			match_assert(THIS_FILE, 252, !tracking_prop_ref(pref));

			if (prop_acknowledged_once(pref))
			{
				prop_acknowledge(actor_index, iterator.index, 0);
				pref->awareness = 1.0f;
			}
			else if (pref->perception > _actor_perception_none)
			{
				real awareness_delta = get_awareness_delta(actor_index, iterator.index, pref->perception);
				pref->awareness += awareness_delta;

				if (pref->awareness >= 1.0f)
				{
					prop_acknowledge(actor_index, iterator.index, 0);

					if (pref->visibility < _actor_perception_partial && allow_orphanhood(pref))
					{
						prop_orphan(actor_index, iterator.index);
					}

					pref->awareness = 1.0f;
				}
			}
			else
			{
				pref->awareness = 0.0f;
			}
			break;

		case _prop_status_becoming_acknowledged:
			if (pref->visibility == _actor_perception_none)
			{
				prop_orphan(actor_index, iterator.index);
				pref->awareness = 0.0f;
			}
			else
			{
				real awareness_delta = get_awareness_delta(actor_index, iterator.index, pref->perception);
				pref->awareness += awareness_delta;

				if (pref->awareness >= 1.0f)
				{
					prop_acknowledge(actor_index, iterator.index, NONE);
				}
			}
			break;

		case _prop_status_becoming_orphaned:
			if (allow_orphanhood(pref))
			{
				if (pref->visibility > _actor_perception_none)
				{
					prop_acknowledge(actor_index, iterator.index, NONE);
				}
				else
				{
					prop_view *view = prop_view_get(pref);
					real_point3d origin;
					object_get_origin(pref->object_index, &origin);

					if (view == NULL || view->ticks_until_orphan == 0 || distance_squared2d((real_point2d *)&origin, (real_point2d *)&prop_state_get(pref)->body_position) > 1.0f)
					{
						prop_orphan(actor_index, iterator.index);
					}
				}
			}
			else
			{
				actor_flush_prop(actor_index, iterator.index);
				prop_unacknowledge(actor_index, iterator.index);
			}
			break;

		case _prop_status_acknowledged:
			if (pref->visibility == _actor_perception_none && prop_should_refresh_status(pref))
			{
				if (allow_orphanhood(pref))
				{
					prop_view *view = prop_view_get(pref);
					pref->status = _prop_status_becoming_orphaned;

					if (view != NULL)
					{
						view->ticks_until_orphan = (short)game_seconds_to_ticks_round(0.33f);
					}
				}
				else
				{
					prop_unacknowledge(actor_index, iterator.index);
				}
			}
			break;

		case _prop_status_orphan:
			if (allow_orphanhood(pref))
			{
				prop_view *view = prop_view_get(iterator.index);

				if (view != NULL && !view->orphan_inspected)
				{
					bool visible = false;
					real inspection_time = 1.5f;
					character_weapon_properties *current_weapon_properties = actor_weapon_properties_get(actor_index);

					if (current_weapon_properties != NULL && current_weapon_properties->weapon_bombardment_range > 0.0f)
					{
						inspection_time = 10.0f;
					}

					if (view->orphan_visibility >= _actor_perception_full)
					{
						visible = true;
					}

					if (visible)
					{
						view->orphan_inspection_ticks += 1;

						if (game_ticks_to_seconds((real)view->orphan_inspection_ticks) >= inspection_time)
						{
							view->orphan_inspected = true;
						}
					}
					else
					{
						view->orphan_inspection_ticks = 0;
					}
				}

				if (pref->visibility > _actor_perception_none)
				{
					pref->status = _prop_status_becoming_acknowledged;
					pref->awareness = 0.0f;
				}
				else if (view != NULL)
				{
					short decay_rate;

					if (iterator.index == actor->target.target_prop_index)
					{
						decay_rate = view->abandoned_search ? 2 : 0;
					}
					else
					{
						decay_rate = view->abandoned_search ? 3 : 1;
					}

					view->orphan_lifespan_ticks -= decay_rate;

					if (view->orphan_lifespan_ticks < 0)
					{
						actor_flush_prop(actor_index, iterator.index);
						prop_unacknowledge(actor_index, iterator.index);
					}
				}
			}
			else
			{
				actor_flush_prop(actor_index, iterator.index);
				prop_unacknowledge(actor_index, iterator.index);
			}
			break;
		}

		profile_exit(ai_props_state_machine);

		if (previous_status != pref->status)
		{
			prop_view *view = prop_view_get(pref);

			if (view != NULL)
			{
				view->target_weight = actor_compute_prop_target_weight(actor_index, iterator.index);
			}
		}

		if (refresh_position)
		{
			actor_prop_state_refresh(actor_index, iterator.index, &sense_position, &prop_position_data, false);
		}

		{
			prop_state *state = prop_state_get(iterator.index);

			if (state->needs_update && pref->status >= _prop_status_acknowledged)
			{
				stimuli_refresh(actor_index, iterator.index);
			}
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
	else if (actor->target.since_any_target_visible_timer != NONE)
	{
		actor->target.since_any_target_visible_timer++;
	}

	actor->meta.highest_prop_status_timer = max_refresh_weight;

	profile_exit(ai_general_perception_update);
}

short prop_update_salience(prop_ref_datum *pref)
{
	prop_datum *prop = PROP_GET(pref->prop_index);
	pref->salience = prop->importance;
	return pref->salience;
}

void actor_acknowledged_props_update(long actor_index)
{
	profile_enter(ai_prop_acknowledged_props_update);

	actor_prop_ref_iterator iterator;
	actor_datum *actor = actor_get(actor_index);
	trackable_prop possible_tracks[k_max_trackable_props];
	short trackable_prop_count = 0;
	short pref_count = 0;
	short possible_track_index = 0;
	prop_ref_datum *pref;
	bool attempted_cleanup = false;

	actor_prop_ref_iterator_new(&iterator, actor_index);
	object_marker_begin();

	for (short i = 0; i < MAXIMUM_TRACKED_PROPS_PER_ACTOR; i++)
	{
		long pref_index = actor->meta.tracks[i];

		if (pref_index != NONE)
		{
			pref = PROP_REF_TRY_AND_GET(pref_index);

			if (pref != NULL && tracking_prop_ref(pref))
			{
				match_assert(THIS_FILE, 541, prop_acknowledged(pref));

				object_mark(pref->object_index);
				short salience = prop_update_salience(pref);

				if (salience <= 0 || !track_prop_ref(pref))
				{
					prop_remove_tracking(actor_index, pref_index);
					match_assert(THIS_FILE, 549, actor->meta.tracks[i] == NONE);
				}
				else
				{
					match_assert(THIS_FILE, 553, tracking_prop_ref(pref));
					possible_tracks[trackable_prop_count].pref_index = pref_index;
					possible_tracks[trackable_prop_count].salience = salience;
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
		if (pref->status >= _prop_status_acknowledged && object_mark(pref->object_index))
		{
			short salience = prop_update_salience(pref);

			if (track_prop_ref(pref) && trackable_prop_count < k_max_trackable_props)
			{
				possible_tracks[trackable_prop_count].pref_index = iterator.index;
				possible_tracks[trackable_prop_count].salience = salience;
				trackable_prop_count++;
			}
		}
	}

	object_marker_end();

	if (trackable_prop_count > MAXIMUM_TRACKED_PROPS_PER_ACTOR)
	{
		qsort(possible_tracks, trackable_prop_count, sizeof(trackable_prop), perception_qsort_compare_tracks);
	}

	for (; pref_count < MAXIMUM_TRACKED_PROPS_PER_ACTOR && possible_track_index < trackable_prop_count; possible_track_index++)
	{
		long pref_index = possible_tracks[possible_track_index].pref_index;
		pref = PROP_REF_GET(pref_index);

		if (pref->tracking_index == NONE)
		{
			match_assert(THIS_FILE, 601, prop_acknowledged(pref));
			match_assert(THIS_FILE, 602, track_prop_ref(pref));

			pref->tracking_index = datum_new(tracking_data);

			if (pref->tracking_index == NONE && !attempted_cleanup)
			{
				if (tracking_data_cleanup())
				{
					pref->tracking_index = datum_new(tracking_data);
				}

				attempted_cleanup = true;
			}

			if (pref->tracking_index != NONE)
			{
				tracking_datum *tracking = TRACKING_GET(pref->tracking_index);
				prop_initialize_state(&tracking->state);
				prop_initialize_view(&tracking->view);

				actor_position_data prop_position_data;
				actor_position_data sense_position;
				actor_perception_find_target_data(pref->object_index, &prop_position_data);

				if (actor_perception_find_sense_position(actor_index, &prop_position_data.body_position, &sense_position))
				{
					actor_prop_state_refresh(actor_index, pref_index, &sense_position, &prop_position_data, false);
				}
			}
#ifdef DEBUG
			else if (ai_debug.naimad_spew)
			{
				error(_error_silent, "WARNING: Ran out of TRACKING_DATUMs! (tell damian)");
			}
#endif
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
		long pref_index = possible_tracks[possible_track_index].pref_index;
		pref = PROP_REF_GET(pref_index);

		if (pref->tracking_index != NONE)
		{
			prop_unacknowledge(actor_index, pref_index);
		}
	}

	profile_exit(ai_prop_acknowledged_props_update);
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

		if (pref->stimulus_decay_ticks == 0)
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

	if (view != NULL && view->ticks_since_damage != NONE)
	{
		view->ticks_since_damage += 1;

		if (game_ticks_to_seconds((real)view->ticks_since_damage) >= 1.5f)
		{
			view->currently_damaging_me = false;
			view->ticks_since_damage = NONE;
		}
	}

	if (view != NULL)
	{
		if (view->ticks_until_orphan > 0)
		{
			view->ticks_until_orphan -= 1;
		}

		if (pref->visibility >= _actor_perception_partial)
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

void actor_visibility_test_frustum(long actor_index, real_vector3d *relative_position, real_vector3d *forward, real_vector3d *left, real_vector3d *up, real vision_distance, real perception_factor, real *full_vision_distance, real *partial_vision_distance)
{
	real_vector3d head_relative_vector;
	head_relative_vector.i = dot_product3d(relative_position, forward);
	head_relative_vector.j = dot_product3d(relative_position, left);
	head_relative_vector.k = dot_product3d(relative_position, up);
	real horizontal_distance = magnitude2d((real_vector2d const *)&head_relative_vector);
	real vertical_angle = arctangent(head_relative_vector.k, horizontal_distance);

	if (vertical_angle > 30.0f * k_degrees_to_radians || vertical_angle < -(45.0f * k_degrees_to_radians))
	{
		*full_vision_distance = 0.0f;
		*partial_vision_distance = 0.0f;
	}
	else
	{
		real horizontal_angle = arctangent(head_relative_vector.j, head_relative_vector.i);
		actor_get_vision_distances(actor_index, vision_distance, perception_factor, fabs(horizontal_angle), full_vision_distance, partial_vision_distance);
	}
}

short actor_visibility_at_point(long actor_index, actor_position_data *sense_position, real_point3d const *position, real_point3d const *secondary_position, char lighting, short line_of_sight, bool use_frustum, bool store_debugging_information, short combat_knowledge_type, bool *out_of_range)
{
	short result = _actor_perception_none;

	if (line_of_sight == _ai_line_of_sight_clear || line_of_sight == _ai_line_of_sight_occluded)
	{
		actor_datum *actor = actor_get(actor_index);
		character_perception_properties *perception_properties = actor_perception_properties_get(actor_index);

		if (perception_properties != NULL)
		{
			real vision_distance = perception_properties->maximum_vision_distance;
			real_vector3d relative_position;
			vector_from_points3d(&sense_position->head_position, position, &relative_position);

			if (secondary_position != NULL && !actor->meta.swarm)
			{
				real_vector3d position_to_secondary_position;
				real t;
				vector_from_points3d(position, secondary_position, &position_to_secondary_position);

				if (magnitude_squared3d(&position_to_secondary_position) > SQR(0.05f))
				{
					real_plane3d horizontal_plane;
					plane3d_from_point_and_normal(&horizontal_plane, &sense_position->head_position, &actor->input.looking_up_vector);

					if (vector_plane_intersection(position, &position_to_secondary_position, &horizontal_plane, &t))
					{
						t = PIN(t, 0.0f, 1.0f);

						if (t > 0.0f)
						{
							real_point3d temp_position;
							point_from_line3d(position, &position_to_secondary_position, t, &temp_position);
							vector_from_points3d(&sense_position->head_position, &temp_position, &relative_position);
						}
					}
				}
			}

			real distance_squared = magnitude_squared3d(&relative_position);

			if (distance_squared < SQR(vision_distance))
			{
				real perception_multiplier = 1.0f;

				if (!TEST_BIT(perception_properties->flags, _character_perception_see_in_darkness_bit))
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

				real fog_density = scenario_get_fog_at_point(&sense_position->body_location, &sense_position->head_position, position);

				if (fog_density > 0.8f)
				{
					perception_multiplier = 0.0f;
				}
				else if (fog_density > 0.2f)
				{
					perception_multiplier *= (0.8f - fog_density) / 0.6f;
				}

				perception_multiplier = MAX(perception_multiplier, 0.15f);

#ifdef DEBUG
				actor_debug_info *actor_debug = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];

				if (store_debugging_information)
				{
					actor_debug->vision_last_time = game_time_get();
					actor_debug->vision_last_maximum_distance = vision_distance;
					actor_debug->vision_last_perception_factor = perception_multiplier;
				}
#endif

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
						actor_visibility_test_frustum(actor_index, &relative_position, &actor->input.looking_vector, &actor->input.looking_left_vector, &actor->input.looking_up_vector, vision_distance, perception_multiplier, &full_vision_distance, &partial_vision_distance);

						if (actor->input.root_vehicle_index != NONE)
						{
							unit_seat_source seat_array[k_max_vehicle_seats];
							short num_seats = 0;
							num_seats = unit_get_all_seats(actor->input.root_vehicle_index, seat_array, k_max_vehicle_seats);

							for (short seat_array_index = 0; seat_array_index < num_seats; seat_array_index++)
							{
								long child_unit_index = unit_seat_get_occupant(seat_array[seat_array_index].unit_index, seat_array[seat_array_index].seat_index);

								if (child_unit_index != NONE)
								{
									unit_datum *child_unit = unit_get(child_unit_index);

									if (child_unit->unit.player_index != NONE)
									{
										real_vector3d left;
										real_vector3d up;
										cross_product3d(global_up3d, &child_unit->unit.looking_vector, &left);
										normalize3d(&left);
										cross_product3d(&child_unit->unit.looking_vector, &left, &up);

										real temp_full_vision_distance;
										real temp_partial_vision_distance;
										actor_visibility_test_frustum(actor_index, &relative_position, &child_unit->unit.looking_vector, &left, &up, vision_distance, perception_multiplier, &temp_full_vision_distance, &temp_partial_vision_distance);

										if (temp_full_vision_distance > full_vision_distance)
										{
											full_vision_distance = temp_full_vision_distance;
										}

										if (temp_partial_vision_distance > partial_vision_distance)
										{
											partial_vision_distance = temp_partial_vision_distance;
										}
									}
								}
							}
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
				else if (out_of_range != NULL)
				{
					*out_of_range = true;
				}
			}
			else if (out_of_range != NULL)
			{
				*out_of_range = true;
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
	character_perception_properties *perception_properties = actor_perception_properties_get(actor_index);
	real full_distance = 0.0f;
	real partial_distance = 0.0f;

	if (perception_properties != NULL)
	{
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
					real angle_delta = perception_properties->maximum_vision_angle - central_partial_angle;

					if (angle_delta <= 0.0f)
					{
						partial_distance = peripheral_partial_distance;
					}
					else
					{
						real cone_falloff_amount = (horizontal_angle - central_partial_angle) / angle_delta;
						partial_distance = maximum_partial_distance * (1.0f - cone_falloff_amount) + peripheral_partial_distance * cone_falloff_amount;
					}
				}

				if (horizontal_angle < central_full_angle)
				{
					full_distance = maximum_full_distance;
				}
				else
				{
					real angle_delta = perception_properties->maximum_vision_angle - central_full_angle;

					if (angle_delta <= 0.0f)
					{
						full_distance = peripheral_full_distance;
					}
					else
					{
						real cone_falloff_amount = (horizontal_angle - central_full_angle) / angle_delta;
						full_distance = maximum_full_distance * (1.0f - cone_falloff_amount) + peripheral_full_distance * cone_falloff_amount;
					}
				}
			}
		}
	}

	*partial_distance_reference = partial_distance;
	*full_distance_reference = full_distance;
}

short actor_audibility_at_point(long actor_index, actor_position_data *sense_position, real_point3d const *position, location const *location, short sound_volume, real perception_factor, short line_of_sight)
{
	actor_datum *actor = actor_get(actor_index);
	character_perception_properties *perception_properties = actor_perception_properties_get(actor_index);
	short result = _actor_perception_none;

	if (perception_properties != NULL && sound_volume != _ai_sound_volume_silent && sense_position->body_location.cluster_index != NONE && location->cluster_index != NONE)
	{
		real perception_distance = perception_properties->hearing_distance;
		real propagation_distance = -1.0f;
		real final_distance = -1.0f;
		real_vector3d actor_to_position;

		vector_from_points3d(&sense_position->head_position, position, &actor_to_position);
		real distance_squared = magnitude_squared3d(&actor_to_position);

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

		if (distance_squared < SQR(perception_distance))
		{
			bool deafening = structure_get_cluster_ai_deafening(global_structure_bsp_get(), location->cluster_index, sense_position->body_location.cluster_index);

			if (!deafening)
			{
				propagation_distance = structure_get_cluster_distance(global_structure_bsp_get(), location->cluster_index, sense_position->body_location.cluster_index);
				final_distance = MAX(propagation_distance / 0.75f, square_root(distance_squared));

				if (final_distance < perception_distance)
				{
					result = sound_volume >= _ai_sound_volume_shout ? _actor_perception_unmistakable : _actor_perception_full;
				}
			}
		}

#ifdef DEBUG
		{
			actor_debug_info *actor_debug = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];
			actor_debug->audibility_valid = true;
			actor_debug->audibility_result = result;
			actor_debug->audibility_perception_distance = perception_distance;
			actor_debug->audibility_propagation_distance = propagation_distance;
			actor_debug->audibility_straight_distance = square_root(distance_squared);
			actor_debug->audibility_final_distance = final_distance;
		}
#endif
	}

	return result;
}

void actor_perception_find_target_data(long object_index, actor_position_data *target_data)
{
	object_datum *object = object_get(object_index);
	long parent_object_index = object_get_ultimate_parent(object_index);
	object_datum *parent_object = object_get(parent_object_index);

	object_get_origin(object_index, &target_data->body_position);
	target_data->velocity = parent_object->object.translational_velocity;
	target_data->body_location = parent_object->object.location;

	if (TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type()))
	{
		unit_get_head_position(object_index, &target_data->head_position);
	}
	else if (object->object.object_identifier.get_type() == _object_type_creature)
	{
		creature_get_head_position(object_index, &target_data->head_position);
	}
	else
	{
		target_data->head_position = target_data->body_position;
	}
}

bool actor_perception_find_sense_position(long actor_index, real_point3d const *position, actor_position_data *sense_position)
{
	actor_datum *actor = actor_get(actor_index);
	bool success = false;

	if (actor->meta.swarm && actor->meta.swarm_index != NONE)
	{
		success = swarm_perception_find_sense_position(actor->meta.swarm_index, position, sense_position);
	}
	else
	{
		*sense_position = actor->input.position;
		success = true;
	}

	return success;
}

void force_prop_position_refresh(long actor_index, long pref_index)
{
	actor_position_data sense_position;

	if (actor_perception_find_sense_position(actor_index, &prop_state_get(pref_index)->body_position, &sense_position))
	{
		actor_prop_state_refresh(actor_index, pref_index, &sense_position, NULL, true);
	}
}

void actor_prop_state_refresh(long actor_index, long pref_index, actor_position_data *sense_position, actor_position_data *target_data, bool forced_position_update)
{
	profile_enter(ai_prop_actor_prop_state_refresh);

	actor_datum *actor = actor_get(actor_index);

	if (actor->meta.active)
	{
		prop_ref_datum *pref = PROP_REF_GET(pref_index);
		object_datum *prop_object = object_get(pref->object_index);
		prop_datum *clump_prop = PROP_GET(pref->prop_index);
		unit_datum *prop_unit = NULL;
		prop_state *state = NULL;
		prop_view *view = NULL;
		tracking_datum *track = NULL;
		long current_time = game_time_get();
		bool update_state = false;

		if (TEST_BIT(_object_mask_unit, object_get(pref->object_index)->object.object_identifier.get_type()))
		{
			prop_unit = (unit_datum *)prop_object;
		}

		if ((pref->status >= _prop_status_acknowledged && pref->status <= _prop_status_becoming_orphaned)
			|| forced_position_update
			|| (pref->status >= _prop_status_acknowledged && pref->perception > _actor_perception_none))
		{
			update_state = true;
		}

		if (pref->status >= _prop_status_acknowledged && pref->status <= _prop_status_becoming_orphaned)
		{
			pref->type = clump_prop->type;
		}
		else if (pref->type != clump_prop->type && prop_unit != NULL && clump_prop->type == _prop_type_enemy_body)
		{
			if (game_ticks_to_seconds((real)(current_time - prop_unit->unit.time_of_death)) > 5.0f)
			{
				pref->type = clump_prop->type;
			}
		}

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

		if (state != NULL && update_state)
		{
			if (view != NULL && clump_prop->swarm && clump_prop->actor_index != NONE)
			{
				actor_datum *swarm_actor = actor_get(clump_prop->actor_index);
				long creature_index = swarm_perception_creature_from_swarm(swarm_actor->meta.swarm_index, sense_position, pref->object_index);

				if (creature_index != pref->object_index)
				{
					pref->object_index = creature_index;
				}
			}

			prop_state_refresh(state, pref->object_index, pref->stimulus, target_data);
		}

		prop_state *known_state = prop_state_get(pref);

		if (view != NULL)
		{
			vector_from_points3d(&sense_position->body_position, &known_state->body_position, &view->actor_to_prop);
			pref->distance = normalize3d(&view->actor_to_prop);

			if (pref->distance == 0.0f)
			{
				view->actor_to_prop = *global_forward3d;
			}

			if (view->last_unreachable_time != NONE && view->last_unreachable_time + game_seconds_to_ticks_round(5.0f) < current_time)
			{
				actor_perception_unreachable(actor_index, pref_index, false);
			}
		}
		else
		{
			pref->distance = distance3d(&sense_position->body_position, &known_state->body_position);
		}

		if (view != NULL && update_state)
		{
			{
				real_vector3d velocity;
				object_get_velocities(pref->object_index, &velocity, NULL);
				real speed = magnitude3d(&velocity);

				if (speed < 0.1f)
				{
					view->quantized_speed = _prop_speed_stopped;
				}
				else if (speed < 0.5f)
				{
					view->quantized_speed = _prop_speed_walking;
				}
				else if (speed < 1.0f)
				{
					view->quantized_speed = _prop_speed_running;
				}
				else
				{
					view->quantized_speed = _prop_speed_driving;
				}

				real closing_speed = -dot_product3d(&velocity, &view->actor_to_prop);

				if (closing_speed < -1.0f)
				{
					view->quantized_closing_speed = 0;
				}
				else if (closing_speed < -0.5f)
				{
					view->quantized_closing_speed = 1;
				}
				else if (closing_speed < -0.1f)
				{
					view->quantized_closing_speed = 2;
				}
				else if (closing_speed < 0.1f)
				{
					view->quantized_closing_speed = 3;
				}
				else if (closing_speed < 0.5f)
				{
					view->quantized_closing_speed = 4;
				}
				else if (closing_speed < 1.0f)
				{
					view->quantized_closing_speed = 5;
				}
				else
				{
					view->quantized_closing_speed = 6;
				}

				if (view->quantized_closing_speed < 4)
				{
					view->advancing = false;
					view->advancing_ticks = 0;
				}
				else
				{
					view->advancing_ticks++;

					if (view->advancing_ticks >= game_seconds_to_ticks_round(0.2f))
					{
						view->advancing_ticks = (short)game_seconds_integer_to_ticks(1);
						view->advancing = true;
					}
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

				if (prop_unit != NULL)
				{
					unit_get_aiming_vector(pref->object_index, &aiming_vector);
				}
				else
				{
					aiming_vector = prop_object->object.forward;
				}

				view->quantized_facing = (char)facing_category(&view->actor_to_prop, &aiming_vector, pref->distance);
			}
		}

		if (known_state->dangerous_vehicle_driver)
		{
			long vehicle_pref_index = prop_ref_get_by_object_index(actor_index, known_state->vehicle_index, false);

			if (vehicle_pref_index != NONE)
			{
				prop_ref_datum *vehicle_pref = PROP_REF_GET(vehicle_pref_index);
				real_point3d vehicle_position;
				object_get_origin(vehicle_pref->object_index, &vehicle_position);
				vehicle_pref->distance = distance3d(&sense_position->body_position, &vehicle_position);
				actor_perception_assess_vehicle_danger(actor_index, vehicle_pref_index);
			}
		}
		else if (prop_unit != NULL && (known_state->just_died || unit_animation_get_action_name(pref->object_index) == _string_id_melee))
		{
			actor_perception_assess_suicide_danger(actor_index, pref_index);
		}
		else if (pref->type == _prop_type_danger_zone)
		{
			actor_perception_assess_projectile_danger(actor_index, pref_index);
		}
		else if (pref->type == _prop_type_vehicle)
		{
			actor_perception_assess_vehicle_danger(actor_index, pref_index);
		}

		if (clump_prop->player)
		{
			actor_perception_player_state_refresh(actor_index, pref_index);
		}

		if (view != NULL)
		{
			view->target_weight = actor_compute_prop_target_weight(actor_index, pref_index);
		}
	}

	profile_exit(ai_prop_actor_prop_state_refresh);
}

static short facing_category(real_vector3d *actor_to_prop, real_vector3d *facing_vector, real distance)
{
	short result = _prop_facing_behind;
	real cosine_facing_angle = -dot_product3d(actor_to_prop, facing_vector);
	real aiming_towards_distance;

	if (cosine_facing_angle <= 0.0f)
	{
		aiming_towards_distance = k_real_max;
	}
	else if (cosine_facing_angle >= 1.0f)
	{
		aiming_towards_distance = 0.0f;
	}
	else
	{
		real sine_facing_angle = sqrt(1.0f - cosine_facing_angle * cosine_facing_angle);
		aiming_towards_distance = sine_facing_angle * distance;
	}

	if (cosine_facing_angle > 0.9925f || aiming_towards_distance < 0.5f)
	{
		result = _prop_facing_direct;
	}
	else if (cosine_facing_angle > 0.9063f || aiming_towards_distance < 1.5f)
	{
		result = _prop_facing_nearby;
	}
	else if (cosine_facing_angle > 0.5f)
	{
		result = _prop_facing_central;
	}
	else if (cosine_facing_angle > 0.0f)
	{
		result = _prop_facing_peripheral;
	}
	else
	{
		result = _prop_facing_behind;
	}

	return result;
}

static void actor_perception_player_state_refresh(long actor_index, long pref_index)
{
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *pref = PROP_REF_GET(pref_index);
	prop_datum *prop = PROP_GET(pref->prop_index);

	actor->memory.player_looking_at_me = false;

	if (!prop->enemy && pref->distance < 3.0f && pref->visibility >= _actor_perception_unmistakable)
	{
		match_assert(THIS_FILE, 1593, TEST_BIT(_object_mask_unit, object_get_type(pref->object_index)));

		real_point3d player_origin;
		object_get_origin(pref->object_index, &player_origin);
		real_vector3d aiming_vector;
		unit_get_aiming_vector(pref->object_index, &aiming_vector);
		real_vector3d to_player;
		vector_from_points3d(&actor->input.position.body_position, &player_origin, &to_player);

		if (normalize3d(&to_player) == 0.0f)
		{
			to_player = *global_forward3d;
		}

		short facing = facing_category(&to_player, &aiming_vector, pref->distance);

		if (!prop->greeted)
		{
			if (facing <= _prop_facing_central)
			{
				actor_say(_dialogue_greet, actor_index, pref->object_index, NONE, NULL);
				prop->greeted = true;
				actor->memory.player_looking_ticks = 0;
			}
		}
		else
		{
			unit_datum *unit = unit_get(pref->object_index);

			if (unit->unit.player_index != NONE)
			{
				if (facing <= _prop_facing_direct)
				{
					actor->memory.player_looking_at_me = true;
					actor->memory.player_looking_index = ai_player_index_get(unit->unit.player_index);
				}
				else
				{
					actor->memory.player_looking_at_me = false;
					actor->memory.player_looking_index = NONE;
					actor->memory.player_looking_ticks = 0;
				}
			}
		}
	}

	if (actor->meta.clump_index != NONE)
	{
		prop_view *view = prop_view_get(pref);

		if (view != NULL && view->prop_class >= _prop_class_uninspected_orphan && pref->distance < k_clump_relevance_distance)
		{
			clump_mark_relevance(actor->meta.clump_index);
		}
	}
}

void prop_status_refresh(long actor_index, long pref_index, actor_position_data *sense_position, actor_position_data *target_data)
{
	actor_datum *actor = actor_get(actor_index);

	profile_enter(ai_prop_status_refresh);

	if (actor->meta.active)
	{
		squad_datum *squad = actor->meta.squad_index == NONE ? NULL : squad_get_absolute(DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.squad_index));
		prop_ref_datum *pref = PROP_REF_GET(pref_index);
		prop_view *view = prop_view_get(pref);
		prop_datum *cprop = PROP_GET(pref->prop_index);
		object_datum *object = object_get(pref->object_index);
		unit_datum *prop_biped_unit = NULL;
		long current_time = game_time_get();
		bool blind = (squad != NULL && TEST_BIT(squad->flags, _squad_runtime_blind_bit)) || actor->state.mode == _actor_mode_asleep || actor->state.blind;
		long ignore_object_index = NONE;
		bool prop_is_target = (actor->target.target_prop_index == pref_index);
		short object_type = object->object.object_identifier.get_type();
		short line_of_sight;

		if (object_type == _object_type_biped)
		{
			prop_biped_unit = unit_get(pref->object_index);
		}

		if (actor->meta.type == _actor_mounted_weapon && actor->input.root_vehicle_index != NONE)
		{
			unit_datum *vehicle = unit_get(actor->input.root_vehicle_index);
			long driver_unit_index = vehicle->unit.motion_control_unit_index;
			bool turret_success = false;

			if (driver_unit_index != NONE && driver_unit_index != actor->meta.unit_index)
			{
				unit_datum *parent_unit = unit_get(driver_unit_index);

				if (parent_unit->unit.actor_index != NONE)
				{
					long parent_pref_index = prop_ref_get_by_object_index(parent_unit->unit.actor_index, pref->object_index, false);

					if (parent_pref_index != NONE)
					{
						prop_ref_datum *parent_pref = PROP_REF_GET(parent_pref_index);
						prop_view *parent_view = prop_view_get(parent_pref);

						pref->perception = parent_pref->perception;
						pref->visibility = parent_pref->visibility;

						if (view != NULL && parent_view != NULL)
						{
							view->line_of_sight = parent_view->line_of_sight;
							view->audibility = parent_view->audibility;
							view->ineffability = parent_view->ineffability;
							view->orphan_visibility = parent_view->orphan_visibility;
							view->orphan_los = parent_view->orphan_los;
						}
						else if (view != NULL)
						{
							view->line_of_sight = _ai_line_of_sight_obstructed;
							view->orphan_los = _ai_line_of_sight_obstructed;
							view->ineffability = _actor_perception_none;
							view->audibility = _actor_perception_none;
							view->orphan_visibility = _actor_perception_none;
						}

						turret_success = true;
					}
				}
			}

			if (!turret_success)
			{
				pref->visibility = _actor_perception_none;
				pref->perception = _actor_perception_none;

				if (view != NULL)
				{
					view->line_of_sight = _ai_line_of_sight_obstructed;
					view->orphan_los = _ai_line_of_sight_obstructed;
					view->ineffability = _actor_perception_none;
					view->audibility = _actor_perception_none;
					view->orphan_visibility = _actor_perception_none;
				}
			}
		}
		else
		{
			profile_enter(ai_prop_status_refresh_los);

			if (prop_biped_unit != NULL && prop_biped_unit->object.parent_object_index != NONE)
			{
				ignore_object_index = object_get_root_object(prop_biped_unit->object.parent_object_index);
			}
			else
			{
				ignore_object_index = object_get_root_object(pref->object_index);
			}

			line_of_sight = ai_test_line_of_sight(
				&sense_position->head_position,
				(short)sense_position->body_location.cluster_index,
				&target_data->head_position,
				(short)target_data->body_location.cluster_index,
				cprop->player && cprop->enemy ? _ai_line_of_sight_expand_target : _ai_line_of_sight_normal,
				false,
				ignore_object_index,
				actor->input.root_vehicle_index != NONE,
				!prop_is_target,
				prop_is_target ? &actor->target.target_occluding_object_index : NULL);

			profile_exit(ai_prop_status_refresh_los);

			if (actor->meta.clump_index != NONE && cprop->player && pref->distance < k_clump_relevance_distance)
			{
				if (line_of_sight == _ai_line_of_sight_clear || line_of_sight == _ai_line_of_sight_occluded)
				{
					clump_mark_relevance(actor->meta.clump_index);
				}
			}

			if (view != NULL)
			{
				view->line_of_sight = line_of_sight;
			}

			if (cprop->ignore || blind)
			{
				pref->visibility = _actor_perception_none;
				pref->perception = _actor_perception_none;

				if (view != NULL)
				{
					view->ineffability = _actor_perception_none;
					view->audibility = _actor_perception_none;
				}
			}
			else
			{
				bool out_of_range = false;
				short audibility = _actor_perception_none;
				short ineffability = _actor_perception_none;
				short visibility = prop_get_visibility(actor_index, pref_index, cprop->player, line_of_sight, sense_position, target_data, &out_of_range);

				if (pref->status >= _prop_status_orphan && view != NULL)
				{
					prop_state *state = prop_state_get(pref);

					if (!view->orphan_inspected)
					{
						view->orphan_los = ai_test_line_of_sight(
							&sense_position->head_position,
							(short)sense_position->body_location.cluster_index,
							&state->head_position,
							(short)state->body_location.cluster_index,
							cprop->player && cprop->enemy ? _ai_line_of_sight_expand_target : _ai_line_of_sight_normal,
							false,
							ignore_object_index,
							actor->input.root_vehicle_index != NONE,
							!prop_is_target,
							prop_is_target ? &actor->target.target_occluding_object_index : NULL);

						view->orphan_visibility = actor_visibility_at_point(actor_index, sense_position, &state->head_position, NULL, _prop_lighting_bright, view->orphan_los, true, false, _actor_knowledge_alert, NULL);
					}
					else
					{
						view->orphan_visibility = _actor_perception_unmistakable;

						if (prop_is_target)
						{
							actor->target.target_occluding_object_index = NONE;
						}
					}
				}

				audibility = prop_get_audibility(actor_index, pref->object_index, pref->stimulus, sense_position, &target_data->body_position, &target_data->body_location, line_of_sight);
				ineffability = prop_get_ineffability(actor_index, pref_index);

				pref->visibility = (char)visibility;

				if (view != NULL)
				{
					view->audibility = audibility;
					view->ineffability = ineffability;
				}

				pref->perception = (char)MAX(visibility, MAX(audibility, ineffability));

				if (pref->perception == _actor_perception_partial && pref->status >= _prop_status_acknowledged)
				{
					pref->perception = _actor_perception_full;
				}
			}
		}

		if (view != NULL)
		{
			if (pref->perception >= _actor_perception_full)
			{
				view->last_perceived_time = current_time;
			}

			if (pref->visibility > _actor_perception_none)
			{
				object_get_pathfinding_location(pref->object_index, NULL, &view->last_visible_position);
				view->last_visible_time = current_time;
			}

			view->target_weight = actor_compute_prop_target_weight(actor_index, pref_index);
			view->look_interest = actor_look_compute_prop_interest(actor_index, pref_index);
		}

		{
			prop_state *state = prop_state_get(pref);
			state->needs_update = true;
		}
	}

	profile_exit(ai_prop_status_refresh);
}

static void actor_perception_assess_projectile_danger(long actor_index, long pref_index)
{
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *pref = PROP_REF_GET(pref_index);
	object_datum *object = object_get(pref->object_index);
	projectile_definition *projectile_definition = projectile_definition_get(object->definition_index);

	match_assert(THIS_FILE, 1916, projectile_definition);

	if (pref->distance < projectile_definition->projectile.danger_radius + 10.0f)
	{
		if (actor->danger_zone.danger_type < _actor_danger_zone_projectile
			|| (actor->danger_zone.danger_type == _actor_danger_zone_projectile
				&& actor->danger_zone.object_index != pref->object_index
				&& pref->distance < actor->danger_zone.current_distance_from_actor))
		{
			long owner_index = NONE;

			csmemset(&actor->danger_zone, 0, sizeof(actor_danger_zone));
			actor->danger_zone.danger_type = _actor_danger_zone_projectile;
			actor->danger_zone.object_index = pref->object_index;
			actor->danger_zone.danger_radius = projectile_definition->projectile.danger_radius;
			actor->danger_zone.hostility = _actor_danger_hostility_enemy;
			actor->danger_zone.pref_index = pref_index;

			if (object->object.owner_object_index != NONE)
			{
				object_datum *parent = object_try_and_get(object->object.owner_object_index);

				if (parent != NULL && TEST_BIT(_object_mask_unit, parent->object.object_identifier.get_type()))
				{
					owner_index = object->object.owner_object_index;

					if (actor->meta.unit_index != NONE && owner_index == actor->meta.unit_index)
					{
						actor->danger_zone.hostility = _actor_danger_hostility_self;
					}
					else if (!game_team_is_enemy(actor->meta.team_index, ((unit_datum *)parent)->unit.team_index))
					{
						actor->danger_zone.hostility = _actor_danger_hostility_friend;
					}
				}
			}

			actor->danger_zone.owner_unit_index = owner_index;
			actor_stimulus_switched_danger_zone(actor_index, pref_index);
		}
	}
}

static bool actor_perception_assess_vehicle_danger(long actor_index, long pref_index)
{
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *pref = PROP_REF_GET(pref_index);
	vehicle_datum *vehicle = vehicle_get(pref->object_index);
	vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	real vehicle_explosion_radius = 3.5f;
	real check_distance = vehicle_explosion_radius + 10.0f;
	bool dangerous = false;

	if (vehicle->unit.motion_control_unit_index == NONE
		&& pref->distance < check_distance
		&& (actor->danger_zone.danger_type < _actor_danger_vehicle_explosion
			|| (actor->danger_zone.danger_type == _actor_danger_vehicle_explosion
				&& actor->danger_zone.object_index != pref->object_index
				&& pref->distance < actor->danger_zone.current_distance_from_actor)))
	{
		dangerous = destroyed_vehicle_is_dangerous(pref->object_index, NULL);

		if (dangerous)
		{
			csmemset(&actor->danger_zone, 0, sizeof(actor_danger_zone));
			actor->danger_zone.danger_type = _actor_danger_vehicle_explosion;
			actor->danger_zone.object_index = pref->object_index;
			actor->danger_zone.danger_radius = vehicle_explosion_radius;
			actor->danger_zone.hostility = _actor_danger_hostility_enemy;
			actor->danger_zone.pref_index = pref_index;
			actor->danger_zone.owner_unit_index = NONE;
			actor_stimulus_switched_danger_zone(actor_index, pref_index);
		}
	}

	if (!dangerous)
	{
		bool smaller_vehicle = false;

		if (actor->input.root_vehicle_index == NONE)
		{
			smaller_vehicle = true;
		}
		else
		{
			vehicle_datum *own_vehicle = vehicle_get(actor->input.root_vehicle_index);
			::vehicle_definition *own_vehicle_definition = vehicle_definition_get(own_vehicle->definition_index);
			match_assert(THIS_FILE, 2054, own_vehicle_definition);
			smaller_vehicle = own_vehicle_definition->vehicle.vehicle_size < vehicle_definition->vehicle.vehicle_size;
		}

		if (smaller_vehicle
			&& match_assert_return(THIS_FILE, 2061, vehicle_definition)->vehicle.flags.test(_vehicle_causes_collision_damage_bit)
			&& magnitude_squared3d(&vehicle->object.translational_velocity) > 1.0f
			&& pref->distance < vehicle_definition->object.bounding_radius + 10.0f
			&& (actor->danger_zone.danger_type < _actor_danger_zone_vehicle
				|| (actor->danger_zone.danger_type == _actor_danger_zone_vehicle
					&& actor->danger_zone.object_index != pref->object_index
					&& pref->distance < actor->danger_zone.current_distance_from_actor)))
		{
			csmemset(&actor->danger_zone, 0, sizeof(actor_danger_zone));
			actor->danger_zone.danger_type = _actor_danger_zone_vehicle;
			actor->danger_zone.object_index = pref->object_index;
			actor->danger_zone.owner_unit_index = vehicle->unit.motion_control_unit_index;
			actor->danger_zone.danger_radius = vehicle_definition->object.bounding_radius;
			actor->danger_zone.hostility = _actor_danger_hostility_enemy;
			actor->danger_zone.pref_index = pref_index;

			if (actor->danger_zone.owner_unit_index != NONE)
			{
				unit_datum *driver = unit_get(actor->danger_zone.owner_unit_index);

				if (!game_team_is_enemy(actor->meta.team_index, driver->unit.team_index))
				{
					actor->danger_zone.hostility = _actor_danger_hostility_friend;
				}
			}

			actor_stimulus_switched_danger_zone(actor_index, pref_index);
			dangerous = true;
		}
	}

	return dangerous;
}

static bool destroyed_vehicle_is_dangerous(long object_index, short *ticks)
{
	object_datum *object = object_get(object_index);
	bool dangerous = false;
	short min_ticks = NONE;

	if (object->object.damage_flags.test(_object_dead_bit))
	{
		min_ticks = 32767;
		long damage_section_count;
		object_damage_section *object_damage_sections = (object_damage_section *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(object_index, object, &object->object.damage_sections, sizeof(object_damage_section), &damage_section_count);

		object_damage_section *damage_section;

		for (short c = 0; c < damage_section_count; c++)
		{
			damage_section = &object_damage_sections[c];

			if (damage_section->timed_response_timer > 0)
			{
				if (damage_section->timed_response_timer < min_ticks)
				{
					min_ticks = damage_section->timed_response_timer;
					dangerous = true;
				}

				break;
			}
		}
	}

	if (ticks != NULL)
	{
		if (dangerous)
		{
			*ticks = min_ticks;
		}
		else
		{
			*ticks = NONE;
		}
	}

	return dangerous;
}

static bool actor_perception_assess_suicide_danger(long actor_index, long pref_index)
{
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *pref = PROP_REF_GET(pref_index);
	bool dangerous = false;
	real suicide_radius = 0.0f;
	character_vitality_properties *vitality_properties = character_definition_vitality_properties_get(actor->meta.character_definition_index);

	if (vitality_properties != NULL)
	{
		suicide_radius = vitality_properties->suicide_radius;
	}

	if (suicide_radius > 0.0
		&& pref->status >= _prop_status_acknowledged
		&& pref->distance < suicide_radius + 10.0f)
	{
		if (actor->danger_zone.danger_type < _actor_danger_zone_suicide
			|| (actor->danger_zone.danger_type == _actor_danger_zone_suicide
				&& actor->danger_zone.object_index != pref->object_index
				&& pref->distance < actor->danger_zone.current_distance_from_actor))
		{
			prop_datum *prop = PROP_GET(pref->prop_index);

			csmemset(&actor->danger_zone, 0, sizeof(actor_danger_zone));
			actor->danger_zone.danger_type = _actor_danger_zone_suicide;
			actor->danger_zone.object_index = pref->object_index;
			actor->danger_zone.danger_radius = suicide_radius;
			actor->danger_zone.hostility = prop->enemy ? _actor_danger_hostility_enemy : _actor_danger_hostility_friend;
			actor_stimulus_switched_danger_zone(actor_index, pref_index);
			dangerous = true;
		}
	}

	return dangerous;
}

static void actor_perception_refresh_danger_zone(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	object_datum *object;

	if (actor->danger_zone.danger_type > _actor_danger_zone_none)
	{
		object = object_try_and_get(actor->danger_zone.object_index);

		if (object == NULL)
		{
			actor->danger_zone.danger_type = _actor_danger_zone_none;
			return;
		}

		match_assert(THIS_FILE, 2164, (actor->danger_zone.danger_type == _actor_danger_zone_projectile) || (actor->danger_zone.danger_type == _actor_danger_zone_vehicle) || (actor->danger_zone.danger_type == _actor_danger_zone_suicide) || (actor->danger_zone.danger_type == _actor_danger_vehicle_explosion));

		prop_ref_datum *pref;

		{
			actor_position_data sense_position;

			object_get_origin(actor->danger_zone.object_index, &actor->danger_zone.position);
			actor->danger_zone.velocity = object->object.translational_velocity;

			if (actor_perception_find_sense_position(actor_index, &actor->danger_zone.position, &sense_position))
			{
				actor->danger_zone.current_distance_from_actor = distance3d(&sense_position.body_position, &actor->danger_zone.position);
				actor->danger_zone.current_distance_from_center = distance_squared3d(&sense_position.body_position, &actor->danger_zone.bounding_sphere_center);
			}
		}

		point_from_line3d(&actor->danger_zone.position, &actor->danger_zone.velocity, 1.5f, &actor->danger_zone.predict_danger_position);
		midpoint3d(&actor->danger_zone.position, &actor->danger_zone.predict_danger_position, &actor->danger_zone.bounding_sphere_center);
		actor->danger_zone.bounding_sphere_radius = distance3d(&actor->danger_zone.bounding_sphere_center, &actor->danger_zone.position) + actor->danger_zone.danger_radius;

		pref = PROP_REF_TRY_AND_GET(actor->danger_zone.pref_index);

		if (pref == NULL)
		{
			actor->danger_zone.danger_type = _actor_danger_zone_none;
			return;
		}

		{
			bool force_perceive = false;
			bool perceived = false;
			bool attached_to_us = false;

			perceived = prop_acknowledged_living(pref);

			switch (actor->danger_zone.danger_type)
			{
			case _actor_danger_zone_projectile:
				{
					projectile_datum *projectile = (projectile_datum *)object;
					match_assert(THIS_FILE, 2206, object->object.object_identifier.get_type() == _object_type_projectile);

					if (actor->meta.unit_index != NONE && projectile->object.parent_object_index == actor->meta.unit_index)
					{
						attached_to_us = true;
					}

					if (projectile->projectile.detonation_timer > 0.0f && projectile->projectile.detonation_timer_delta > 0.0f)
					{
						actor->danger_zone.time_until_explosion = (short)real_to_long_round((1.0f - projectile->projectile.detonation_timer) / projectile->projectile.detonation_timer_delta);
					}
					else
					{
						actor->danger_zone.time_until_explosion = NONE;
					}

					if (attached_to_us && !actor->danger_zone.attached_to_us)
					{
						actor_say(_dialogue_panic_grenade_attached, actor_index, actor->danger_zone.object_index, NONE, NULL);
					}
				}
				break;

			case _actor_danger_vehicle_explosion:
				{
					short explosion_time = NONE;

					if (destroyed_vehicle_is_dangerous(actor->danger_zone.object_index, &explosion_time))
					{
						actor->danger_zone.time_until_explosion = explosion_time;
					}
					else
					{
						actor->danger_zone.time_until_explosion = NONE;
						actor->danger_zone.danger_type = _actor_danger_zone_none;
					}
				}
				break;

			case _actor_danger_zone_vehicle:
				{
					unit_datum *vehicle = (unit_datum *)object;
					vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);

					if (magnitude_squared3d(&vehicle->object.translational_velocity) < 0.2f * 0.2f
						|| actor->danger_zone.current_distance_from_actor > vehicle_definition->object.bounding_radius + 10.0f)
					{
						actor->danger_zone.danger_type = _actor_danger_zone_none;
					}
					else if (!perceived)
					{
						long driver_prop_index = NONE;

						if (vehicle->unit.motion_control_unit_index != NONE)
						{
							driver_prop_index = prop_ref_get_acknowledged_by_object_index(actor_index, vehicle->unit.motion_control_unit_index);

							if (driver_prop_index != NONE)
							{
								prop_ref_datum *driver_prop_ref = PROP_REF_GET(driver_prop_index);
								perceived = prop_acknowledged_living(driver_prop_ref);
								/* an original bug: the test below needs force_perceive without perceived, so that glance at the danger never happens */
								force_perceive = perceived;
							}
						}
					}
				}
				break;

			case _actor_danger_zone_suicide:
				{
					if (unit_animation_get_state(actor->danger_zone.object_index) == _string_id_landing_dead)
					{
						real animation_duration;
						real animation_time = unit_animation_get_animation_time(actor->danger_zone.object_index, &animation_duration);
						actor->danger_zone.time_until_explosion = (short)game_seconds_to_ticks_round(animation_duration - animation_time);
					}
					else
					{
						actor->danger_zone.time_until_explosion = NONE;
					}
				}
				break;
			}

			if (!perceived && force_perceive && actor->control.glance_priority <= _glance_priority_look)
			{
				actor->control.glance_timer = (short)game_seconds_to_ticks_round(2.0f);
				actor->control.glance_direction.type = _direction_specification_danger;
				actor->control.glance_priority = _glance_priority_look;
			}

			if (!perceived && (actor->danger_zone.hostility != _actor_danger_hostility_enemy || attached_to_us))
			{
				prop_perceive(actor_index, actor->danger_zone.object_index, _perception_modality_intuition, actor->danger_zone.pref_index, NONE, NONE);
				perceived = true;
			}

			actor->danger_zone.attached_to_us = attached_to_us;

			if (attached_to_us)
			{
				actor->danger_zone.allow_dive_evasion = false;
				behavior_stimulus_register(actor_index, _stuck_with_grenade_berserk_impulse, 1, _desire_important, _root_behavior, NONE, _custom_entry_type_pre);
				behavior_stimulus_register(actor_index, _blind_panic_behavior, 1, _desire_important, _root_behavior, NONE, _custom_entry_type_pre);
			}
		}
	}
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
		long damaging_unit_index = ai_get_unit_responsible_for_damage(killed_unit->unit.attackers[itr].damage_owner_object_index, true);

		if (damaging_unit_index != NONE)
		{
			long this_prop_ref_index = prop_ref_get_acknowledged_by_object_index(actor_index, damaging_unit_index);

			if (this_prop_ref_index != NONE)
			{
				prop_ref_datum *prop_ref = PROP_REF_GET(this_prop_ref_index);

				if (prop_ref->status >= _prop_status_acknowledged)
				{
					if (pref_enemy(prop_ref) || !skip_friendlies)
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
			long damaging_unit_index = ai_get_unit_responsible_for_damage(unit->unit.attackers[itr].damage_owner_object_index, true);

			if (damaging_unit_index != NONE)
			{
				long this_prop_ref_index = prop_ref_get_acknowledged_by_object_index(actor_index, damaging_unit_index);

				if (this_prop_ref_index != NONE)
				{
					prop_ref_datum *pref = PROP_REF_GET(this_prop_ref_index);

					if (pref->status >= _prop_status_acknowledged)
					{
						if (pref_enemy(pref) || !skip_friendlies)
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

		match_assert(THIS_FILE, 2414, damaging_prop_ref_index != 0x00000000);
	}

	return damaging_prop_ref_index;
}

void actor_perception_forget_recent_damage(long actor_index)
{
	actor_prop_ref_iterator iterator;
	actor_prop_ref_iterator_new(&iterator, actor_index);
	prop_ref_datum *pref;

	while ((pref = actor_prop_ref_iterator_next(&iterator)) != NULL)
	{
		prop_view *view = prop_view_get(iterator.index);

		if (view != NULL)
		{
			view->currently_damaging_me = false;
			view->ticks_since_damage = NONE;
		}
	}
}

void actor_perception_unreachable(long actor_index, long pref_index, bool unreachable)
{
	prop_ref_datum *pref = PROP_REF_GET(pref_index);
	prop_view *view = prop_view_get(pref);

	if (view != NULL)
	{
		if (unreachable)
		{
			view->last_unreachable_time = game_time_get();
		}
		else
		{
			view->last_unreachable_time = NONE;
		}

		view->target_weight = actor_compute_prop_target_weight(actor_index, pref_index);
	}
}

void actor_compute_prop_target_weight_all(long actor_index)
{
	actor_prop_ref_iterator iterator;
	actor_prop_ref_iterator_new(&iterator, actor_index);
	prop_ref_datum *pref;

	while ((pref = actor_prop_ref_iterator_next(&iterator)) != NULL)
	{
		prop_view *view = prop_view_get(pref);

		if (view != NULL)
		{
			view->target_weight = actor_compute_prop_target_weight(actor_index, iterator.index);
		}
	}
}

real actor_compute_prop_target_weight(long actor_index, long pref_index)
{
	real weight;
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *pref = PROP_REF_GET(pref_index);
	prop_datum *cprop = PROP_GET(pref->prop_index);
	prop_state *state = prop_state_get(pref);
	prop_view *view = prop_view_get(pref);

	profile_enter(ai_prop_target_weight);

	if ((cprop->ignore
		|| !cprop->enemy
		|| pref->status <= _prop_status_unacknowledged
		|| (state->dead && game_ticks_to_seconds((real)state->dead_ticks) >= 5.0f)
		|| object_get(pref->object_index)->object.object_identifier.get_type() == 15 /* no object has this type */)
		|| (pref->type != _prop_type_enemy && pref->type != _prop_type_enemy_body))
	{
		weight = 0.0f;
	}
	else
	{
		short status = 0;
		short distance_weight = 0;
		real current_target_weight = 0.0f;
		short preferred_target_bonus = 0;
		real scariness_weight = 0.0f;
		real distance_bonus = 0.0f;
		real occupant_weight = 0.0f;

		if (actor->meta.swarm)
		{
			distance_weight = 0;
		}
		else if (pref_unreachable(pref_index))
		{
			distance_weight = 0;
		}
		else if (actor->input.boarding)
		{
			if (actor->input.root_vehicle_index == state->vehicle_index)
			{
				distance_weight = 10;
			}
			else
			{
				distance_weight = 0;
			}
		}
		else if (!actor_has_ranged_weapon(actor_index))
		{
			real melee_range = 0.0f;
			character_charge_properties *charge_properties = character_definition_charge_multi_properties_get(actor_index);

			if (charge_properties != NULL)
			{
				melee_range = charge_properties->melee_consider_range;
			}

			if (pref->distance < 1.0f && !(pref->status == _prop_status_orphan && view != NULL && view->orphan_inspected))
			{
				distance_weight = 10;
			}
			else if (state->vehicle_index != NONE)
			{
				distance_weight = 0;
			}
			else if (state->underwater != actor->input.underwater)
			{
				distance_weight = 10;
			}
			else if (pref->distance < melee_range)
			{
				distance_weight = 10;
			}
		}
		else
		{
			character_weapon_properties *weapon_properties = actor_weapon_properties_get(actor_index);

			if (pref->distance < 1.0f && !(pref->status == _prop_status_orphan && view != NULL && view->orphan_inspected))
			{
				distance_weight = 7;
			}
			else if (weapon_properties != NULL)
			{
				real range = weapon_properties->normal_combat_range_upper_bound;
				style_definition *style = actor_get_style(actor_index);

				if (style != NULL)
				{
					short attitude = style_get_weapon_attitude(style);

					switch (attitude)
					{
					case _style_attitude_timid:
						range = weapon_properties->timid_combat_range_upper_bound;
						break;

					case _style_attitude_aggressive:
						range = weapon_properties->aggressive_combat_range_upper_bound;
						break;
					}
				}

				if (pref->distance < range)
				{
					distance_weight = 5;
				}
				else if (pref->distance < weapon_properties->maximum_firing_range)
				{
					distance_weight = 3;
				}
			}
		}

		if (state->dead)
		{
			status = 1;
		}
		else if (view != NULL && !actor->meta.swarm && view->currently_damaging_me)
		{
			status = 6;
		}
		else if (pref->status >= _prop_status_acknowledged)
		{
			if (actor->meta.swarm)
			{
				status = 2;
			}
			else if (view != NULL && (view->line_of_sight == _ai_line_of_sight_clear || view->line_of_sight == _ai_line_of_sight_occluded))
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
			else if (pref->status >= _prop_status_orphan)
			{
				if (view != NULL && !view->orphan_inspected)
				{
					status = 2;
				}
				else
				{
					status = 1;
				}
			}
			else
			{
				status = 3;
			}
		}

		if (pref_index == actor->target.target_prop_index && actor->state.combat_status >= _actor_combat_status_definite && !state->dead)
		{
			if (actor->target.loose_target_selection)
			{
				current_target_weight = 0.2f;
			}
			else
			{
				current_target_weight = 2.0f;
			}
		}

		if (state->preferred_target)
		{
			preferred_target_bonus = 10;
		}

		if (view != NULL)
		{
			scariness_weight = (real)(view->scariness * 0.3);
			scariness_weight = PIN(scariness_weight, 0.0f, 3.0f);
		}

		distance_bonus += 5.0f / (0.1f * pref->distance + 1.0f);

		if (actor->input.root_vehicle_index != NONE && !game_team_is_enemy(actor->meta.team_index, _campaign_team_player))
		{
			long occupant_index;
			long vehicle_seat = vehicle_player_occupant(actor->input.root_vehicle_index, &occupant_index);

			if (occupant_index != NONE)
			{
				unit_datum *occupant = unit_get(occupant_index);
				real_vector3d direction;

				if (view != NULL)
				{
					direction = view->actor_to_prop;
				}
				else
				{
					vector_from_points3d(&actor->input.position.body_position, &state->body_position, &direction);
				}

				occupant_weight = MAX(0.0f, dot_product3d(&occupant->unit.desired_facing_vector, &direction) * 6.0f);
			}
		}

		weight = (real)(distance_weight + status) + current_target_weight + (real)preferred_target_bonus + distance_bonus + scariness_weight + occupant_weight;
	}

	profile_exit(ai_prop_target_weight);

	return weight;
}

void actor_situation_combat_status_update(long actor_index)
{
	bool script_override = false;
	actor_datum *actor = actor_get(actor_index);
	short new_combat_status = _actor_combat_status_idle;

	if (actor->commands.first_command_script_index != NONE)
	{
		command_script_datum *cs = command_script_get(actor->commands.first_command_script_index);

		if (cs->forced_combat_status > 0)
		{
			new_combat_status = cs->forced_combat_status - 1;
			actor->state.combat_status_timer = 0;
			script_override = true;
		}
	}

	if (!script_override)
	{
		short perception_combat_status = global_combat_status_table[actor->situation.highest_prop_class];
		short clump_combat_status = _actor_combat_status_idle;
		short danger_combat_status = _actor_combat_status_asleep;

		if (actor->meta.clump_index != NONE)
		{
			clump_datum *clump = clump_get(actor->meta.clump_index);
			clump_combat_status = global_clump_state_combat_status_mapping[clump->behavior_state];
		}

		if (actor->input.root_vehicle_index == NONE && perception_combat_status == _actor_combat_status_idle && actor->state.combat_status == _actor_combat_status_asleep)
		{
			perception_combat_status = _actor_combat_status_asleep;
		}

		if (actor->danger_zone.danger_type > _actor_danger_zone_none)
		{
			danger_combat_status = _actor_combat_status_alert;
		}

		new_combat_status = MAX(perception_combat_status, MAX(clump_combat_status, danger_combat_status));

		if (new_combat_status < _actor_combat_status_active)
		{
			bool floor_applied = false;

			if (actor->state.combat_status > _actor_combat_status_active)
			{
				actor->state.combat_status = _actor_combat_status_active;
				actor->state.combat_status_timer = 0;
			}

			if (actor->meta.squad_index != NONE)
			{
				squad_datum *squad = squad_get_absolute(DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.squad_index));
				orders_definition *orders = squad_get_orders(squad);

				if (orders != NULL && new_combat_status < orders->force_combat_status - 1)
				{
					new_combat_status = orders->force_combat_status - 1;
					floor_applied = true;
				}
			}

			if (!floor_applied)
			{
				style_definition *style = actor_get_style(actor_index);

				if (style != NULL)
				{
					short style_status = global_style_status_mapping[style->status_decay_option];

					if (actor->state.combat_status >= style_status && new_combat_status < style_status)
					{
						new_combat_status = style_status;
						floor_applied = true;
					}
				}
			}

			if (new_combat_status < actor->state.combat_status)
			{
				short ticks = (short)actor->state.combat_status_timer;
				new_combat_status = actor->state.combat_status;

				switch (actor->state.combat_status)
				{
				case _actor_combat_status_active:
					if (game_ticks_to_seconds((real)ticks) >= 0.0f)
					{
						new_combat_status = _actor_combat_status_alert;
					}
					else
					{
						break;
					}
					// fall through

				case _actor_combat_status_alert:
					if (game_ticks_to_seconds((real)ticks) >= 15.0f)
					{
						new_combat_status = _actor_combat_status_idle;
					}
					break;
				}
			}
			else
			{
				actor->state.combat_status_timer = 0;
			}
		}
		else
		{
			actor->state.combat_status_timer = 0;
		}
	}

	if (actor->state.combat_status != new_combat_status)
	{
		if (new_combat_status >= _actor_combat_status_active && actor->state.combat_status < _actor_combat_status_alert)
		{
			behavior_stimulus_register(actor_index, _ready_behavior, 2, _desire_important, _root_behavior, _self_preservation_behavior, _custom_entry_type_after);
		}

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
	actor_datum *actor = actor_get(actor_index);
	long best_target_prop_index = NONE;
	real best_target_weight = 0.0f;
	short highest_pclass = _prop_class_none;
	long highest_pclass_prop_index = NONE;

	csmemset(&actor->situation, 0, sizeof(actor_situation));

	actor_prop_ref_iterator iterator;
	actor_prop_ref_iterator_new(&iterator, actor_index);
	prop_ref_datum *pref;

	while ((pref = actor_prop_ref_iterator_next(&iterator)) != NULL)
	{
		prop_view *view = prop_view_get(pref);
		prop_state *state = prop_state_get(pref);
		prop_datum *cprop = PROP_GET(pref->prop_index);

		if (pref->status >= _prop_status_acknowledged && view != NULL && !prop_state_get(pref)->dead)
		{
			short pclass = set_prop_class(pref);

			if (pclass > highest_pclass)
			{
				highest_pclass = pclass;
				highest_pclass_prop_index = iterator.index;
			}

			if (PROP_GET(pref->prop_index)->enemy)
			{
				set_awareness(pref, view);
				set_scariness(actor_index, pref, cprop, view);

				if (pref->visibility >= _actor_perception_partial)
				{
					actor->situation.visible_enemies += 1;
				}

				actor->situation.known_enemies++;
			}
			else if (pref->type == _prop_type_friend)
			{
				unit_datum *unit = unit_get(pref->object_index);
				actor_datum *friend_actor = unit->unit.actor_index == NONE ? NULL : actor_get(unit->unit.actor_index);
				short actor_type = unit->unit.player_index != NONE ? _actor_player : (friend_actor != NULL ? friend_actor->meta.type : _actor_none);
				bool near_friend = false;
				bool friend_los = false;
				bool very_close_friend = false;

				match_assert(THIS_FILE, 2976, (actor_type >= 0) && (actor_type < k_actor_type_count));

				if (pref->distance < 8.0f)
				{
					near_friend = true;
				}
				else if (state->fighting && friend_actor != NULL && actor->target.target_prop_index != NONE && friend_actor->target.target_prop_index != NONE)
				{
					prop_ref_datum *my_target_prop_ref = PROP_REF_GET(actor->target.target_prop_index);
					prop_ref_datum *friend_target_prop_ref = PROP_REF_GET(friend_actor->target.target_prop_index);

					if (my_target_prop_ref->object_index == friend_target_prop_ref->object_index)
					{
						near_friend = true;
					}
				}

				if ((view != NULL && view->line_of_sight == _ai_line_of_sight_clear) || view->line_of_sight == _ai_line_of_sight_occluded)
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

		if (view != NULL && view->target_weight > best_target_weight)
		{
			best_target_prop_index = iterator.index;
			best_target_weight = view->target_weight;
		}
	}

	actor->situation.highest_prop_class = highest_pclass;
	actor->situation.highest_prop_class_prop_index = highest_pclass_prop_index;

	if (best_target_prop_index != actor->target.target_prop_index)
	{
		actor_perception_set_target(actor_index, best_target_prop_index);
	}

	actor_target_update(actor_index);
	actor->target.target_region_chosen_this_tick = false;
	actor_situation_combat_status_update(actor_index);

	if (actor->memory.player_looking_at_me && actor->memory.player_looking_index >= 0 && actor->memory.player_looking_index < NUMBER_OF_AI_PLAYERS && actor->state.combat_status < _actor_combat_status_clear_los)
	{
		ai_player_state *player_state = &g_ai_players[actor->memory.player_looking_index];
		long time = game_time_get();

		if (player_state->last_shooting_time <= 0 || time - player_state->last_shooting_time > game_seconds_integer_to_ticks(3))
		{
			short stare_time = (short)game_seconds_integer_to_ticks(3);
			short prolonged_stare_time = (short)game_seconds_integer_to_ticks(15);
			character_vocalization_properties *vocalization_properties = character_definition_vocalization_properties_get(actor->meta.character_definition_index);

			if (vocalization_properties != NULL)
			{
				stare_time = (short)game_seconds_to_ticks_round(vocalization_properties->look_comment_time);
				prolonged_stare_time = (short)game_seconds_to_ticks_round(vocalization_properties->look_long_comment_time);
			}

			actor->memory.player_looking_ticks++;

			if (actor->memory.player_looking_ticks == stare_time)
			{
				if (player_state->player_index != NONE)
				{
					player_datum *player = player_get(g_ai_players[actor->memory.player_looking_index].player_index);
					actor_say(_dialogue_player_look, actor_index, player->unit_index, NONE, NULL);
				}
			}
			else if (actor->memory.player_looking_ticks == prolonged_stare_time)
			{
				if (player_state->player_index != NONE)
				{
					player_datum *player = player_get(g_ai_players[actor->memory.player_looking_index].player_index);
					actor_say(_dialogue_player_look_longtime, actor_index, player->unit_index, NONE, NULL);
				}
			}
		}
		else
		{
			actor->memory.player_looking_ticks = 0;
		}
	}
	else
	{
		actor->memory.player_looking_ticks = 0;
	}

	if (actor->input.root_vehicle_index != NONE && actor->meta.unit_index != NONE && (actor->meta.team_index == _campaign_team_player || !game_team_is_enemy(actor->meta.team_index, _campaign_team_player)))
	{
		vehicle_datum *vehicle = vehicle_get(actor->input.root_vehicle_index);
		match_assert(THIS_FILE, 3104, vehicle);
		vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
		match_assert(THIS_FILE, 3106, vehicle_definition);

		if (vehicle_definition->vehicle.type == _vehicle_type_human_tank || vehicle_definition->vehicle.type == _vehicle_type_human_jeep || vehicle_definition->vehicle.type == _vehicle_type_alien_scout)
		{
			c_data_iterator<player_datum> iterator;
			iterator.begin(player_data);

			while (iterator.next())
			{
				player_datum *player = iterator.get_datum();
				ai_player_state *player_state = ai_player_state_get(iterator.get_index());
				short player_index = ai_player_index_get(iterator.get_index());
				unit_datum *player_unit = NULL;
				real interest = 0.0f;
				bool interested = false;
				short minimum_ticks = (short)game_seconds_to_ticks_round(k_vehicle_interest_min_seconds);

				if (player_state != NULL && player->unit_index != NONE && (actor->memory.player_index_interested == NONE || actor->memory.player_index_interested == player_index))
				{
					player_unit = unit_get(player->unit_index);

					if (player_unit->unit.parent_seat_index == NONE)
					{
						real close_distance_threshold = 2.5f;
						real far_distance_threshold = 3.5f;
						real approach_dot = 0.0f;
						real facing_dot = 0.0f;
						real_vector3d forward;
						real_point3d player_origin;
						real_vector3d player_to_vehicle_vector;

						object_get_orientation(player->unit_index, &forward, NULL);
						object_get_origin(player->unit_index, &player_origin);
						vector_from_points3d(&player_origin, &actor->input.position.body_position, &player_to_vehicle_vector);
						real distance_to_player = normalize3d(&player_to_vehicle_vector);
						bool already_interested = (actor->memory.player_index_interested == player_index && actor->memory.player_interested_ticks > minimum_ticks);
						interested = true;

						if (distance_to_player > 0.0f)
						{
							bool player_in_line_of_sight = true;
							long player_prop_ref_index = prop_ref_get_by_object_index(actor_index, player->unit_index, false);
							real_vector3d absolute_velocity = player_unit->object.translational_velocity;
							real_vector3d player_relative_velocity;
							subtract_vectors3d(&player_unit->object.translational_velocity, &vehicle->object.translational_velocity, &player_relative_velocity);

							if (normalize3d(&absolute_velocity) > 0.0f)
							{
								approach_dot = dot_product3d(&absolute_velocity, &player_to_vehicle_vector);
							}

							if (normalize3d(&player_relative_velocity) > 0.0f)
							{
								real rel_dot = dot_product3d(&player_relative_velocity, &player_to_vehicle_vector);

								if (rel_dot > approach_dot)
								{
									approach_dot = rel_dot;
								}
							}

							if (player_prop_ref_index != NONE)
							{
								prop_ref_datum *player_pref = PROP_REF_GET(player_prop_ref_index);

								if (player_pref->visibility < _actor_perception_partial)
								{
									player_in_line_of_sight = false;
								}
							}

							if (distance_to_player < 15.0f)
							{
								if (player_in_line_of_sight)
								{
									facing_dot = dot_product3d(&player_to_vehicle_vector, &forward);

									if (facing_dot > 0.8660254f)
									{
										interest += (facing_dot - 0.8660254f) / (1.0f - 0.8660254f);
									}
									else if (distance_to_player < 1.0f)
									{
										interest += 1.0f;
									}

									if (!already_interested && distance_to_player > far_distance_threshold && approach_dot < 0.5f)
									{
										interest = 0.0f;
									}
								}

								if (already_interested)
								{
									if (distance_to_player < close_distance_threshold)
									{
										interest += 1.0f;
									}
									else if (distance_to_player > far_distance_threshold)
									{
									}
									else
									{
										interest += 1.0f - FLOOR(distance_to_player - close_distance_threshold, 0.0f) / (far_distance_threshold - close_distance_threshold);
									}

									if (approach_dot > 0.5f)
									{
										interest += 1.0f;
									}
								}
							}

							if (interest > 0.0f)
							{
								if (actor->memory.player_index_interested == NONE || actor->memory.player_index_interested == player_index)
								{
									if (actor->memory.player_index_interested == NONE)
									{
										actor->memory.player_interested_ticks = 0;
										actor->memory.player_uninterested_ticks = 0;
									}
									else if (actor->memory.player_uninterested_ticks > 0)
									{
										actor->memory.player_uninterested_ticks -= 2;
									}

									actor->memory.player_index_interested = player_index;
								}
							}
							else if (actor->memory.player_index_interested == player_index)
							{
								actor->memory.player_uninterested_ticks++;

								if (approach_dot < 0.0f)
								{
									actor->memory.player_uninterested_ticks++;
								}

								if (actor->memory.player_uninterested_ticks > game_seconds_to_ticks_round(k_vehicle_interest_max_seconds)
									|| actor->memory.player_interested_ticks < minimum_ticks)
								{
									interested = false;
								}
							}

							if (actor->memory.player_index_interested == player_index)
							{
								actor->memory.player_interested_ticks++;

								if (facing_dot > 0.8660254f && distance_to_player < close_distance_threshold)
								{
									actor->memory.player_interested_ticks++;
								}
							}
						}
					}
				}

				if (!interested && actor->memory.player_index_interested == player_index)
				{
					actor->memory.player_index_interested = NONE;
					actor->memory.player_interested_ticks = 0;
					actor->memory.player_uninterested_ticks = 0;
				}
			}
		}
		else
		{
			actor->memory.player_index_interested = NONE;
			actor->memory.player_interested_ticks = 0;
			actor->memory.player_uninterested_ticks = 0;
		}
	}
	else
	{
		actor->memory.player_index_interested = NONE;
		actor->memory.player_interested_ticks = 0;
		actor->memory.player_uninterested_ticks = 0;
	}
}

static void actor_target_update(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);

	if (actor->target.target_prop_index != NONE && actor->meta.unit_index != NONE && actor->situation.known_enemies >= 2)
	{
		prop_ref_datum *pref = PROP_REF_GET(actor->target.target_prop_index);
		prop_datum *prop = PROP_GET(pref->prop_index);

		if (!prop->vocalized_remind && prop->enemy && prop->damage_inflicted >= 2.0f)
		{
			prop_view *view = prop_view_get(pref);

			match_assert(THIS_FILE, 2897, view);

			if (view->first_sighted_time != NONE && view->prop_class < _prop_class_dangerous_enemy)
			{
				/* an original bug: ticks are compared with seconds, so the actor reminds after one tick instead of 8 seconds */
				if ((real)(game_time_get() - view->first_sighted_time) > game_ticks_to_seconds(8.0f))
				{
					if (dialogue_player_weighting(actor->meta.unit_index) > 0.0f)
					{
						actor_say(_dialogue_remind, actor_index, pref->object_index, NONE, NULL);
						prop->vocalized_remind = true;
					}
				}
			}
		}
	}
}

short set_prop_class(prop_ref_datum *pref)
{
	prop_view *view = prop_view_get(pref);
	short prop_class;

	if (pref->status == _prop_status_unacknowledged)
	{
		prop_class = _prop_class_none;
	}
	else if (pref->type != _prop_type_enemy && pref->type != _prop_type_enemy_body)
	{
		prop_class = _prop_class_none;
	}
	else if (prop_state_get(pref)->dead)
	{
		prop_class = _prop_class_dead_enemy;
	}
	else if (match_assert_return(THIS_FILE, 3321, view)->currently_damaging_me)
	{
		prop_class = _prop_class_damaging_enemy;
	}
	else if (pref->status >= _prop_status_acknowledged && pref->status <= _prop_status_becoming_orphaned)
	{
		prop_class = _prop_class_visible_enemy;

		if (view != NULL && pref->visibility >= _actor_perception_partial)
		{
			if (pref->distance < 1.0f)
			{
				prop_class = _prop_class_very_close_enemy;
			}
			else
			{
				if (pref->distance < 12.0f)
				{
					prop_class = _prop_class_nearby_enemy;
				}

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
		if (view->abandoned_search)
		{
			prop_class = _prop_class_disregarded_orphan;
		}
		else if (view->orphan_inspected)
		{
			prop_class = _prop_class_inspected_orphan;
		}
		else if (game_ticks_to_seconds((real)(game_time_get() - view->last_visible_time)) < 1.0f && view->prop_class >= _prop_class_certain_orphan)
		{
			prop_class = _prop_class_certain_orphan;
		}
		else
		{
			prop_class = _prop_class_uninspected_orphan;
		}
	}
	else
	{
		match_vassert(THIS_FILE, 3379, false, "unknown prop class");
	}

	if (view != NULL)
	{
		view->prop_class = prop_class;
	}

	return prop_class;
}

void set_awareness(prop_ref_datum *pref, prop_view *view)
{
	match_assert(THIS_FILE, 3393, view != NULL);

	if (view->awareness_of_me > 1.0f)
	{
		view->awareness_of_me = 1.0f;
	}

	real target_awareness;

	if (view->currently_damaging_me)
	{
		target_awareness = k_prop_awareness_extreme;
	}
	else if (pref->visibility >= _actor_perception_full)
	{
		if (view->quantized_facing == _prop_facing_behind)
		{
			target_awareness = k_prop_awareness_none;
		}
		else if (view->quantized_facing == _prop_facing_peripheral)
		{
			target_awareness = k_prop_awareness_low;
		}
		else if (view->quantized_facing == _prop_facing_central)
		{
			target_awareness = k_prop_awareness_moderate;
		}
		else
		{
			target_awareness = k_prop_awareness_high;
		}
	}
	else
	{
		target_awareness = k_prop_awareness_none;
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

	if (object_index != NONE)
	{
		object_datum *object = object_get(object_index);
		s_game_globals *game_globals = scenario_get_game_globals();
		s_ai_globals_definition *sglobals = NULL;

		if (game_globals->ai_globals.count > 0)
		{
			sglobals = TAG_BLOCK_GET_ELEMENT(&game_globals->ai_globals, 0, s_ai_globals_definition);
		}

		if (object->object.damage_flags.test(_object_dead_bit) || !TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type()))
		{
			scariness = 0.0f;
		}
		else
		{
			unit_datum *unit = (unit_datum *)object;
			actor_datum *actor = NULL;
			long primary_weapon_index;

			if (unit->unit.actor_index != NONE)
			{
				actor = actor_get(unit->unit.actor_index);
			}

			if (actor != NULL)
			{
				character_general_properties *general_properties = character_definition_general_properties_get(actor->meta.character_definition_index);
				match_assert(THIS_FILE, 3453, general_properties);
				scariness += general_properties->scariness;
				primary_weapon_index = actor_get_weapon(unit->unit.actor_index);
			}
			else
			{
				primary_weapon_index = unit_inventory_get_weapon(object_index, unit_get(object_index)->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary]);

				if (unit->unit.player_index != NONE && sglobals != NULL)
				{
					scariness += sglobals->player_scariness;
				}
			}

			long secondary_weapon_index = unit_inventory_get_weapon(object_index, unit_get(object_index)->unit.current_weapon_set.weapon_indices[_unit_weapon_set_secondary]);

			if (unit->object.parent_object_index != NONE)
			{
				object_datum *parent = object_get(unit->object.parent_object_index);

				if (parent->object.object_identifier.get_type() == _object_type_vehicle)
				{
					unit_datum *vehicle = (unit_datum *)parent;
					vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
					short seat_index = unit->unit.parent_seat_index;

					if (seat_index != NONE)
					{
						match_assert(THIS_FILE, 3485, vehicle_definition);
						unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&vehicle_definition->unit.seats, seat_index, unit_seat);
						scariness += seat->scariness;
					}
				}
			}

			if (primary_weapon_index != NONE)
			{
				weapon_datum *weapon = weapon_get(primary_weapon_index);
				weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
				scariness += weapon_definition->weapon.scariness;
			}

			if (secondary_weapon_index != NONE)
			{
				weapon_datum *weapon = weapon_get(secondary_weapon_index);
				weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
				scariness += weapon_definition->weapon.scariness;
			}

			if (actor != NULL && actor->state.berserk && sglobals != NULL)
			{
				scariness += sglobals->berserking_actor_scariness;
			}
		}
	}

	return scariness;
}

bool actor_is_majorly_scary(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	character_general_properties *general_properties = character_definition_general_properties_get(actor->meta.character_definition_index);
	bool result = false;

	if (general_properties != NULL)
	{
		s_game_globals *game_globals = scenario_get_game_globals();

		if (game_globals->ai_globals.count > 0)
		{
			s_ai_globals_definition *sglobals = TAG_BLOCK_GET_ELEMENT(&game_globals->ai_globals, 0, s_ai_globals_definition);
			result = general_properties->scariness >= sglobals->scary_target_threshold;
		}
	}

	return result;
}

bool actor_prop_is_majorly_scary(long pref_index)
{
	prop_ref_datum *pref = PROP_REF_GET(pref_index);
	prop_datum *prop = PROP_GET(pref->prop_index);
	bool result = false;

	if (prop->actor_index != NONE)
	{
		result = actor_is_majorly_scary(prop->actor_index);
	}

	return result;
}

bool actor_prop_has_scary_weapon(long pref_index)
{
	prop_ref_datum *pref = PROP_REF_GET(pref_index);
	bool result = false;

	if (TEST_BIT(_object_mask_unit, object_get_type(pref->object_index)))
	{
		result = unit_has_scary_weapon(pref->object_index);
	}

	return result;
}

static bool unit_has_scary_weapon(long unit_index)
{
	long weapon_index = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_set.weapon_indices[_unit_weapon_set_primary]);
	bool result = false;

	if (weapon_index != NONE)
	{
		s_game_globals *game_globals = scenario_get_game_globals();

		if (game_globals->ai_globals.count > 0)
		{
			s_ai_globals_definition *sglobals = TAG_BLOCK_GET_ELEMENT(&game_globals->ai_globals, 0, s_ai_globals_definition);
			weapon_datum *weapon = weapon_get(weapon_index);
			weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
			match_assert(THIS_FILE, 3571, weapon_definition);
			result = weapon_definition->weapon.scariness >= sglobals->scary_weapon_threshold;
		}
	}

	return result;
}

bool actor_has_scary_weapon(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	bool result = false;

	if (actor->meta.unit_index != NONE)
	{
		result = unit_has_scary_weapon(actor->meta.unit_index);
	}

	return result;
}

void set_scariness(long actor_index, prop_ref_datum const *pref, prop_datum const *cprop, prop_view *view)
{
	actor_datum *actor = actor_get(actor_index);
	real target_scariness = 0.0f;

	match_assert(THIS_FILE, 3618, view!= NULL);
	match_assert(THIS_FILE, 3619, cprop != NULL);

	if (cprop->actor_index != NONE)
	{
		actor_datum *other_actor = actor_get(cprop->actor_index);
		target_scariness = other_actor->input.scariness;
	}
	else
	{
		target_scariness = actor_get_inherent_scariness(pref->object_index);
	}

	view->scariness = MAX(0.0f, target_scariness - actor->input.scariness);
}

void actor_perception_set_target(long actor_index, long best_target_prop_index)
{
	actor_datum *actor = actor_get(actor_index);
	long old_target_prop_index = actor->target.target_prop_index;
	actor->target.target_prop_index = best_target_prop_index;

	if (old_target_prop_index != NONE)
	{
		prop_ref_datum *old_pref = PROP_REF_GET(old_target_prop_index);
		prop_view *old_view = prop_view_get(old_pref);

		if (old_view != NULL)
		{
			old_view->target_weight = actor_compute_prop_target_weight(actor_index, old_target_prop_index);
		}
	}

	if (best_target_prop_index != NONE)
	{
		prop_ref_datum *new_pref = PROP_REF_GET(best_target_prop_index);
		prop_view *new_view = prop_view_get(new_pref);

		if (new_view != NULL)
		{
			new_view->target_weight = actor_compute_prop_target_weight(actor_index, actor->target.target_prop_index);
		}
	}
}

bool actor_situation_try_new_target(long actor_index, long new_pref_index)
{
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *new_pref = PROP_REF_GET(new_pref_index);
	prop_ref_datum *target_pref = actor->target.target_prop_index == NONE ? NULL : PROP_REF_GET(actor->target.target_prop_index);
	bool changed_target = false;
	prop_view *view = prop_view_get(new_pref);

	if (view != NULL)
	{
		view->target_weight = actor_compute_prop_target_weight(actor_index, new_pref_index);

		if (view->target_weight > 0.0f)
		{
			match_assert(THIS_FILE, 3687, pref_enemy(new_pref));

			if (target_pref == NULL || view->target_weight >= pref_target_weight(target_pref))
			{
				actor_perception_set_target(actor_index, new_pref_index);
				changed_target = true;
			}
		}
	}

	return changed_target;
}

bool actor_perception_friend_prop_is_attacking(long actor_index, long friend_prop_index, real_vector3d *attack_vector)
{
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *friend_pref = PROP_REF_GET(friend_prop_index);
	prop_datum *friend_prop = PROP_GET(friend_pref->prop_index);
	prop_state *friend_state = prop_state_get(friend_pref);
	bool attacking = false;

	match_assert(THIS_FILE, 3711, !pref_enemy(friend_pref) && !pref_dead(friend_pref));

	if (friend_prop->swarm)
	{
		attacking = false;
	}
	else if (friend_prop->player)
	{
		unit_datum *unit = unit_get(friend_prop->object_index);

		if (unit->unit.player_index != NONE)
		{
			ai_player_state *player_state = ai_player_state_get(unit->unit.player_index);

			if (player_state != NULL)
			{
				/* an original bug: last_shooting_time is 0 before the first shot, so at the start of a map the player counts as shooting */
				attacking = friend_state->shooting || (game_time_get() - player_state->last_shooting_time < game_seconds_to_ticks_round(2.5f));
				unit_get_aiming_vector(friend_pref->object_index, attack_vector);

				if (!attacking && actor->situation.known_enemies > 0)
				{
					actor_prop_ref_iterator iterator;
					actor_prop_ref_iterator_new(&iterator, actor_index);
					prop_ref_datum *enemy_pref;

					while ((enemy_pref = actor_prop_ref_iterator_next(&iterator)) != NULL)
					{
						if (enemy_pref->status >= _prop_status_acknowledged && PROP_GET(enemy_pref->prop_index)->enemy)
						{
							prop_state *enemy_state = prop_state_get(enemy_pref);
							real_vector3d vector_from_friend_to_enemy;
							vector_from_points3d(&friend_state->body_position, &enemy_state->body_position, &vector_from_friend_to_enemy);

							if (normalize3d(&vector_from_friend_to_enemy) > 0.0f && dot_product3d(attack_vector, &vector_from_friend_to_enemy) > 0.5f)
							{
								attacking = true;
								break;
							}
						}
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

short actor_perception_aiming_vector_test_blockage(real_point3d const *source_position, real_vector3d const *source_vector, real_point3d const *friend_position, real_vector3d *friend_direction_to_aiming_vector, real *distance_to_friend_ref)
{
	short occlusion = _actor_aiming_clear;

	if (distance_to_friend_ref != NULL)
	{
		*distance_to_friend_ref = 0.0f;
	}
	if (friend_direction_to_aiming_vector != NULL)
	{
		*friend_direction_to_aiming_vector = *global_zero_vector3d;
	}

	real_vector2d source_planar_direction = *(real_vector2d const *)source_vector;

	if (normalize2d(&source_planar_direction) > 0.0f)
	{
		real_vector3d friend_vector;
		vector_from_points3d(source_position, friend_position, &friend_vector);
		real planar_dist_to_friend = magnitude2d((real_vector2d *)&friend_vector);

		if (distance_to_friend_ref != NULL)
		{
			*distance_to_friend_ref = planar_dist_to_friend;
		}

		real t_to_friend = dot_product2d((real_vector2d *)&friend_vector, &source_planar_direction);

		if (t_to_friend > 0.8660254f * planar_dist_to_friend)
		{
			real_vector3d friend_perpendicular_vector;
			point_from_line3d((real_point3d *)&friend_vector, source_vector, -t_to_friend, (real_point3d *)&friend_perpendicular_vector);

			if (friend_direction_to_aiming_vector != NULL)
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
				real friend_horizontal_dist_sq = magnitude_squared2d((real_vector2d *)&friend_perpendicular_vector);

				if (friend_horizontal_dist_sq < 0.36f)
				{
				}
				else if (friend_horizontal_dist_sq < 1.21f)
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
	actor->emotions.instantaneous_danger = 0.0f;

	s_game_globals *game_globals_data = scenario_get_game_globals();

	if (game_globals_data != NULL && game_globals_data->ai_globals.count > 0)
	{
		s_ai_globals_definition *sglobals = TAG_BLOCK_GET_ELEMENT(&game_globals_data->ai_globals, 0, s_ai_globals_definition);

		if (threat_level >= _prop_class_damaging_enemy)
		{
			real extended_body_threshold = 0.25f;
			real extended_shield_threshold = 0.25f;
			character_vitality_properties *vitality_properties = character_definition_vitality_properties_get(actor->meta.character_definition_index);

			if (vitality_properties != NULL)
			{
				if (vitality_properties->extended_body_damage_threshold > 0.0f)
				{
					extended_body_threshold = vitality_properties->extended_body_damage_threshold;
				}

				if (vitality_properties->extended_shield_damage_threshold > 0.0f)
				{
					extended_shield_threshold = vitality_properties->extended_shield_damage_threshold;
				}
			}

			if (actor->input.recent_body_damage > extended_body_threshold)
			{
				actor->emotions.instantaneous_danger = sglobals->danger_body_extended_damage;
			}
			else if (actor->input.recent_body_damage > 0.0f)
			{
				actor->emotions.instantaneous_danger = sglobals->danger_body_damage;
			}
			else if (actor->input.recent_shield_damage > extended_shield_threshold)
			{
				actor->emotions.instantaneous_danger = sglobals->danger_shield_extended_damage;
			}
			else
			{
				actor->emotions.instantaneous_danger = sglobals->danger_shield_damage;
			}
		}
		else if (threat_level >= _prop_class_very_close_enemy)
		{
			actor->emotions.instantaneous_danger = sglobals->danger_extremely_close;
		}
		else if (threat_level >= _prop_class_attacking_enemy)
		{
			actor->emotions.instantaneous_danger = sglobals->danger_shooting_at;
		}
		else if (threat_level >= _prop_class_dangerous_enemy)
		{
			actor->emotions.instantaneous_danger = sglobals->danger_shooting_near;
		}
		else if (threat_level >= _prop_class_potentially_dangerous_enemy)
		{
			actor->emotions.instantaneous_danger = sglobals->danger_broadly_facing;
		}
		else
		{
			actor->emotions.instantaneous_danger = 0.0f;
		}
	}

	real fear_approach_fraction;

	if (actor->emotions.instantaneous_danger > actor->emotions.perceived_danger)
	{
		fear_approach_fraction = exp(-0.6931472f / (real)game_seconds_to_ticks_round(0.25f));
	}
	else
	{
		fear_approach_fraction = exp(-0.6931472f / (real)game_seconds_to_ticks_round(1.0f));
	}

	actor->emotions.perceived_danger = actor->emotions.perceived_danger + (1.0f - fear_approach_fraction) * (actor->emotions.instantaneous_danger - actor->emotions.perceived_danger);

	if (game_team_is_enemy(actor->meta.team_index, _campaign_team_player)
		|| actor->input.root_vehicle_index != NONE
		|| actor->state.berserk
		|| actor->commands.first_command_script_index != NONE
		|| actor_executing(actor_index, _retreat_behavior)
		|| actor_executing(actor_index, _melee_charge_behavior)
		|| actor_executing(actor_index, _melee_leaping_charge_behavior))
	{
		actor->emotions.crouch_blocking_line_of_fire = false;
		actor->emotions.crouch_blocking_player_line_of_fire = false;
		actor->emotions.crouch_friends_in_line_of_fire = false;
		actor->emotions.moving_into_player_line_of_fire = false;
		actor->emotions.moving_into_player_line_of_fire_timer = 0;
		actor->emotions.crouch_timer = 0;
	}
	else
	{
		actor_prop_ref_iterator prop_iterator;
		prop_ref_datum *pref;
		bool discard_position = false;
		bool player_blocked = false;
		bool has_target_vector = target_get_prop_class(actor) > _prop_class_visible_enemy;
		real_vector3d target_aiming_vector;

		if (has_target_vector)
		{
			prop_view *view = prop_view_get(actor->target.target_prop_index);

			if (view != NULL)
			{
				target_aiming_vector = view->actor_to_prop;
			}
		}

		if (actor->state.combat_status > _actor_combat_status_definite)
		{
			actor_prop_ref_iterator_new(&prop_iterator, actor_index);

			while ((pref = actor_prop_ref_iterator_next(&prop_iterator)) != NULL)
			{
				prop_state *state = prop_state_get(pref);

				if (!PROP_GET(pref->prop_index)->enemy
					&& !prop_state_get(pref)->dead
					&& !PROP_GET(pref->prop_index)->swarm
					&& (PROP_GET(pref->prop_index)->player || state->vehicle_index == NONE))
				{
					real_vector3d aiming_vector;
					bool friend_is_attacking = actor_perception_friend_prop_is_attacking(actor_index, prop_iterator.index, &aiming_vector);

					if (friend_is_attacking)
					{
						bool player_is_firing = false;
						real_vector3d offset = { 0.0f, 0.0f, 0.0f };
						short current_blockage = actor_perception_aiming_vector_test_blockage(&state->body_position, &aiming_vector, &actor->input.position.body_position, &offset, NULL);

						if (current_blockage >= _actor_aiming_occluded)
						{
							actor->emotions.crouch_blocking_line_of_fire = true;

							if (PROP_GET(pref->prop_index)->player)
							{
								actor->emotions.crouch_blocking_player_line_of_fire = true;
								player_blocked = true;
							}
						}

						if (state->shooting)
						{
							player_is_firing = true;
						}
						else
						{
							unit_datum *unit = unit_get(pref->object_index);

							if (unit->unit.player_index != NONE)
							{
								ai_player_state *player_state = ai_player_state_get(unit->unit.player_index);

								if (player_state != NULL)
								{
									/* an original bug: true at the start of a map, too, because last_shooting_time is 0 before the first shot */
									player_is_firing = (game_time_get() - player_state->last_shooting_time < game_seconds_to_ticks_round(2.5f));
								}
							}
						}

						if (PROP_GET(pref->prop_index)->player && player_is_firing && magnitude_squared3d(&offset) < 1.0f && actor->control.moving)
						{
							real_vector3d move_dir = actor->control.moving_towards_vector;

							if (normalize3d(&move_dir) > 0.0f)
							{
								real_point3d next_position;
								point_from_line3d(&actor->input.position.body_position, &move_dir, 0.4f, &next_position);
								short next_blockage = actor_perception_aiming_vector_test_blockage(&state->body_position, &aiming_vector, &next_position, NULL, NULL);
								short max_blockage = MAX(next_blockage, current_blockage);

								if (max_blockage >= _actor_aiming_occluded)
								{
									real move_dot = dot_product3d(&move_dir, &offset);
									real dot_threshold = magnitude_squared3d(&offset) < 0.25f ? 0.0f : 0.8660254f;

									if (move_dot > dot_threshold)
									{
										actor->emotions.moving_into_player_line_of_fire = true;
										discard_position = true;
									}
								}
							}
						}
					}

					if (has_target_vector && actor_perception_aiming_vector_test_blockage(&actor->input.position.body_position, &target_aiming_vector, &state->body_position, NULL, NULL) >= _actor_aiming_blocked)
					{
						actor->emotions.crouch_friends_in_line_of_fire = true;
					}
				}
			}
		}

		if (discard_position)
		{
			actor_discard_firing_position(actor_index, actor->firing_positions.current_position_index, true);
			actor_path_clear(actor_index);
			actor->emotions.moving_into_player_line_of_fire_timer = (short)game_seconds_to_ticks_round(1.0f);
		}
		else if (actor->emotions.moving_into_player_line_of_fire_timer > 0)
		{
			actor->emotions.moving_into_player_line_of_fire_timer--;
		}
		else
		{
			actor->emotions.moving_into_player_line_of_fire = false;
		}

		if (player_blocked || discard_position)
		{
			actor->emotions.crouch_timer = (short)game_seconds_to_ticks_round(1.5f);
		}
		else if (actor->emotions.crouch_timer > 0)
		{
			actor->emotions.crouch_timer -= 1;
		}
		else
		{
			actor->emotions.crouch_blocking_player_line_of_fire = false;
			actor->emotions.moving_into_player_line_of_fire = false;
			actor->emotions.crouch_blocking_line_of_fire = false;
			actor->emotions.crouch_friends_in_line_of_fire = false;
		}
	}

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

real get_awareness_delta(long actor_index, long prop_index, short perception)
{
	real awareness_delta = 0.0f;
	character_perception_properties *perception_properties = actor_perception_properties_get(actor_index);

	if (perception_properties != NULL)
	{
		prop_ref_datum *pref = PROP_REF_GET(prop_index);
		short acknowledgement_speed;

		switch (pref->type)
		{
		case _prop_type_friend:
		case _prop_type_danger_zone:
		case _prop_type_vehicle:
		case _prop_type_interesting_object:
			awareness_delta = 1.0f;
			break;

		case _prop_type_enemy:
			{
				prop_state *state = prop_state_get(pref);

				if (state->vehicle_index != NONE)
				{
					awareness_delta = 1.0f;
					break;
				}
			}
			// fall through

		case _prop_type_neutral_body:
		case _prop_type_enemy_body:
		case _prop_type_friend_body:
			{
				short knowledge_type = actor_get_perception_knowledge(actor_index, prop_index);

				match_assert(THIS_FILE, 4177, (knowledge_type >= 0) && (knowledge_type < NUMBER_OF_ACTOR_KNOWLEDGE_TYPES));
				match_assert(THIS_FILE, 4178, (perception >= 0) && (perception < NUMBER_OF_ACTOR_PERCEPTION_TYPES));

				acknowledgement_speed = global_awareness_delta_table[knowledge_type][perception];

				switch (acknowledgement_speed)
				{
				case _actor_acknowledgement_never:
					awareness_delta = 0.0f;
					break;

				case _actor_acknowledgement_slow:
					if (perception_properties->awareness_time_slow > 0.0f)
					{
						awareness_delta = game_tick_length() / perception_properties->awareness_time_slow;
					}
					else
					{
						awareness_delta = 1.0f;
					}
					break;

				case _actor_acknowledgement_default:
					if (perception_properties->awareness_time_default > 0.0f)
					{
						awareness_delta = game_tick_length() / perception_properties->awareness_time_default;
					}
					else
					{
						awareness_delta = 1.0f;
					}
					break;

				case _actor_acknowledgement_fast:
					if (perception_properties->awareness_time_fast > 0.0f)
					{
						awareness_delta = game_tick_length() / perception_properties->awareness_time_fast;
					}
					else
					{
						awareness_delta = 1.0f;
					}
					break;

				case _actor_acknowledgement_instant:
					awareness_delta = 1.0f;
					break;

				default:
					match_unreachable(THIS_FILE, 4225);
					break;
				}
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

		if (view != NULL)
		{
			return view->prop_class;
		}
	}

	return _prop_class_none;
}

void debug_render_vehicle_interest(void)
{
	actor_iterator iterator;
	actor_iterator_new(&iterator, true);
	actor_datum *actor;

	while ((actor = actor_iterator_next(&iterator)) != NULL)
	{
		if (actor->memory.player_index_interested != NONE)
		{
			ai_player_state *player_state = &g_ai_players[actor->memory.player_index_interested];

			if (player_state->player_index != NONE)
			{
				player_datum *player = player_get(player_state->player_index);

				if (player->unit_index != NONE)
				{
					unit_datum *player_unit = unit_get(player->unit_index);
					real_argb_color const *color;

					if (actor->memory.player_interested_ticks > game_seconds_to_ticks_round(k_vehicle_interest_min_seconds))
					{
						color = global_real_argb_red;
					}
					else
					{
						color = global_real_argb_yellow;
					}

					render_debug_line(true, &actor->input.position.head_position, &player_unit->object.bounding_sphere_center, color);
					real_point3d stack_base = actor->input.position.head_position;
					ai_debug_drawstack_setup(&stack_base);
					render_debug_string_at_point(ai_debug_drawstack(), csnzprintf(temporary, sizeof(temporary), "uninterested ticks: %i", actor->memory.player_uninterested_ticks), color);
					render_debug_string_at_point(ai_debug_drawstack(), csnzprintf(temporary, sizeof(temporary), "interested ticks: %i", actor->memory.player_interested_ticks), color);
				}
			}
		}
	}
}
