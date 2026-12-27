#ifndef __DECORATOR_PROJECTED_DECALS_H__
#define __DECORATOR_PROJECTED_DECALS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"

/* ---------- types */

struct s_decorator_projected_decal
{
	char decorator_set_index;
	byte class_index;
	byte permutation_index;
	byte sprite_index;
	real_point3d position;
	real_vector3d left;
	real_vector3d up;
	real_vector3d extents;
	real_point3d previous_position;
};

/* ---------- prototypes */

void decorator_build_decal_bounding_volume(s_decorator_projected_decal const &decal, real_matrix4x3 *transform, real_rectangle3d *bounds);

#endif // __DECORATOR_PROJECTED_DECALS_H__
