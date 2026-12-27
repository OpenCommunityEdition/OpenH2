#ifndef __BEHAVIOR_FIGHT_H__
#define __BEHAVIOR_FIGHT_H__
#pragma once

/* ---------- forward declarations */

struct behavior_state;

/* ---------- prototypes/BEHAVIOR_FIGHT.CPP */

short behavior_fight_get_desire(long actor_index);
short behavior_fight_next(long actor_index, behavior_state *data, behavior_state *next_data);
bool behavior_fight_perform(long actor_index, behavior_state *state);
void behavior_fight_update(long actor_index, behavior_state *state);
void behavior_fight_control(long actor_index, behavior_state *data);

#endif // __BEHAVIOR_FIGHT_H__
