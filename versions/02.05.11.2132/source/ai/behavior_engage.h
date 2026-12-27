#ifndef __BEHAVIOR_ENGAGE_H__
#define __BEHAVIOR_ENGAGE_H__
#pragma once

/* ---------- forward declarations */

struct behavior_state;

/* ---------- prototypes/BEHAVIOR_ENGAGE.CPP */

short danger_crouch_get_impulse(long actor_index, behavior_state *new_data);
short impulse_grenade_get_impulse(long actor_index, behavior_state *new_data);
short impulse_evasion_get_impulse(long actor_index, behavior_state *new_data);
short impulse_panic_get_impulse(long actor_index, behavior_state *new_data);
short behavior_engage_get_desire(long actor_index);
short behavior_engage_next(long actor_index, behavior_state *data, behavior_state *new_data);
bool behavior_engage_activate(long actor_index, behavior_state *data);

#endif // __BEHAVIOR_ENGAGE_H__
