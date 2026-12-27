#ifndef __BEHAVIOR_MISC_H__
#define __BEHAVIOR_MISC_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct ai_point3d;
struct pursuit_location;
union real_point3d;

/* ---------- prototypes */

bool behavior_check_collateral_damage(long actor_index, real enemy_radius, real collateral_damage_radius, real_point3d const *target_point, short *enemy_count_ref);
bool behavior_try_to_throw_grenade(long actor_index);
pursuit_location *actor_get_pursuit_location(long actor_index);
bool behavior_plan_grenade_throw(long actor_index, ai_point3d const *grenade_target, long grenade_target_prop_index, bool aim_at_prop);

#endif // __BEHAVIOR_MISC_H__
