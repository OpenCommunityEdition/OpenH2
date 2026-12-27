#ifndef __CONVEX_HULLS_H__
#define __CONVEX_HULLS_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"

/* ---------- constants */

enum
{
	_intersection_out = 0,
	_intersection_spanning,
	_intersection_in,
	k_intersection_results_count,
};

/* ---------- types */

struct vertex3d
{
	bool extant;
	short point_index;
	long edge_index;
	long user_data;
};

struct edge3d
{
	bool extant;
	long vertex_indices[2];
	long edge_indices[2];
	long surface_indices[2];
	long user_data;
};

struct surface3d
{
	bool extant;
	real_plane3d plane;
	long edge_index;
	long user_data;
};

struct geosphere
{
	short segment_count;
	real_point3d *vertices;
	short *triangle_strip_vertex_indices;
	short vertex_count;
	short triangle_count;
	short triangle_strip_count;
};

/* ---------- prototypes */

geosphere *geosphere_new(short segment_count);
void geosphere_dispose(geosphere *sphere);
void build_torus(real_matrix4x3 const *matrix, short *vertex_count_reference, short *triangle_strip_count_reference, real_point3d *points, real_point2d *texture_uvs, short *triangle_strip_vertex_indices, short ring_segment_count, real ring_radius, short cylinder_segment_count, real cylinder_radius);
long convex_hull2d_create_from_points3d(long incoming_point_count, real_point3d const *input_points, real_point2d *output_points);
long convex_hull2d_create_from_points2d(long incoming_point_count, real_point2d const *input_points, real_point2d *output_points);
short convex_hull2d(short vertex_count, real_point2d const *points, short *hull_vertex_indices);
bool convex_hull2d_verify(short point_count, real_point2d const *points, short hull_count, short const *hull_indices, real epsilon);
bool convex_hull2d_test_circle(short count, real_point2d const *points, real_point2d const *p, real radius);
bool convex_hull2d_test_point(short count, real_point2d const *points, real_point2d const *point, real epsilon);
bool convex_hull2d_test_point_indexed(short count, short const *indices, real_point2d const *points, real_point2d const *point, real epsilon);
short convex_hull2d_intersect(short p_count, real_point2d const *p, short q_count, real_point2d const *q, short maximum_count, real_point2d *result, real epsilon);
short convex_hull2d_intersect_new(short p_count, real_point2d const *p, short q_count, real_point2d const *q, short maximum_count, real_point2d *result, real epsilon);
bool convex_hull2d_intersects_box2d(long convex_hull_point_count, real_point2d *convex_hull_points, real_rectangle2d *bounds);
bool convex_hull2d_test_vector(short count, real_point2d const *points, real_point2d const *point, real_vector2d const *vector, real *t_in_reference, real *t_out_reference);
short convex_polygon2d_clip_to_plane_new(short count, real_point2d const *points, real_plane2d const *plane, short maximum_count, real_point2d *outputs, real epsilon);
short convex_polygon2d_clip_to_plane(short count, real_point2d const *points, real_plane2d const *plane, short maximum_count, real_point2d *result, unsigned long *clip_flags, bool *clipped, real epsilon);
bool convex_polygon2d_verify(short count, real_point2d const *points);
short convex_polygon3d_clip_to_plane(short count, real_point3d const *points, real_plane3d const *plane, short maximum_count, real_point3d *result, bool *clipped, real epsilon, bool keep_coplanar);
bool convex_polygon3d_verify(short count, real_point3d const *points);
bool convex_hull3d_begin(short point_count, real_point3d const *points, short vertex_count, vertex3d *vertices, short edge_count, edge3d *edges, short surface_count, surface3d *surfaces);
bool convex_hull3d_expand(short point_count, real_point3d const *points, short vertex_count, vertex3d *vertices, short edge_count, edge3d *edges, short surface_count, surface3d *surfaces, short point_index);
bool convex_hull3d(short point_count, real_point3d const *points, short vertex_count, vertex3d *vertices, short edge_count, edge3d *edges, short surface_count, surface3d *surfaces);
bool convex_hull3d_verify(short point_count, real_point3d const *points, short vertex_count, vertex3d const *vertices, short edge_count, edge3d const *edges, short surface_count, surface3d const *surfaces);
bool convex_hull3d_test_point(short point_count, real_point3d const *points, short vertex_count, vertex3d const *vertices, short edge_count, edge3d const *edges, short surface_count, surface3d const *surfaces, real_point3d const *point);
bool convex_hull3d_test_vector(short point_count, real_point3d const *points, short vertex_count, vertex3d const *vertices, short edge_count, edge3d const *edges, short surface_count, surface3d const *surfaces, real_point3d const *point, real_vector3d const *vector, real *t_in_reference, real *t_out_reference);

/* ---------- globals */

extern real global_convex_hull3d_delta;
extern real global_convex_hull3d_epsilon;

#endif // __CONVEX_HULLS_H__
