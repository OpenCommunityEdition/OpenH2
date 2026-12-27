#ifndef __PATHFINDING_UTILITIES_H__
#define __PATHFINDING_UTILITIES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct ai_point3d;
struct prop_state;

/* ---------- prototypes */

void prop_find_pathfinding_location(long pref_index);
void object_get_pathfinding_location(long object_index, long *sector_ref, ai_point3d *position_ref);
void actor_find_pathfinding_location(long actor_index);
bool biped_pathfinding_available(long biped_index);
bool creature_pathfinding_available(long creature_index);
bool object_pathfinding_available(long object_index);
bool object_pathfinding_immediate(long object_index);
bool actor_pathfinding_available(long actor_index);
void prop_find_pathfinding_location_internal(long object_index, prop_state *state);

#endif // __PATHFINDING_UTILITIES_H__
