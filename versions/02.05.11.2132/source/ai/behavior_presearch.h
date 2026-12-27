#ifndef __BEHAVIOR_PRESEARCH_H__
#define __BEHAVIOR_PRESEARCH_H__
#pragma once

/* ---------- forward declarations */

struct behavior_state;

/* ---------- prototypes/BEHAVIOR_PRESEARCH.CPP */

short presearch_uncover_get_impulse(long actor_index, behavior_state *new_data);
short impulse_grenade_uncover_get_impulse(long actor_index, behavior_state *new_data);
short behavior_presearch_get_desire(long actor_index);
short behavior_presearch_next(long actor_index, behavior_state *data, behavior_state *new_data);
bool behavior_presearch_activate(long actor_index, behavior_state *data);
void behavior_presearch_deactivate(long actor_index, behavior_state *data);

#endif // __BEHAVIOR_PRESEARCH_H__
