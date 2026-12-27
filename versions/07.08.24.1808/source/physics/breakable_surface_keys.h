#ifndef __BREAKABLE_SURFACE_KEYS_H__
#define __BREAKABLE_SURFACE_KEYS_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"

/* ---------- types */

/* structure_bsp.structure_physics.breakable_surface_key_table */
struct s_strucure_physics_breakable_surface_key_value
{
	short instanced_geometry_index;
	short breakable_surface_index;
	long seed_surface_index;
	real_rectangle3d bounding_rectangle;
};

#endif // __BREAKABLE_SURFACE_KEYS_H__
