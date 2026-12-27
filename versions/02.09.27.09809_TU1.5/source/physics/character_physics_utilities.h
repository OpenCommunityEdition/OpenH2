#ifndef __CHARACTER_PHYSICS_UTILITIES_H__
#define __CHARACTER_PHYSICS_UTILITIES_H__
#pragma once

/* ---------- headers */

#include "physics/character_physics_definitions.h"
#include "math/real_math.h"

/* ---------- prototypes */

bool character_physics_flying_update_turning(long object_index, s_character_physics_flying_definition const *flying, real_vector3d const *desired_facing_vector, real_vector3d const *throttle, real turning_threshold, real *bank);

#endif // __CHARACTER_PHYSICS_UTILITIES_H__
