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

enum
{
	_perception_modality_intuition = 0,
	_perception_modality_sight,
	_perception_modality_sound,
	_perception_modality_speech,
	_perception_modality_bump,
	k_perception_modality_count
};

/* ---------- forward declarations */

struct actor_datum;
struct actor_position_data;
struct location;
union real_point3d;
union real_vector3d;

/* ---------- prototypes */

short target_get_prop_class(actor_datum *actor);
short actor_perception_aiming_vector_test_blockage(real_point3d const *source_position, real_vector3d const *source_vector, real_point3d const *friend_position, real_vector3d *friend_direction_to_aiming_vector, real *distance_to_friend_ref);
void actor_perception_unreachable(long actor_index, long pref_index, bool unreachable);
real actor_compute_prop_target_weight(long actor_index, long pref_index);
short actor_visibility_at_point(long actor_index, actor_position_data *sense_position, real_point3d const *position, real_point3d const *secondary_position, char lighting, short line_of_sight, bool use_frustum, bool store_debugging_information, short combat_knowledge_type, bool *out_of_range);
short actor_get_perception_knowledge(long actor_index, long prop_index);
void actor_get_vision_distances(long actor_index, real maximum_vision_distance, real perception_factor, real horizontal_angle, real *full_distance_reference, real *partial_distance_reference);
short actor_audibility_at_point(long actor_index, actor_position_data *sense_position, real_point3d const *position, location const *location, short sound_volume, real perception_factor, short line_of_sight);
void actor_perception_find_target_data(long object_index, actor_position_data *target_data);
bool actor_perception_find_sense_position(long actor_index, real_point3d const *position, actor_position_data *sense_position);
void force_prop_position_refresh(long actor_index, long pref_index);
void actor_prop_state_refresh(long actor_index, long pref_index, actor_position_data *sense_position, actor_position_data *target_data, bool forced_position_update);
void actor_perception_forget_recent_damage(long actor_index);
void actor_compute_prop_target_weight_all(long actor_index);
void actor_situation_update(long actor_index);
real actor_get_inherent_scariness(long object_index);
bool actor_is_majorly_scary(long actor_index);
bool actor_prop_is_majorly_scary(long pref_index);
bool actor_prop_has_scary_weapon(long pref_index);
bool actor_has_scary_weapon(long actor_index);
void actor_perception_set_target(long actor_index, long best_target_prop_index);
void actor_emotion_update(long actor_index);
void debug_render_vehicle_interest(void);
void actor_perception_update(long actor_index);
bool actor_perception_friend_prop_is_attacking(long actor_index, long friend_prop_index, real_vector3d *attack_vector);

#endif // __ACTOR_PERCEPTION_H__
