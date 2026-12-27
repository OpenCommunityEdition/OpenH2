#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\actor_perception.cpp"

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
int __cdecl perception_qsort_compare_tracks(void const *p1, void const *p2);
void update_prop_timers(prop_ref_datum *pref);
void actor_visibility_test_frustum(long actor_index, real_vector3d *relative_position, real_vector3d *forward, real_vector3d *left, real_vector3d *up, real vision_distance, real perception_factor, real *full_vision_distance, real *partial_vision_distance);
static short facing_category(real_vector3d *actor_to_prop, real_vector3d *facing_vector, real distance);
void actor_perception_player_state_refresh(long actor_index, long pref_index);
void prop_status_refresh(long actor_index, long pref_index, actor_position_data *sense_position, actor_position_data *target_data);
static void actor_perception_assess_projectile_danger(long actor_index, long pref_index);
static bool actor_perception_assess_vehicle_danger(long actor_index, long pref_index);
bool destroyed_vehicle_is_dangerous(long object_index, short *ticks);
static bool actor_perception_assess_suicide_danger(long actor_index, long pref_index);
void actor_perception_refresh_danger_zone(long actor_index);
long actor_perception_find_killer_prop_index(long actor_index, long killed_unit_index, bool skip_friendlies);
long actor_perception_find_recent_damaging_prop_ref_index(long actor_index, bool skip_friendlies);
void actor_situation_combat_status_update(long actor_index);
void actor_target_update(long actor_index);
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

void actor_perception_update(long actor_index);

short prop_update_salience(prop_ref_datum *pref)
{
	prop_datum *prop = PROP_GET(pref->prop_index);
	pref->salience = prop->importance;
	return pref->salience;
}

void actor_acknowledged_props_update(long actor_index);

int __cdecl perception_qsort_compare_tracks(void const *p1, void const *p2)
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

void actor_perception_player_state_refresh(long actor_index, long pref_index)
{
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *pref = PROP_REF_GET(pref_index);
	prop_datum *prop = PROP_GET(pref->prop_index);

	actor->memory.player_looking_at_me = false;

	if (!prop->enemy && pref->distance < 3.0f && pref->visibility >= _actor_perception_unmistakable)
	{
		match_assert(THIS_FILE, 1594, TEST_BIT(_object_mask_unit, object_get_type(pref->object_index)));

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

void prop_status_refresh(long actor_index, long pref_index, actor_position_data *sense_position, actor_position_data *target_data);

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

bool destroyed_vehicle_is_dangerous(long object_index, short *ticks)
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

void actor_perception_refresh_danger_zone(long actor_index);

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

		match_assert(THIS_FILE, 2415, damaging_prop_ref_index != 0x00000000);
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

void actor_situation_combat_status_update(long actor_index);

void actor_situation_update(long actor_index);

void actor_target_update(long actor_index);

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
	else if (match_assert_return(THIS_FILE, 3322, view)->currently_damaging_me)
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
		match_vassert(THIS_FILE, 3380, false, "unknown prop class");
	}

	if (view != NULL)
	{
		view->prop_class = prop_class;
	}

	return prop_class;
}

void set_awareness(prop_ref_datum *pref, prop_view *view)
{
	match_assert(THIS_FILE, 3394, view != NULL);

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
				match_assert(THIS_FILE, 3454, general_properties);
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
						match_assert(THIS_FILE, 3486, vehicle_definition);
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

bool actor_is_majorly_scary(long actor_index);

bool actor_prop_is_majorly_scary(long pref_index);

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
			match_assert(THIS_FILE, 3572, weapon_definition);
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

	match_assert(THIS_FILE, 3619, view!= NULL);
	match_assert(THIS_FILE, 3620, cprop != NULL);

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

__declspec(noinline) void actor_perception_set_target(long actor_index, long best_target_prop_index)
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
			match_assert(THIS_FILE, 3688, pref_enemy(new_pref));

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

	match_assert(THIS_FILE, 3712, !pref_enemy(friend_pref) && !pref_dead(friend_pref));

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

short actor_perception_aiming_vector_test_blockage(real_point3d const *source_position, real_vector3d const *source_vector, real_point3d const *friend_position, real_vector3d *friend_direction_to_aiming_vector, real *distance_to_friend_ref);

void actor_emotion_update(long actor_index);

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
				match_assert(THIS_FILE, 4179, (perception >= 0) && (perception < NUMBER_OF_ACTOR_PERCEPTION_TYPES));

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
					match_unreachable(THIS_FILE, 4226);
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

void debug_render_vehicle_interest(void);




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
