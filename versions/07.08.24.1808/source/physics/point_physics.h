#ifndef __POINT_PHYSICS_H__
#define __POINT_PHYSICS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "scenario/scenario.h"
#include "tag_files/tag_group_tags.h"

/* ---------- macros */

#define point_physics_definition_get(index) ((point_physics_definition *)tag_get(POINT_PHYSICS_DEFINITION_TAG, index))

/* ---------- forward declarations */

class c_global_material_type;
struct point_physics_definition;

/* ---------- prototypes */

unsigned long point_physics_update(long flags, point_physics_definition const *definition, location *location, short force_weather_palette_index, real_point3d *position, real_vector3d *translational_velocity, real_vector3d const *translational_force, real_vector3d *collision_normal, c_global_material_type *collision_global_material_type, real radius, real dt);
void point_physics_initialize(void);
void point_physics_dispose(void);
void point_physics_initialize_for_new_map(void);
void point_physics_dispose_from_old_map(void);

/* ---------- globals */

extern bool debug_point_physics;

#ifdef TAG_BUILD
struct tag_reference_definition;

extern tag_reference_definition global_point_physics_reference;
#endif

#endif // __POINT_PHYSICS_H__
