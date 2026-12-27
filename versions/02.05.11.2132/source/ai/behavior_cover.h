#ifndef __BEHAVIOR_COVER_H__
#define __BEHAVIOR_COVER_H__
#pragma once

/* ---------- forward declarations */

struct behavior_state;

/* ---------- prototypes/BEHAVIOR_COVER.CPP */

short danger_cover_get_impulse(long actor_index, behavior_state *new_data);
short behavior_cover_get_desire(long actor_index);
short behavior_cover_next(long actor_index, behavior_state *data, behavior_state *new_data);
bool behavior_cover_perform(long actor_index, behavior_state *state);
void behavior_cover_update(long actor_index, behavior_state *state);
void behavior_cover_control(long actor_index, behavior_state *state);
bool behavior_cover_activate(long actor_index, behavior_state *state);
void behavior_cover_deactivate(long actor_index, behavior_state *data);

#endif // __BEHAVIOR_COVER_H__
