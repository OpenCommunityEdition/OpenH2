#ifndef __BEHAVIOR_SELF_PRESERVE_H__
#define __BEHAVIOR_SELF_PRESERVE_H__
#pragma once

/* ---------- forward declarations */

struct behavior_state;

/* ---------- prototypes/BEHAVIOR_SELF_PRESERVE.CPP */

short behavior_self_preservation_get_desire(long actor_index);
short behavior_self_preservation_next(long actor_index, behavior_state *data, behavior_state *new_data);
bool behavior_self_preservation_activate(long actor_index, behavior_state *data);
short behavior_self_preservation_decide(long actor_index, short layer, behavior_state *new_state_data);

#endif // __BEHAVIOR_SELF_PRESERVE_H__
