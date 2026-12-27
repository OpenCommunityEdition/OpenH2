#ifndef __ACTOR_PERCEPTION_H__
#define __ACTOR_PERCEPTION_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "scenario/scenario.h"

/* ---------- constants */

enum
{
	_actor_perception_none = 0,
	_actor_perception_partial,
	_actor_perception_full,
	_actor_perception_unmistakable,
	NUMBER_OF_ACTOR_PERCEPTION_TYPES
};

/* ---------- forward declarations */

struct actor_datum;
struct actor_position_data;
struct location;
struct prop_datum;
struct prop_ref_datum;
struct prop_view;
union real_point3d;
union real_vector3d;

/* ---------- prototypes */

void actor_perception_update(long actor_index);
short prop_update_salience(prop_ref_datum *pref);
void actor_acknowledged_props_update(long actor_index);
void update_prop_timers(prop_ref_datum *pref);
short actor_visibility_at_point(long actor_index, actor_position_data *sense_position, real_point3d const *position, char lighting, short line_of_sight, bool use_frustum, bool store_debugging_information, short combat_knowledge_type);
short actor_get_perception_knowledge(long actor_index, long prop_index);
void actor_get_vision_distances(long actor_index, real maximum_vision_distance, real perception_factor, real horizontal_angle, real *full_distance_reference, real *partial_distance_reference);
short actor_audibility_at_point(long actor_index, actor_position_data *sense_position, real_point3d const *position, location const *location, short sound_volume, real perception_factor, short line_of_sight);
void actor_perception_find_target_data(long object_index, actor_position_data *target_data);
void actor_perception_find_sense_position(long actor_index, real_point3d const *position, actor_position_data *sense_position);
void force_prop_position_refresh(long actor_index, long pref_index);
void actor_prop_state_refresh(long actor_index, long pref_index, actor_position_data *sense_position, actor_position_data *target_data, bool forced_position_update);
void prop_status_refresh(long actor_index, long pref_index, actor_position_data *sense_position, actor_position_data *target_data);
bool actor_expected_acknowledgement(long actor_index, long prop_index);
long actor_perception_find_killer_prop_index(long actor_index, long killed_unit_index, bool skip_friendlies);
long actor_perception_find_recent_damaging_prop_ref_index(long actor_index, bool skip_friendlies);
bool actor_perception_perceive_prop(long actor_index, long object_index, long pref_index, long friend_actor_index, long friend_pref_index);
void actor_perception_forget_recent_damage(long actor_index);
void actor_perception_retreat_successful(long actor_index);
void actor_perception_unreachable(long actor_index, long pref_index, bool unreachable);
void actor_perception_tried_to_uncover(long actor_index, long prop_index);
void actor_perception_tried_to_search(long actor_index, long prop_index);
void actor_perception_abandoned_search(long actor_index, long prop_index);
bool actor_compute_prop_unopposable(long actor_index, long prop_index);
real actor_compute_prop_target_weight(long actor_index, long pref_index);
void actor_situation_update_target_status(long actor_index);
void actor_situation_combat_status_update(long actor_index);
void actor_situation_update(long actor_index);
short set_prop_class(prop_ref_datum *pref);
void set_awareness(prop_ref_datum *pref, prop_view *view);
real actor_get_inherent_scariness(long object_index);
void set_scariness(long actor_index, prop_ref_datum const *pref, prop_datum const *cprop, prop_view *view);
void actor_perception_set_target(long actor_index, long best_target_prop_index);
bool actor_situation_try_new_target(long actor_index, long prop_index);
bool actor_perception_friend_prop_is_attacking(long actor_index, long friend_prop_index, real_vector3d *attack_vector);
short actor_perception_aiming_vector_test_blockage(real_point3d const *source_position, real_vector3d const *source_vector, real_point3d const *friend_position, real_vector3d *friend_direction_to_aiming_vector);
void actor_emotion_update(long actor_index);
void actor_berserk(long actor_index, bool berserk);
real get_awareness_delta(long actor_index, long prop_index, short perception);
short target_get_prop_class(actor_datum *actor);
short target_get_last_visible_time(actor_datum *actor);

#endif // __ACTOR_PERCEPTION_H__
