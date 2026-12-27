#ifndef __DECORATORUTILS_H__
#define __DECORATORUTILS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"

/* ---------- constants */

enum
{
	k_maximum_projected_decal_vertices = 384
};

enum
{
	_decorator_decal_result_no_lighting = 0,
	_decorator_decal_result_success,
	_decorator_decal_result_not_loaded
};

/* ---------- structures */

struct s_decorator_decal_vertex
{
	real_point3d position;
	real_point2d texcoord;
	real_rgb_color color;
};

struct s_decorator_decal_projection
{
	real_matrix4x3 transform;
	real_vector3d extents;
};

/* ---------- prototypes */

long decorator_decal_build_vertices(s_decorator_decal_vertex *vertices, long *vertex_count, s_decorator_decal_projection const *projection);
void decorator_decal_debug_render(void);

/* triangle_box_overlap of Tomas Akenine-Moeller, in decorator_brushes.cpp */
bool triangle_intersects_box(real_point3d const *box_center, real_vector3d const *box_half_size, real_point3d const *triangle);

#endif // __DECORATORUTILS_H__
