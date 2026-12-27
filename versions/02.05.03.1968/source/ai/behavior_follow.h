#ifndef __BEHAVIOR_FOLLOW_H__
#define __BEHAVIOR_FOLLOW_H__
#pragma once

/* ---------- forward declarations */

struct behavior_state;

/* ---------- prototypes/BEHAVIOR_FOLLOW.CPP */

short behavior_follow_get_desire(long actor_index);
short behavior_follow_next(long actor_index, behavior_state *data, behavior_state *next_data);
bool behavior_follow_perform(long actor_index, behavior_state *data);
void behavior_follow_update(long actor_index, behavior_state *state);
void behavior_follow_control(long actor_index, behavior_state *data);

#endif // __BEHAVIOR_FOLLOW_H__
