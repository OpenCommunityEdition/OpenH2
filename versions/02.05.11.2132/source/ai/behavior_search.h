#ifndef __BEHAVIOR_SEARCH_H__
#define __BEHAVIOR_SEARCH_H__
#pragma once

/* ---------- forward declarations */

struct behavior_state;
struct uncover_behavior_state_data;

/* ---------- prototypes/BEHAVIOR_SEARCH.CPP */

short behavior_find_pursuit_get_desire(long actor_index);
bool find_pursuit_position(long actor_index, long prop_ref_index, uncover_behavior_state_data *uncover_data);
short behavior_find_pursuit_next(long actor_index, behavior_state *data, behavior_state *new_data);
bool behavior_find_pursuit_perform(long actor_index, behavior_state *data);
void behavior_find_pursuit_control(long actor_index, behavior_state *data);
short behavior_search_get_desire(long actor_index);
short behavior_search_next(long actor_index, behavior_state *data, behavior_state *new_data);
bool behavior_search_activate(long actor_index, behavior_state *data);
short behavior_search_decide(long actor_index, short layer, behavior_state *new_state_data);

#endif // __BEHAVIOR_SEARCH_H__
