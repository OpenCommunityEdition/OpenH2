#ifndef __BEHAVIOR_ROOT_H__
#define __BEHAVIOR_ROOT_H__
#pragma once

/* ---------- forward declarations */

struct behavior_state;

/* ---------- prototypes/BEHAVIOR_ROOT.CPP */

short dive_get_impulse(long actor_index, behavior_state *new_data);
short danger_avoid_get_impulse(long actor_index, behavior_state *new_data);
short behavior_root_get_desire(long actor_index);
short behavior_root_next(long actor_index, behavior_state *data, behavior_state *new_data);

#endif // __BEHAVIOR_ROOT_H__
