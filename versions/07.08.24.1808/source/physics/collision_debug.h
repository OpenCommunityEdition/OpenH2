#ifndef __COLLISION_DEBUG_H__
#define __COLLISION_DEBUG_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"

/* ---------- prototypes */

void collision_debug_render(void);
void collision_debug_initialize(void);
void collision_debug_dispose(void);

/* ---------- globals */

extern bool collision_debug;
extern bool collision_debug_features;
extern bool collision_debug_flag_allow_early_out;
extern bool collision_debug_flag_back_facing_surfaces;
extern bool collision_debug_flag_front_facing_surfaces;
extern bool collision_debug_flag_ignore_breakable_surfaces;
extern bool collision_debug_flag_ignore_child_objects;
extern bool collision_debug_flag_ignore_cinematic_objects;
extern bool collision_debug_flag_ignore_dead_bipeds;
extern bool collision_debug_flag_ignore_invisible_surfaces;
extern bool collision_debug_flag_ignore_nonpathfindable_objects;
extern bool collision_debug_flag_ignore_passthrough_bipeds;
extern bool collision_debug_flag_ignore_two_sided_surfaces;
extern bool collision_debug_flag_instanced_geometry;
extern bool collision_debug_flag_media;
extern bool collision_debug_flag_objects;
extern bool collision_debug_flag_objects_bipeds;
extern bool collision_debug_flag_objects_controls;
extern bool collision_debug_flag_objects_crates;
extern bool collision_debug_flag_objects_creatures;
extern bool collision_debug_flag_objects_equipment;
extern bool collision_debug_flag_objects_garbage;
extern bool collision_debug_flag_objects_light_fixtures;
extern bool collision_debug_flag_objects_machines;
extern bool collision_debug_flag_objects_projectiles;
extern bool collision_debug_flag_objects_scenery;
extern bool collision_debug_flag_objects_sound_scenery;
extern bool collision_debug_flag_objects_vehicles;
extern bool collision_debug_flag_objects_weapons;
extern bool collision_debug_flag_structure;
extern bool collision_debug_flag_try_to_keep_location_valid;
extern long collision_debug_flags;
extern real collision_debug_height;
extern long collision_debug_ignore_object_index;
extern real collision_debug_length;
extern bool collision_debug_phantom_bsp;
extern bool collision_debug_repeat;
extern bool collision_debug_spray;
extern real collision_debug_width;
extern real_point3d collision_debug_point;
extern real_vector3d collision_debug_vector;

#endif // __COLLISION_DEBUG_H__
