#ifndef __BEHAVIOR_POSTCOMBAT_H__
#define __BEHAVIOR_POSTCOMBAT_H__
#pragma once

/* ---------- forward declarations */

struct behavior_state;

/* ---------- prototypes/BEHAVIOR_POSTCOMBAT.CPP */

short post_combat_behavior_next(long actor_index, behavior_state *state, behavior_state *new_data);
bool postcombat_behavior_perform(long actor_index, behavior_state *state);
void postcombat_behavior_update(long actor_index, behavior_state *state);
short behavior_shoot_corpse_get_desire(long actor_index);
bool behavior_shoot_corpse_activate(long actor_index, behavior_state *data);
void behavior_shoot_corpse_control(long actor_index, behavior_state *state);
short behavior_check_friend_get_desire(long actor_index);
void behavior_check_friend_control(long actor_index, behavior_state *state);
bool behavior_check_friend_activate(long actor_index, behavior_state *data);
short behavior_postcombat_next(long actor_index, behavior_state *data, behavior_state *new_data);
bool behavior_postcombat_activate(long actor_index, behavior_state *data);
short behavior_postcombat_get_desire(long actor_index);
short behavior_postcombat_decide(long actor_index, short layer, behavior_state *new_state_data);

#endif // __BEHAVIOR_POSTCOMBAT_H__
