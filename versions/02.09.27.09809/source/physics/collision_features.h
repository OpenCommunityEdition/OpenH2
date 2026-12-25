#ifndef __COLLISION_FEATURES_H__
#define __COLLISION_FEATURES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "physics/collision_bsp.h"

/* ---------- constants */

enum
{
	MAXIMUM_POINTS_PER_COLLISION_PRISM = 8
};

enum
{
	_collision_feature_sphere = 0,
	_collision_feature_cylinder,
	_collision_feature_prism,
	NUMBER_OF_COLLISION_FEATURE_TYPES
};

/* ---------- types */

struct collision_sphere
{
	long object_index;
	unsigned long bsp_reference;
	long surface_index;
	byte flags;
	byte breakable_surface_index;
	short material_index;
	real_point3d center;
	real radius;
};

struct collision_cylinder
{
	long object_index;
	unsigned long bsp_reference;
	long surface_index;
	byte flags;
	byte breakable_surface_index;
	short material_index;
	real_point3d base;
	real_vector3d height;
	real width;
};

struct collision_prism
{
	long object_index;
	unsigned long bsp_reference;
	long surface_index;
	byte flags;
	byte breakable_surface_index;
	short material_index;
	real_plane3d plane;
	real height;
	short projection_axis;
	bool projection_sign;
	byte pad;
	long point_count;
	real_point2d points[MAXIMUM_POINTS_PER_COLLISION_PRISM];
};

struct collision_feature_list
{
	short count[NUMBER_OF_COLLISION_FEATURE_TYPES];
	collision_sphere spheres[MAXIMUM_COLLISION_FEATURES_PER_TEST];
	collision_cylinder cylinders[MAXIMUM_COLLISION_FEATURES_PER_TEST];
	collision_prism prisms[MAXIMUM_COLLISION_FEATURES_PER_TEST];
};

struct collision_plane
{
	long object_index;
	unsigned long bsp_reference;
	long surface_index;
	byte flags;
	byte breakable_surface_index;
	short material_index;
	real t;
	real_point3d point;
	real_plane3d plane;
};

/* ---------- prototypes */

void collision_features_new(collision_feature_list *features);
void collision_features_from_point(real_point3d const *point, real height, real width, long object_index, unsigned long bsp_reference, long surface_index, byte flags, byte breakable_surface_index, short material_index, collision_feature_list *features);
void collision_features_from_line(real_point3d const *point, real_vector3d const *vector, real height, real width, long object_index, unsigned long bsp_reference, long surface_index, byte flags, byte breakable_surface_index, short material_index, collision_feature_list *features);
void collision_features_from_polygon(short point_count, real_point3d const *points, real_plane3d const *plane, real height, real width, long object_index, unsigned long bsp_reference, long surface_index, byte flags, byte breakable_surface_index, short material_index, collision_feature_list *features);
void collision_features_from_vertex(collision_bsp const *bsp, long vertex_index, real_matrix4x3 const *matrix, real height, real width, long object_index, unsigned long bsp_reference, collision_feature_list *features);
void collision_features_from_edge(collision_bsp const *bsp, long edge_index, real_matrix4x3 const *matrix, real height, real width, long object_index, unsigned long bsp_reference, collision_feature_list *features);
void collision_features_from_surface(collision_bsp const *bsp, long surface_index, real_matrix4x3 const *matrix, real height, real width, long object_index, unsigned long bsp_reference, collision_feature_list *features);
void collision_bsp_get_features_in_sphere(collision_bsp const *bsp, collision_bsp_test_sphere_result const *result, real_matrix4x3 const *matrix, real height, real width, long object_index, unsigned long bsp_reference, collision_feature_list *features);
bool collision_sphere_test_point(collision_sphere const *sphere, real_point3d const *point, real *depth, real_plane3d *plane);
bool collision_cylinder_test_point(collision_cylinder const *cylinder, real_point3d const *point, real *depth, real_plane3d *plane);
bool collision_prism_test_point(collision_prism const *prism, real_point3d const *point, real *depth, real_plane3d *plane);
bool collision_features_test_point(collision_feature_list const *features, real_point3d const *point, collision_plane *collision);
bool collision_sphere_test_vector(collision_sphere const *sphere, real_point3d const *point, real_vector3d const *vector, real *t, real_plane3d *plane);
bool collision_cylinder_test_vector(collision_cylinder const *cylinder, real_point3d const *point, real_vector3d const *vector, real *t, real_plane3d *plane);
bool collision_prism_test_vector(collision_prism const *prism, real_point3d const *point, real_vector3d const *vector, real *t, real_plane3d *plane);
bool collision_features_test_vector(collision_feature_list const *features, real_point3d const *point, real_vector3d const *vector, collision_plane *collision);
void render_debug_collision_sphere(collision_sphere const *sphere, real_argb_color const *color);
void render_debug_collision_cylinder(collision_cylinder const *cylinder, real_argb_color const *color);
void render_debug_collision_prism(collision_prism const *prism, real_argb_color const *color);
void render_debug_collision_features(collision_feature_list const *features);

#endif // __COLLISION_FEATURES_H__
