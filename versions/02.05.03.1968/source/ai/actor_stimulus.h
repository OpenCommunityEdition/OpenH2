#ifndef __ACTOR_STIMULUS_H__
#define __ACTOR_STIMULUS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

union real_point3d;
union real_vector3d;

/* ---------- prototypes */

void stimuli_refresh(long actor_index, long prop_index, bool newly_acknowledged, bool expected);
void actor_stimulus_damage(long actor_index, short damage_type, long prop_index, real damage_fraction, real_vector3d *damage_velocity);
void actor_stimulus_vehicle_eviction(long actor_index);
void actor_stimulus_clear(long actor_index);
void actor_stimulus_bumped(long actor_index, long prop_index);
void actor_stimulus_environmental_noise(long actor_index, long object_index, real_point3d const *position, short count);
void actor_stimulus_heard_shooting(long actor_index, long prop_index, long actor_source_index);
void actor_stimulus_prop_fleeing(long actor_index, long friend_index);
void actor_stimulus_prop_just_killed(long actor_index, long prop_index, long prop_actor_index);
void actor_stimulus_weapon_detonation(long actor_index, long object_index, real_point3d const *position, short count);
void actor_stimulus_weapon_impact(long actor_index, long object_index, real_point3d const *position, short count);
void actor_stimulus_prop_acknowledged(long actor_index, long prop_index, bool reappearance, bool expected);
void actor_stimulus_surprise(long actor_index, short surprise_level, long prop_index, real_vector3d const *surprise_vector);
void actor_stimulus_suspicion(long actor_index, short suspicion_combat_status, long suspicion_timer);
void actor_stimulus_prop_sighted(long actor_index, long prop_index, bool new_enemy);
void actor_stimulus_enter_combat_found_body(long actor_index, long prop_index);
void actor_stimulus_enter_combat_perceived_enemy(long actor_index, long prop_index);
void actor_stimulus_enter_combat_friend_in_combat(long actor_index, long prop_index, long friend_actor_index);
void actor_stimulus_was_surprised(long actor_index);
void actor_stimulus_noticed_danger_zone(long actor_index, short danger_type, short danger_hostility, long danger_object_index, real_point3d const *position);
void actor_stimulus_maneuvering(long actor_index, bool advancing, bool flee);
void actor_stimulus_abandon_stationary_facing(long actor_index);

#endif // __ACTOR_STIMULUS_H__
