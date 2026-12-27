#ifndef __MATERIAL_EFFECTS_H__
#define __MATERIAL_EFFECTS_H__
#pragma once

/* ---------- headers */

#include "effects/material_effect_definitions.h"
#include "game/materials.h"
#include "math/real_math.h"
#include "scenario/scenario.h"

/* ---------- forward declarations */

struct location;
union real_point3d;
union real_vector3d;

/* ---------- prototypes */

bool material_effect_visible(real_point3d const *origin);
void material_effect_new_from_point(long effects_definition_index, short effect_index, real_point3d const *origin, real scale);
void material_effect_new(long effects_definition_index, short effect_index, short material_index, real_point3d const *origin, real_vector3d const *normal, location const *location, real scale);

/* ---------- globals */

extern bool debug_material_effects;

#endif // __MATERIAL_EFFECTS_H__
