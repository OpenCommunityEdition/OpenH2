#ifndef __BEHAVIOR_IDLE_H__
#define __BEHAVIOR_IDLE_H__
#pragma once

/* ---------- forward declarations */

struct behavior_state;

/* ---------- prototypes/BEHAVIOR_IDLE.CPP */

short behavior_idle_get_desire(long actor_index);
short behavior_idle_next(long actor_index, behavior_state *data, behavior_state *new_data);
bool behavior_idle_activate(long actor_index, behavior_state *data);

#endif // __BEHAVIOR_IDLE_H__
