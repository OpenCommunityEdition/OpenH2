#ifndef __ACTOR_STIMULUS_H__
#define __ACTOR_STIMULUS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

union real_point3d;
union real_vector3d;

/* ---------- prototypes */

void actor_stimulus_switched_danger_zone(long actor_index, long pref_index);
void stimuli_refresh(long actor_index, long prop_index);
void actor_stimulus_damage(long actor_index, short damage_type, long prop_index, real damage_fraction, real_vector3d const *damage_velocity);
void actor_stimulus_vehicle_eviction(long actor_index, long player_index);
void actor_stimulus_clear(long actor_index);
void actor_stimulus_bumped(long actor_index, long prop_index);
void actor_stimulus_environmental_noise(long actor_index, long object_index, real_point3d const *position, short count);
void actor_stimulus_heard_shooting(long actor_index, long prop_index, long actor_source_index);
void actor_stimulus_prop_fleeing(long actor_index, long friend_index);
void actor_stimulus_prop_just_killed(long actor_index, long prop_index, long prop_actor_index);
void actor_stimulus_weapon_detonation(long actor_index, long object_index, real_point3d const *position, short count);
void actor_stimulus_weapon_impact(long actor_index, long object_index, real_point3d const *position, short count);
void actor_stimulus_prop_acknowledged(long actor_index, long prop_index, bool first_acknowledgement);
void actor_stimulus_prop_sound(long actor_index, long pref_index, bool first_acknowledgement);

#endif // __ACTOR_STIMULUS_H__
