#ifndef __MATERIAL_EFFECTS_H__
#define __MATERIAL_EFFECTS_H__
#pragma once

/* ---------- headers */

#include "effects/material_effect_definitions.h"
#include "game/materials.h"
#include "math/real_math.h"
#include "scenario/scenario.h"

/* ---------- forward declarations */

enum e_effect_type;
enum e_sweetener_size;
class c_global_material_type;
struct location;
union real_point3d;
union real_vector3d;

/* ---------- prototypes */

bool effect_type_is_looping(e_effect_type effect_type);
real material_effect_max_distance(long material_effects_definition_index, e_effect_type effect_type);
bool material_effect_visible(real_point3d const *point, long material_effects_definition_index, e_effect_type effect_type);
void material_effect_new(long definition_index, long object_index, e_effect_type effect_type, e_sweetener_size sweetener_size, c_global_material_type material_type, real_point3d const *position, real_vector3d const *direction, real_vector3d const *normal, location const *location, real scale);
void material_effect_find_effects(bool always_create_effects, real_point3d const *point, long material_effects_definition_index, c_global_material_type object_material_type, c_global_material_type surface_material_type, e_effect_type effect_type, e_sweetener_size sweetener_size, long *base_sound_index, long *base_effect_index, long *sweetener_sound_index, long *sweetener_effect_index, long *secondary_sound_index, long *secondary_effect_index);

/* ---------- globals */

extern bool debug_material_effects;
extern bool debug_material_default_effects;

#endif // __MATERIAL_EFFECTS_H__
