#ifndef __OBJECT_EARLY_MOVERS_H__
#define __OBJECT_EARLY_MOVERS_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"

/* ---------- forward declarations */

union real_vector3d;

/* ---------- prototypes */

void object_early_movers_initialize(void);
void object_early_movers_dispose(void);
void object_early_movers_initialize_for_new_map(void);
void object_early_movers_dispose_from_old_map(void);
void object_early_mover_new(long early_mover_object_index);
void object_early_mover_delete(long early_mover_object_index);
void object_get_early_movers(long const **object_early_movers, long *object_early_movers_count);
void object_early_mover_notify_local_objects(long early_mover_object_index);
void object_early_mover_move(long early_mover_object_index, long early_mover_arrary_index);
bool early_mover_local_space_velcotiy(long early_mover_object_index, real_vector3d *local_space_velocity, bool localized_physics_early_movers_only);
bool object_is_valid_early_mover(long early_mover_object_index, bool localized_phyiscs_early_movers_only);
bool object_move_in_early_mover_local_space(long moving_object_index, real_vector3d *local_space_velocity, real_vector3d *unswept_velocity, bool moving_object_can_use_early_mover_localized_physics);
bool object_get_early_mover_local_space_velcotiy(long object_index, real_vector3d *local_space_velocity, bool localized_physics_early_movers_only);

#endif // __OBJECT_EARLY_MOVERS_H__
