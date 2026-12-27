#ifndef __COLLISION_BSP_H__
#define __COLLISION_BSP_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "physics/collision_bsp_definitions.h"
#include "math/real_math.h"

/* ---------- constants */
#ifdef TAG_BUILD

enum
{
	MAXIMUM_BSP2D_REFERENCES_PER_COLLISION_BSP = 131072,
	MAXIMUM_SURFACES_PER_COLLISION_BSP = 131072,
	MAXIMUM_EDGES_PER_COLLISION_BSP = 262144,
	MAXIMUM_VERTICES_PER_COLLISION_BSP = 131072
};
#endif

enum
{
	MAXIMUM_COLLISION_FEATURES_PER_TEST = 256,
	MAXIMUM_COLLISION_LEAVES_PER_TEST = 256
};

enum
{
	_collision_bsp_test_front_facing_surfaces_bit = 0,
	_collision_bsp_test_back_facing_surfaces_bit,
	_collision_bsp_test_ignore_two_sided_surfaces_bit,
	_collision_bsp_test_ignore_invisible_surfaces_bit,
	_collision_bsp_test_ignore_breakable_surfaces_bit,
	_collision_bsp_test_allow_early_out_bit,
	NUMBER_OF_COLLISION_BSP_TEST_FLAGS
};

/* ---------- forward declarations */

union real_argb_color;

/* ---------- types */

struct collision_bsp_test_vector_result
{
	real t;
	real_plane3d const *plane;
	long leaf_index;
	long surface_index;
	long plane_designator;
	byte flags;
	byte breakable_surface_index;
	short material_index;
	long leaf_count;
	long leaf_indices[MAXIMUM_COLLISION_LEAVES_PER_TEST];
};

struct collision_bsp_test_pill_result
{
	real t;
	real_plane3d plane;
	long surface_index;
	byte flags;
	byte breakable_surface_index;
	short material_index;
	long leaf_count;
	long leaf_indices[MAXIMUM_COLLISION_LEAVES_PER_TEST];
};

struct collision_surface_test_line2d_result
{
	real enter_t;
	long enter_edge_index;
	long enter_surface_index;
	real exit_t;
	long exit_edge_index;
	long exit_surface_index;
};

struct collision_bsp_test_sphere_result
{
	long surface_count;
	long surface_indices[MAXIMUM_COLLISION_FEATURES_PER_TEST];
	long edge_count;
	long edge_indices[MAXIMUM_COLLISION_FEATURES_PER_TEST];
	long vertex_count;
	long vertex_indices[MAXIMUM_COLLISION_FEATURES_PER_TEST];
	long leaf_count;
	long leaf_indices[MAXIMUM_COLLISION_LEAVES_PER_TEST];
};

/* ---------- prototypes */

real collision_edge_length(collision_bsp const *bsp, long edge_index);
short collision_surface_edge_count(collision_bsp const *bsp, long surface_index);
real collision_surface_perimeter(collision_bsp const *bsp, long surface_index);
real collision_surface_area(collision_bsp const *bsp, long surface_index);
short collision_surface_polygon(collision_bsp const *bsp, long surface_index, real_point3d *points);
real_point3d *collision_surface_project_point2d(collision_bsp const *bsp, long surface_index, short projection_axis, bool projection_sign, real_point2d const *p2d, real_point3d *p3d);
bool collision_surface_test_point2d(collision_bsp const *bsp, long surface_index, short projection_axis, bool projection_sign, real_point2d const *point);
bool collision_surface_find_closest_point2d(collision_bsp const *bsp, long surface_index, short projection_axis, bool projection_sign, real_point2d const *point, real_point2d *result);
bool collision_surface_test_line2d(collision_bsp const *bsp, long surface_index, short projection_axis, bool projection_sign, real_point2d const *point, real_vector2d const *vector, collision_surface_test_line2d_result *result);
bool collision_bsp_test_sphere(collision_bsp const *bsp, short breakable_surface_count, byte const *breakable_surface_flags, real_point3d const *center, real radius, collision_bsp_test_sphere_result *result);
bool collision_bsp_find_leaf_for_sphere(collision_bsp const *bsp, real_point3d const *center, real radius, long *out_first_leaf_index);
bool collision_bsp_test_vector(unsigned long flags, collision_bsp const *bsp, short breakable_surface_count, byte const *breakable_surface_flags, real_point3d const *point, real_vector3d const *vector, real maximum_t, collision_bsp_test_vector_result *result);
bool collision_bsp_test_pill(collision_bsp const *bsp, real_point3d const *point, real_vector3d const *vector, real radius, real maximum_t, collision_bsp_test_pill_result *result);
void render_debug_collision_vertex(collision_bsp const *bsp, long vertex_index, real_matrix4x3 const *matrix, real size, real_argb_color const *color);
void render_debug_collision_edge(collision_bsp const *bsp, long edge_index, real_matrix4x3 const *matrix, real_argb_color const *color);
void render_debug_collision_surface(collision_bsp const *bsp, long surface_index, real_matrix4x3 const *matrix, real_argb_color const *color);
void render_debug_collision_bsp(collision_bsp const *bsp, real_matrix4x3 const *matrix);

#endif // __COLLISION_BSP_H__
