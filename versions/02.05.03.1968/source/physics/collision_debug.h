#ifndef __COLLISION_DEBUG_H__
#define __COLLISION_DEBUG_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"

/* ---------- prototypes */

void collision_debug_render(void);

/* ---------- globals */

extern bool collision_debug;
extern bool collision_debug_features;
extern bool collision_debug_flag_back_facing_surfaces;
extern bool collision_debug_flag_front_facing_surfaces;
extern bool collision_debug_flag_ignore_breakable_surfaces;
extern bool collision_debug_flag_ignore_cinematic_objects;
extern bool collision_debug_flag_ignore_invisible_surfaces;
extern bool collision_debug_flag_ignore_two_sided_surfaces;
extern bool collision_debug_flag_media;
extern bool collision_debug_flag_objects;
extern bool collision_debug_flag_objects_bipeds;
extern bool collision_debug_flag_objects_controls;
extern bool collision_debug_flag_objects_equipment;
extern bool collision_debug_flag_objects_light_fixtures;
extern bool collision_debug_flag_objects_machines;
extern bool collision_debug_flag_objects_projectiles;
extern bool collision_debug_flag_objects_scenery;
extern bool collision_debug_flag_objects_vehicles;
extern bool collision_debug_flag_objects_weapons;
extern bool collision_debug_flag_structure;
extern bool collision_debug_flag_try_to_keep_location_valid;
extern unsigned long collision_debug_flags;
extern real collision_debug_height;
extern long collision_debug_ignore_object_index;
extern real collision_debug_length;
extern bool collision_debug_phantom_bsp;
extern bool collision_debug_repeat;
extern bool collision_debug_spray;
extern real collision_debug_width;
extern real_point3d collision_debug_point;
extern real_vector3d collision_debug_vector;
extern real_point3d collision_debug_center;
extern bool collision_debug_flag_skip_passthrough_bipeds;
extern bool collision_debug_flag_use_vehicle_physics;
extern bool collision_debug_phantom_bsp_found;
extern real_point3d collision_debug_phantom_bsp_point;
extern real collision_debug_radius;

#endif // __COLLISION_DEBUG_H__
