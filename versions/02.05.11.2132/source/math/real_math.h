#ifndef __REAL_MATH_H__
#define __REAL_MATH_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math_types.h"

#include <float.h>
#include <math.h>

/* ---------- constants */

#define REAL_MATH_H "..\\..\\source\\math\\real_math.h"

#define _pi 3.1415927f

#define _real_epsilon 0.0001f
#define _valid_real_epsilon 0.001f
#define _cosine30 0.8660254f
#define _full_circle (2.0f * _pi)

#define REAL_MAX FLT_MAX
#define REAL_MIN -FLT_MAX

enum
{
	_x = 0,
	_y,
	_z
};

/* Every file gets its own copy of these. The ones that are not const are initialized at run time from the ones
   that are, so it matters which one a function reads. */
static real const k_real_precision = FLT_EPSILON;
static real const k_2pi = 2.0f * _pi;
static real const k_pi = _pi;
static real const k_half_pi = 0.5f * _pi;
static real const k_quarter_pi = 0.25f * _pi;
static real const k_one_over_root2 = 0.70710677f;
static real const k_cosine30 = 0.8660254f;
static real const k_sine30 = 0.5f;
static real const k_real_epsilon = 0.0001f;
static real const k_valid_real_epsilon = 0.001f;
static real const k_root_5 = 2.236068f;

static long const k_faces_per_cube_count = 6;

static real k_cosine45 = k_one_over_root2;
static real k_sine45 = k_one_over_root2;
static real k_cosine60 = k_sine30;
static real k_sine60 = k_cosine30;
static real k_full_circle = k_2pi;
static real k_half_circle = k_pi;
static real k_quarter_circle = k_half_pi;
static real k_eighth_circle = k_quarter_pi;

/* ---------- macros */

#define _realcmp(x, y, epsilon) (fabs((x) - (y)) < (epsilon))
#define realcmp(x, y) (fabs((x) - (y)) < _real_epsilon)
#define vector_from_line3d(vector0, vector1, t, result) \
	((real_vector3d *)point_from_line3d((real_point3d const *)(vector0), (vector1), (t), (real_point3d *)(result)))

#define match_assert_valid_real(file, line, value) \
	match_vassert(file, line, valid_real((value)), csprintf(temporary, \
		"%s: assert_valid_real(0x%08X %f)", #value, *(unsigned long *)&(value), value))
#define match_assert_valid_realcmp(file, line, x, y) \
	match_vassert(file, line, valid_realcmp((x), (y)), csprintf(temporary, \
		"%s, %s: assert_valid_realcmp(%f, %f)", #x, #y, x, y))
#define match_assert_valid_real_sine_cosine(file, line, sine, cosine) \
	match_vassert(file, line, valid_real_sine_cosine(sine, cosine), csprintf(temporary, \
		"%s, %s: assert_valid_real_sine_cosine(%f, %f)", #sine, #cosine, sine, cosine))
#define match_assert_valid_real_point2d(file, line, point) \
	match_vassert(file, line, valid_real_point2d(point), csprintf(temporary, \
		"%s: assert_valid_real_point2d(%f, %f)", #point, (point)->x, (point)->y))
#define match_assert_valid_real_point3d(file, line, point) \
	match_vassert(file, line, valid_real_point3d(point), csprintf(temporary, \
		"%s: assert_valid_real_point3d(%f, %f, %f)", #point, (point)->x, (point)->y, (point)->z))
#define match_assert_valid_real_vector2d(file, line, vector) \
	match_vassert(file, line, valid_real_vector2d(vector), csprintf(temporary, \
		"%s: assert_valid_real_vector2d(%f, %f)", #vector, (vector)->i, (vector)->j))
#define match_assert_valid_real_vector3d(file, line, vector) \
	match_vassert(file, line, valid_real_vector3d(vector), csprintf(temporary, \
		"%s: assert_valid_real_vector2d(%f, %f, %f)", #vector, (vector)->i, (vector)->j, (vector)->k))
#define match_assert_valid_real_normal2d(file, line, normal) \
	match_vassert(file, line, valid_real_normal2d(normal), csprintf(temporary, \
		"%s: assert_valid_real_normal2d(%f, %f)", #normal, (normal)->i, (normal)->j))
#define match_assert_valid_real_normal3d(file, line, normal) \
	match_vassert(file, line, valid_real_normal3d(normal), csprintf(temporary, \
		"%s: assert_valid_real_normal3d(%f, %f, %f)", #normal, (normal)->i, (normal)->j, (normal)->k))
#define match_assert_valid_real_plane2d(file, line, plane) \
	match_vassert(file, line, valid_real_plane2d(plane), csprintf(temporary, \
		"%s: assert_valid_real_plane2d(%f, %f / %f)", #plane, (plane)->n.i, (plane)->n.j, (plane)->d))
#define match_assert_valid_real_plane3d(file, line, plane) \
	match_vassert(file, line, valid_real_plane3d(plane), csprintf(temporary, \
		"%s: assert_valid_real_plane3d(%f, %f, %f / %f)", #plane, (plane)->n.i, (plane)->n.j, (plane)->n.k, (plane)->d))
#define match_assert_valid_real_vector3d_axes2(file, line, forward, up) \
	match_vassert(file, line, valid_real_vector3d_axes2(forward, up), csprintf(temporary, \
		"%s, %s: assert_valid_real_vector3d_axes2(%f, %f, %f / %f, %f, %f)", #forward, #up, \
		(forward)->i, (forward)->j, (forward)->k, (up)->i, (up)->j, (up)->k))
/* The values of up are printed before those of left. */
#define match_assert_valid_real_vector3d_axes3(file, line, forward, left, up) \
	match_vassert(file, line, valid_real_vector3d_axes3(forward, left, up), csprintf(temporary, \
		"%s, %s, %s: assert_valid_real_vector3d_axes3(%f, %f, %f / %f, %f, %f / %f, %f, %f)", #forward, #left, #up, \
		(forward)->i, (forward)->j, (forward)->k, \
		(up)->i, (up)->j, (up)->k, \
		(left)->i, (left)->j, (left)->k))
#define match_assert_valid_real_vector3d_right_handed_axes3(file, line, forward, left, up) \
	match_vassert(file, line, valid_real_vector3d_right_handed_axes3(forward, left, up), csprintf(temporary, \
		"%s, %s, %s: assert_valid_real_vector3d_right_handed_axes3(%f, %f, %f / %f, %f, %f / %f, %f, %f)", #forward, #left, #up, \
		(forward)->i, (forward)->j, (forward)->k, \
		(up)->i, (up)->j, (up)->k, \
		(left)->i, (left)->j, (left)->k))

/* The game stops in the debugger, the tools only write it to the log. */
#if defined(_XBOX) && defined(ASSERTS_ENABLED)
#define match_real_math_vwarn(line, expression, string) match_vwarn(REAL_MATH_H, line, expression, string)
#else
#define match_real_math_vwarn(line, expression, string) \
	do \
	{ \
		if (!(expression)) \
		{ \
			error(_error_silent, string); \
		} \
	} while (0)
#endif

#ifdef DEBUG
#define match_assert_valid_real_orientation(file, line, orientation) \
	if (!valid_real_orientation(orientation)) \
	{ \
		char const *string = #orientation; \
		match_vassert(file, line, valid_real((orientation)->scale), csprintf(temporary, \
			"%s had a bad scale (%f)", string, (orientation)->scale)); \
		match_vassert(file, line, valid_real_quaternion(&(orientation)->rotation), csprintf(temporary, \
			"%s had a bad rotation (%f, %f, %f / %f)", string, (orientation)->rotation.v.i, \
			(orientation)->rotation.v.j, (orientation)->rotation.v.k, (orientation)->rotation.w)); \
		match_vassert(file, line, valid_real_point3d(&(orientation)->translation), csprintf(temporary, \
			"%s had a bad translation (%f, %f, %f)", string, (orientation)->translation.x, \
			(orientation)->translation.y, (orientation)->translation.z)); \
		match_vassert(file, line, valid_real_orientation(orientation), csprintf(temporary, \
			"%s: assert_valid_real_orientation", string)); \
	}
#else
#define match_assert_valid_real_orientation(file, line, orientation)
#endif

#define match_assert_valid_real_matrix4x3(file, line, matrix) \
	match_assert_valid_real_matrix4x3_named(file, line, matrix, #matrix)

/* For a matrix whose name says more than the expression does. */
#ifdef DEBUG
#define match_assert_valid_real_matrix4x3_named(file, line, matrix, name) \
	if (!valid_real_matrix4x3(matrix)) \
	{ \
		char const *string = name; \
		match_vassert(file, line, valid_real((matrix)->scale), csprintf(temporary, \
			"%s had a bad scale %f", string, (matrix)->scale)); \
		match_vassert(file, line, valid_real_normal3d(&(matrix)->forward), csprintf(temporary, \
			"%s had a bad forward (%f,%f,%f)", string, \
			(matrix)->forward.i, (matrix)->forward.j, (matrix)->forward.k)); \
		match_vassert(file, line, valid_real_normal3d(&(matrix)->left), csprintf(temporary, \
			"%s had a bad left (%f,%f,%f)", string, \
			(matrix)->left.i, (matrix)->left.j, (matrix)->left.k)); \
		match_vassert(file, line, valid_real_normal3d(&(matrix)->up), csprintf(temporary, \
			"%s had a bad up (%f,%f,%f)", string, \
			(matrix)->up.i, (matrix)->up.j, (matrix)->up.k)); \
		match_vassert(file, line, valid_real_point3d(&(matrix)->position), csprintf(temporary, \
			"%s had a bad position (%f,%f,%f)", string, \
			(matrix)->position.x, (matrix)->position.y, (matrix)->position.z)); \
		match_vassert(file, line, valid_realcmp(dot_product3d(&(matrix)->forward, &(matrix)->left), 0.0f), \
			csprintf(temporary, \
			"%s had a forward (%f,%f,%f) not perpendicular to left (%f,%f,%f)", string, \
			(matrix)->forward.i, (matrix)->forward.j, (matrix)->forward.k, \
			(matrix)->left.i, (matrix)->left.j, (matrix)->left.k)); \
		match_vassert(file, line, valid_realcmp(dot_product3d(&(matrix)->up, &(matrix)->left), 0.0f), \
			csprintf(temporary, \
			"%s had a up (%f,%f,%f) not perpendicular to left (%f,%f,%f)", string, \
			(matrix)->up.i, (matrix)->up.j, (matrix)->up.k, \
			(matrix)->left.i, (matrix)->left.j, (matrix)->left.k)); \
		match_vassert(file, line, valid_realcmp(dot_product3d(&(matrix)->forward, &(matrix)->up), 0.0f), \
			csprintf(temporary, \
			"%s had a forward (%f,%f,%f) not perpendicular to up (%f,%f,%f)", string, \
			(matrix)->forward.i, (matrix)->forward.j, (matrix)->forward.k, \
			(matrix)->up.i, (matrix)->up.j, (matrix)->up.k)); \
		match_vassert(file, line, valid_real_matrix4x3(matrix), csprintf(temporary, \
			"%s: assert_valid_real_matrix4x3", string)); \
	}
#else
#define match_assert_valid_real_matrix4x3_named(file, line, matrix, name)
#endif

/* ---------- prototypes */

void real_math_initialize(void);
void real_math_dispose(void);
void real_math_reset_precision(void);
real signed_angle_between_vectors2d(real_vector2d const *a, real_vector2d const *b);
real angle_between_vectors2d(real_vector2d const *a, real_vector2d const *b);
real angle_between_vectors3d(real_vector3d const *a, real_vector3d const *b);
real angle_between_normals3d(real_vector3d const *a, real_vector3d const *b);
real_vector2d *perpendicular2d(real_vector2d const *a, real_vector2d *result);
real_vector3d *perpendicular3d(real_vector3d const *a, real_vector3d *result);
real_vector4d *perpendicular4d(real_vector4d const *a, real_vector4d *result);
void yaw_vectors(real_vector3d *forward, real_vector3d const *up, real sine, real cosine);
void pitch_vectors(real_vector3d *forward, real_vector3d *up, real sine, real cosine);
real_vector3d *rotate_vector_about_axis(real_vector3d *v, real_vector3d const *n, real sine, real cosine);
void approximate_normals_interpolate(real_vector3d const *a, real_vector3d const *b, real t, real_vector3d *result);
void fast_normals_interpolate(real_vector3d const *a, real_vector3d const *b, real t, real_vector3d *result);
void normals_interpolate(real_vector3d const *a, real_vector3d const *b, real t, real_vector3d *result);
void vectors_interpolate(real_vector3d const *a, real_vector3d const *b, real t, real_vector3d *result);
void points_interpolate(real_point3d const *a, real_point3d const *b, real t, real_point3d *result);
void scalars_interpolate(real a, real b, real t, real *result);
void scalars_interpolate_and_clamp_0_to_1(real a, real b, real t, real *result);
bool pin_normal_to_cone3d(real_vector3d const *normal, real_vector3d const *direction, real sine, real cosine, real_vector3d *result);
real_vector3d *reflect_vector3d(real_vector3d const *incident, real_vector3d const *normal, real_vector3d *reflection);
real_vector3d *refract_vector3d(real_vector3d const *incident, real_vector3d const *normal, real coefficient_of_refraction, real_vector3d *refraction);
void component_vectors_from_normal3d(real_vector3d const *vector, real_vector3d const *normal, real_vector3d *parallel, real_vector3d *perpendicular);
void component_vectors_from_direction3d(real_vector3d const *vector, real_vector3d const *direction, real_vector3d *parallel, real_vector3d *perpendicular);
void quaternions_dot(real_quaternion const *q0, real_quaternion const *q1, real *result);
void quaternion_inverse(real_quaternion *q);
void quaternion_normalize(real_quaternion *q);
void approximate_quaternion_normalize(real_quaternion *q);
void quaternion_from_angle_and_vector(real_quaternion *q, real a, real_vector3d const *v);
void quaternion_from_unit_vectors(real_quaternion *q, real_vector3d const *a, real_vector3d const *b);
void quaternion_to_angle_and_vector(real_quaternion const *q, real *a, real_vector3d *v);
void quaternions_multiply(real_quaternion const *q0, real_quaternion const *q1, real_quaternion *result);
void quaternions_interpolate(real_quaternion const *q0, real_quaternion const *q1, real t, real_quaternion *result);
void quaternions_interpolate_and_normalize(real_quaternion const *q0, real_quaternion const *q1, real t, real_quaternion *result);
void approximate_quaternions_interpolate_and_normalize(real_quaternion const *q0, real_quaternion const *q1, real t, real_quaternion *result);
void quaternions_slerp_interpolate(real_quaternion const *q0, real_quaternion const *q1, real t, real_quaternion *result);
void quaternions_slerp_interpolate_and_normalize(real_quaternion const *q0, real_quaternion const *q1, real t, real_quaternion *result);
void quaternion_transform_point(real_quaternion const *q, real_point3d const *p, real_point3d *result);
void orientations_interpolate(real_orientation const *a, real_orientation const *b, real t, real_orientation *result);
void orientations_multiply(real_orientation const *a, real_orientation const *b, real_orientation *result);
void orientation_inverse(real_orientation const *a, real_orientation *result);
real_euler_angles2d *euler_angles2d_from_vector3d(real_euler_angles2d *angles, real_vector3d const *vector);
void vectors3d_from_euler_angles3d(real_vector3d *forward, real_vector3d *up, real_euler_angles3d const *angles);
real_vector3d *vector3d_from_euler_angles2d(real_vector3d *vector, real_euler_angles2d const *angles);
real_vector3d *vector3d_from_angle(real_vector3d *vector, real angle);
bool point_in_pill2d(real_point2d const *point, real_point2d const *base, real_vector2d const *height, real width);
real point_to_line_distance_squared3d(real_point3d const *point, real_point3d const *base, real_vector3d const *height);
real vector_to_line_distance_squared3d(real_point3d const *point, real_vector3d const *vector, real_point3d const *base, real_vector3d const *height);
bool sphere_test_vector3d(real_point3d const *center, real radius, real_point3d const *point, real_vector3d const *vector, real *t, real_vector3d *normal);
bool pill_test_vector3d(real_point3d const *base, real height, real width, real_point3d const *point, real_vector3d const *vector, real *t_reference, real_vector3d *normal);
bool fast_vector_intersects_sphere(real_point3d const *point, real_vector3d const *vector, real_point3d const *center, real radius);
real fast_vector_intersection_with_sphere(real_point3d const *point, real_vector3d const *vector, real_point3d const *center, real radius);
bool point_in_rectangle2d(real_point2d const *point, real_rectangle2d const *bounds);
bool point_in_rectangle3d(real_point3d const *point, real_rectangle3d const *bounds);
bool point_in_triangle2d(real_point2d const *point, real_point2d const *p0, real_point2d const *p1, real_point2d const *p2, real *s, real *t);
bool point_in_triangle3d(real_point3d const *point, real_point3d const *p0, real_point3d const *p1, real_point3d const *p2, real *s, real *t);
bool point_in_cone2d(real_point2d const *point, real_point2d const *base, real_vector2d const *direction, real distance, real cosine);
bool point_in_cone3d(real_point3d const *point, real_point3d const *base, real_vector3d const *direction, real distance, real cosine);
bool point_in_sector2d(real_point2d const *point, real_point2d const *base, real_vector2d const *direction, real distance, real cosine);
bool point_in_sector3d(real_point3d const *point, real_point3d const *base, real_vector3d const *direction, real distance, real cosine);
bool vector_intersects_pill2d(real_point2d const *point, real_vector2d const *vector, real_point2d const *base, real_vector2d const *height, real width);
bool vector_intersects_pill3d(real_point3d const *point, real_vector3d const *vector, real_point3d const *base, real_vector3d const *height, real width);
bool vector_intersects_rectangle2d(real_point2d const *point, real_vector2d const *vector, real_rectangle2d const *bounds);
bool vector_intersects_rectangle3d(real_point3d const *point, real_vector3d const *vector, real_rectangle3d const *bounds);
bool vector_intersects_triangle2d(real_point2d const *point, real_vector2d const *vector, real_point2d const *p0, real_point2d const *p1, real_point2d const *p2);
bool vector_intersects_triangle3d(real_point3d const *point, real_vector3d const *vector, real_point3d const *p0, real_point3d const *p1, real_point3d const *p2, real *t_reference, real *u_reference, real *v_reference);
bool circle_intersects_rectangle2d(real_point2d const *center, real radius, real_rectangle2d const *bounds);
bool sphere_intersects_rectangle3d(real_point3d const *center, real radius, real_rectangle3d const *bounds);
bool circle_intersects_triangle2d(real_point2d const *center, real radius, real_point2d const *p0, real_point2d const *p1, real_point2d const *p2);
bool sphere_intersects_triangle3d(real_point3d const *center, real radius, real_point3d const *p0, real_point3d const *p1, real_point3d const *p2);
bool circle_intersects_cone2d(real_point2d const *center, real radius, real_point2d const *base, real_vector2d const *direction, real distance, real sine, real cosine);
bool sphere_intersects_cone3d(real_point3d const *center, real radius, real_point3d const *base, real_vector3d const *direction, real distance, real sine, real cosine);
bool circle_intersects_sector2d(real_point2d const *center, real radius, real_point2d const *base, real_vector2d const *direction, real distance, real sine, real cosine);
bool sphere_intersects_sector3d(real_point3d const *center, real radius, real_point3d const *base, real_vector3d const *direction, real distance, real sine, real cosine);
bool pill_intersects_rectangle2d(real_point2d const *base, real_vector2d const *height, real width, real_rectangle2d const *bounds);
bool pill_intersects_rectangle3d(real_point3d const *base, real_vector3d const *height, real width, real_rectangle3d const *bounds);
bool pill_intersects_triangle2d(real_point2d const *base, real_vector2d const *height, real width, real_point2d const *p0, real_point2d const *p1, real_point2d const *p2);
bool pill_intersects_triangle3d(real_point3d const *base, real_vector3d const *height, real width, real_point3d const *p0, real_point3d const *p1, real_point3d const *p2);
bool point_from_lines2d(real_point2d const *p0, real_vector2d const *v0, real_point2d const *p1, real_vector2d const *v1, real *s, real *t);
bool point_from_planes3d(real_plane3d const *plane0, real_plane3d const *plane1, real_plane3d const *plane2, real_point3d *point);
bool line_from_planes3d(real_plane3d const *plane0, real_plane3d const *plane1, real_point3d *point, real_vector3d *vector);
void accelerate_to_velocity(real *position_reference, real *velocity_reference, real acceleration_maximum, real velocity_desired, real position_lower_bound, real position_upper_bound, bool circular_position);
bool accelerate_to_position(real *position_reference, real *velocity_reference, real position_desired, real acceleration_maximum, real velocity_maximum, real position_lower_bound, real position_upper_bound, bool circular_position);
void angular_accelerate_to_position(real_vector3d *position, real_vector3d const *position_desired, real_vector3d *angular_velocity, real angular_velocity_magnitude_maximum, real angular_acceleration_magnitude_maximum);
bool accelerate_to_velocity3d(real_vector3d *velocity, real_vector3d const *velocity_desired, real acceleration_maximum);
bool accerate_to_position3d(real_point3d *position, real_vector3d *velocity, real_point3d *position_desired, real velocity_maximum, real acceleration_maximum);
unsigned char quantize_real_to_byte_lower_bound(real min, real max, real value);
unsigned char quantize_real_to_byte_upper_bound(real min, real max, real value);
byte_rectangle3d *quantize_real_to_byte_rectangle3d(real_rectangle3d const *parent, real_rectangle3d const *rectangle, byte_rectangle3d *result);
bool real_rectangle2d_compute_intersection(real_rectangle2d const *a, real_rectangle2d const *b, real_rectangle2d *result);
bool real_rectangle3d_compute_intersection(real_rectangle3d const *a, real_rectangle3d const *b, real_rectangle3d *result);
real real_rectangle2d_area(real_rectangle2d const *bounds);
void real_rectangle2d_clamp_bounds(real_rectangle2d *clampee, real_rectangle2d const *clamper);
real_rectangle2d *real_rectangle2d_enclose_points(real_rectangle2d *bounds, long point_count, real_point2d const *const points);
real_rectangle3d *real_rectangle3d_enclose_points(real_rectangle3d *bounds, long point_count, real_point3d const *const points);
real_rectangle2d *real_rectangle2d_enclose_rectangle(real_rectangle2d *bounds, real_rectangle2d const *rectangle);
real_rectangle3d *real_rectangle3d_enclose_rectangle(real_rectangle3d *bounds, real_rectangle3d const *rectangle);
void rectangle2d_compute_nearest_point(real_rectangle2d const *bounds, real_point2d const *point, real_point2d *closest_point);
void rectangle3d_compute_nearest_point(real_rectangle3d const *bounds, real_point3d const *point, real_point3d *closest_point);
long rectangle3d_build_vertices(real_rectangle3d const *bounds, long maximum_vertex_count, real_point3d *const vertices);
long rectangle3d_build_edges(real_rectangle3d const *bounds, long maximum_edge_count, real_point3d (*const edges)[2]);
long rectangle3d_build_faces(real_rectangle3d const *bounds, long maximum_face_count, real_point3d (*const faces)[4]);
bool valid_polygon2d(long point_count, real_point2d const *const points);
bool valid_polygon3d(long point_count, real_point3d const *const points);
long polygon2d_from_bounds(real_rectangle2d const *bounds, long maximum_count, real_point2d *const points);
real polygon2d_perimeter(long point_count, real_point2d const *const points);
real polygon3d_perimeter(long point_count, real_point3d const *const points);
real polygon2d_area(long point_count, real_point2d const *const points);
real polygon3d_area(long point_count, real_point3d const *const points, real_vector3d const *normal);
void plane2d_distance_to_polygon(real_plane2d const *plane, long point_count, real_point2d const *const points, real *min, real *max);
void plane3d_distance_to_polygon(real_plane3d const *plane, long point_count, real_point3d const *const points, real *min, real *max);
long plane2d_clip_polygon(real_plane2d const *plane, bool clip_above, real epsilon, long point_count, real_point2d const *const points, long maximum_clipped_point_count, real_point2d *const clipped_points);
long plane3d_clip_polygon(real_plane3d const *plane, bool clip_above, real epsilon, long point_count, real_point3d const *const points, long maximum_clipped_point_count, real_point3d *const clipped_points);
void project_polygon2d(long point_count, real_point2d const *const points, real_plane3d const *plane, long projection_axis, bool projection_sign, real_point3d *const projected_points);
void project_polygon3d(long point_count, real_point3d const *const points, long projection_axis, bool projection_sign, real_point2d *const projected_points);
bool find_closest_point_on_1plane(real_point3d const *point, real_plane3d const *plane0, real *out_d, real_point3d *result);
bool find_closest_point_on_2planes(real_point3d const *point, real_plane3d const *plane0, real_plane3d const *plane1, real *out_d0, real *out_d1, real_point3d *result);
bool find_closest_point_on_3planes(real_point3d const *point, real_plane3d const *plane0, real_plane3d const *plane1, real_plane3d const *plane2, real *out_d0, real *out_d1, real *out_d2, real_point3d *result, long *plane_to_discard);

void matrix4x3_identity(real_matrix4x3 *matrix);
void matrix4x3_transpose(real_matrix4x3 *matrix);
void matrix4x3_inverse(real_matrix4x3 const *matrix, real_matrix4x3 *result);
void matrix4x3_scale(real_matrix4x3 *matrix, real scale);
void matrix4x3_translation(real_matrix4x3 *matrix, real_point3d const *point);
void matrix4x3_rotation_from_axis_and_angle(real_matrix4x3 *matrix, real_vector3d const *axis, real sine, real cosine);
void matrix4x3_rotation_from_vectors(real_matrix4x3 *matrix, real_vector3d const *forward, real_vector3d const *up);
void matrix4x3_rotation_between_vectors(real_matrix4x3 *matrix, real_vector3d const *from_vector, real_vector3d const *to_vector);
void matrix4x3_rotation_from_angles(real_matrix4x3 *matrix, real yaw, real pitch, real roll);
void matrix4x3_rotation_to_angles(real_matrix4x3 *matrix, real_euler_angles3d *angles);
void matrix4x3_rotation_from_quaternion(real_matrix4x3 *matrix, real_quaternion const *quaternion);
real_quaternion *matrix3x3_rotation_to_quaternion(real_matrix3x3 const *matrix, real_quaternion *quaternion);
void matrix4x3_rotation_to_quaternion(real_matrix4x3 const *matrix, real_quaternion *quaternion);
void matrix4x3_from_point_and_vectors(real_matrix4x3 *matrix, real_point3d const *point, real_vector3d const *forward, real_vector3d const *up);
void matrix4x3_from_point_and_quaternion(real_matrix4x3 *matrix, real_point3d const *point, real_quaternion const *quaternion);
void matrix4x3_from_orientation(real_matrix4x3 *matrix, real_orientation const *orientation);
void matrix4x3_to_orientation(real_matrix4x3 const *matrix, real_orientation *orientation);
void matrix4x3_from_plane(real_matrix4x3 *matrix, real_plane3d const *plane);
void matrix4x3_to_point_and_vectors(real_matrix4x3 const *matrix, real_point3d *point, real_vector3d *forward, real_vector3d *up);
real_vector3d *vector_from_matrices4x3(real_matrix4x3 const *a, real_matrix4x3 const *b, real_vector3d *rotation);
real_point3d *matrix4x3_transform_point(real_matrix4x3 const *matrix, real_point3d const *point, real_point3d *result);
real_vector3d *matrix4x3_transform_vector(real_matrix4x3 const *matrix, real_vector3d const *vector, real_vector3d *result);
real_vector3d *matrix4x3_transform_normal(real_matrix4x3 const *matrix, real_vector3d const *normal, real_vector3d *result);
real_plane3d *matrix4x3_transform_plane(real_matrix4x3 const *matrix, real_plane3d const *plane, real_plane3d *result);
real_point3d *matrix4x3_inverse_transform_point(real_matrix4x3 const *matrix, real_point3d const *point, real_point3d *result);
real_vector3d *matrix4x3_inverse_transform_vector(real_matrix4x3 const *matrix, real_vector3d const *vector, real_vector3d *result);
real_vector3d *matrix4x3_inverse_transform_normal(real_matrix4x3 const *matrix, real_vector3d const *normal, real_vector3d *result);
real_plane3d *matrix4x3_inverse_transform_plane(real_matrix4x3 const *matrix, real_plane3d const *plane, real_plane3d *result);
void matrix4x3_transform_points(real_matrix4x3 const *matrix, long point_count, real_point3d const *const points, real_point3d *const results);
void matrix4x3_inverse_transform_points(real_matrix4x3 const *matrix, long point_count, real_point3d const *const points, real_point3d *const results);
void matrix4x3_multiply(real_matrix4x3 const *a, real_matrix4x3 const *b, real_matrix4x3 *result);
real matrix3x3_determinant(real_matrix3x3 const *matrix);
real_matrix3x3 *matrix3x3_transpose(real_matrix3x3 const *matrix, real_matrix3x3 *result);
real_matrix3x3 *matrix3x3_inverse(real_matrix3x3 const *matrix, real determinant, real_matrix3x3 *result);
real_matrix3x3 *matrix3x3_from_forward_and_up(real_matrix3x3 *matrix, real_vector3d const *forward, real_vector3d const *up);
real_matrix3x3 *matrix3x3_from_axis_and_angle(real_matrix3x3 *matrix, real_vector3d const *axis, real sine, real cosine);
real_matrix3x3 *matrix3x3_multiply(real_matrix3x3 const *a, real_matrix3x3 const *b, real_matrix3x3 *result);
real_vector3d *matrix3x3_transform_vector(real_matrix3x3 const *matrix, real_vector3d const *vector, real_vector3d *result);
real_vector3d *matrix3x3_inverse_transform_vector(real_matrix3x3 const *matrix, real_vector3d const *vector, real_vector3d *result);
bool linear_equation_solve_3x3(real_matrix3x3 const *a, real_vector3d const *b, real_vector3d *x);
bool linear_equation_solve_4x4(real const a[4][4], real_vector4d const *b, real_vector4d *x);
bool singular_value_decomposition(real const *matrix, long row_count, long column_count, real *out_singular_values, real *out_range_basis_matrix, real *out_nullspace_basis_matrix);

inline real sine(real angle);
inline real cosine(real angle);
inline real tangent(real angle);
inline real arctangent(real y, real x);
inline real arccosine(real x);
inline real arcsine(real x);
inline real signed_angular_difference(real angle1, real angle2);
inline real square_root(real x);
inline real reciprocal_square_root(real x);
inline real power(real a, real b);
inline real shade_scalar(real v0, real v1, real v2, real s, real t);
inline void shade_vector3d(real_vector3d const *v0, real_vector3d const *v1, real_vector3d const *v2, real s, real t, real_vector3d *result);
inline real_point2d *set_real_point2d(real_point2d *p, real x, real y);
inline real_vector2d *set_real_vector2d(real_vector2d *v, real i, real j);
inline real_point2d *point_from_line2d(real_point2d const *p, real_vector2d const *v, real t, real_point2d *result);
inline real_vector2d *vector_from_points2d(real_point2d const *a, real_point2d const *b, real_vector2d *result);
inline real_vector2d *scale_vector2d(real_vector2d const *v, real c, real_vector2d *result);
inline real_vector2d *rotate_vector2d(real_vector2d const *v, real sine, real cosine, real_vector2d *result);
inline real magnitude_squared2d(real_vector2d const *v);
inline real magnitude2d(real_vector2d const *v);
inline real normalize2d(real_vector2d *v);
inline real_vector2d *fast_normalize2d(real_vector2d *v);
inline real distance_squared2d(real_point2d const *a, real_point2d const *b);
inline real distance2d(real_point2d const *a, real_point2d const *b);
inline real dot_product2d(real_vector2d const *a, real_vector2d const *b);
inline real cross_product2d(real_vector2d const *a, real_vector2d const *b);
inline real_vector2d *negate_vector2d(real_vector2d const *a, real_vector2d *result);
inline short projection_from_vector3d(real_vector3d const *n);
inline bool projection_sign_from_vector3d(real_vector3d const *n, short projection);
inline real_point2d *project_point3d(real_point3d const *p3d, short projection, bool sign, real_point2d *p2d);
inline real_point3d *project_point2d(real_point2d const *p2d, real_plane3d const *plane, short projection, bool sign, real_point3d *p3d);
inline real_point3d *set_real_point3d(real_point3d *p, real x, real y, real z);
inline real_vector3d *set_real_vector3d(real_vector3d *v, real i, real j, real k);
inline real_point3d *point_from_line3d(real_point3d const *p, real_vector3d const *v, real t, real_point3d *result);
inline real_vector3d *vector_from_points3d(real_point3d const *a, real_point3d const *b, real_vector3d *result);
inline real_vector3d *scale_vector3d(real_vector3d const *a, real c, real_vector3d *result);
inline real magnitude_squared3d(real_vector3d const *v);
inline double magnitude_squared3d(double_vector3d const *v);
inline real magnitude3d(real_vector3d const *v);
inline real normalize3d(real_vector3d *v);
inline real_vector3d *fast_normalize3d(real_vector3d *v);
inline bool limit3d(real_vector3d *vector, real length);
inline real distance_squared3d(real_point3d const *a, real_point3d const *b);
inline real distance3d(real_point3d const *a, real_point3d const *b);
inline real_point3d *midpoint3d(real_point3d const *p0, real_point3d const *p1, real_point3d *result);
inline real dot_product3d(real_vector3d const *a, real_vector3d const *b);
inline double dot_product3d(double_vector3d const *a, double_vector3d const *b);
inline real_vector3d *cross_product3d(real_vector3d const *a, real_vector3d const *b, real_vector3d *result);
inline double_vector3d *cross_product3d(double_vector3d const *a, double_vector3d const *b, double_vector3d *result);
inline real cross_product_magnitude3d(real_vector3d const *a, real_vector3d const *b);
inline real triple_product3d(real_vector3d const *a, real_vector3d const *b, real_vector3d const *n);
inline real_vector3d *add_vectors3d(real_vector3d const *a, real_vector3d const *b, real_vector3d *result);
inline real_vector3d *subtract_vectors3d(real_vector3d const *a, real_vector3d const *b, real_vector3d *result);
inline real_vector4d *set_real_vector4d(real_vector4d *v, real i, real j, real k, real l);
inline real_vector4d *offset_vector4d(real_vector4d const *u, real_vector4d const *v, real t, real_vector4d *result);
inline real_vector3d *negate_vector3d(real_vector3d const *a, real_vector3d *result);
inline real magnitude4d(real_vector4d const *v);
inline real dot_product4d(real_vector4d const *a, real_vector4d const *b);
inline real magnitude_squared4d(real_vector4d const *v);
inline real point_to_line_distance3d(real_point3d const *point, real_point3d const *base, real_vector3d const *height);
inline real_plane2d *plane2d_from_points(real_plane2d *plane, real_point2d const *point0, real_point2d const *point1);
inline real plane2d_distance_to_point(real_plane2d const *plane, real_point2d const *point);
inline real vector_intersect_plane2d(real_point2d const *point, real_vector2d const *vector, real_plane2d const *plane);
inline real_plane3d *plane3d_from_point_and_normal(real_plane3d *plane, real_point3d const *point, real_vector3d const *normal);
inline real_plane3d *plane3d_from_points(real_plane3d *plane, real_point3d const *point0, real_point3d const *point1, real_point3d const *point2);
inline real_plane3d *plane3d_negate(real_plane3d const *plane, real_plane3d *result);
inline real plane3d_distance_to_point(real_plane3d const *plane, real_point3d const *point);
inline real vector_intersect_plane3d(real_point3d const *point, real_vector3d const *vector, real_plane3d const *plane);
inline bool point_in_circle(real_point2d const *point, real_point2d const *center, real radius);
inline bool point_in_sphere(real_point3d const *point, real_point3d const *center, real radius);
inline real_rectangle2d *offset_real_rectangle2d(real_rectangle2d *rectangle, real dx, real dy);
inline bool rectangle_intersects_rectangle2d(real_rectangle2d const *bounds0, real_rectangle2d const *bounds1);
inline real_quaternion *set_real_quaternion(real_quaternion *q, real i, real j, real k, real w);
inline real_euler_angles2d *set_real_euler_angles2d(real_euler_angles2d *angles, real pitch, real yaw);
inline real uniform_cubic_spline(real f0, real f1, real f2, real f3, real t0, real h, real t);
inline void uniform_cubic_spline_vector3d(real_vector3d *result, real_vector3d const *f0, real_vector3d const *f1, real_vector3d const *f2, real_vector3d const *f3, real t0, real h, real t);
inline real nonuniform_cubic_spline(real f0, real f1, real f2, real f3, real t0, real t1, real t2, real t3, real t);
inline void nonuniform_cubic_spline_vector3d(real_vector3d *result, real_vector3d const *f0, real_vector3d const *f1, real_vector3d const *f2, real_vector3d const *f3, real t0, real t1, real t2, real t3, real t);
inline bool valid_real(real n);
inline bool valid_realcmp(real x, real y);
inline bool valid_real_point2d(real_point2d const *p);
inline bool valid_real_vector2d(real_vector2d const *v);
inline bool valid_real_point3d(real_point3d const *p);
inline bool valid_real_vector3d(real_vector3d const *v);
inline bool valid_real_normal3d(real_vector3d const *n);
inline bool valid_real_quaternion(real_quaternion const *q);
inline bool valid_real_orientation(real_orientation const *o);
inline bool valid_real_plane3d(real_plane3d const *p);
inline bool valid_real_vector3d_axes2(real_vector3d const *f, real_vector3d const *u);
inline bool valid_real_vector3d_axes3(real_vector3d const *f, real_vector3d const *l, real_vector3d const *u);
inline bool valid_real_matrix4x3(real_matrix4x3 const *m);
inline real dequantize_byte_to_real(real min, real max, unsigned char value);
inline real_rectangle3d *dequantize_byte_to_real_rectangle3d(real_rectangle3d const *parent, byte_rectangle3d const *rectangle, real_rectangle3d *result);
inline void interpolate_scalar(real *current, real desired, real maximum_speed);
inline real_rectangle2d *set_real_rectangle2d(real_rectangle2d *bounds, real x0, real x1, real y0, real y1);
inline real_rectangle3d *set_real_rectangle3d(real_rectangle3d *bounds, real x0, real x1, real y0, real y1, real z0, real z1);
inline real_rectangle2d *real_rectangle2d_scale_about_origin(real_rectangle2d const *bounds, real scale, real_rectangle2d *result);
inline real_rectangle2d *real_rectangle2d_expand(real_rectangle2d const *bounds, real delta, real_rectangle2d *result);
inline real_rectangle2d *real_rectangle2d_enclose_point(real_rectangle2d *bounds, real_point2d const *point);
inline real_rectangle3d *real_rectangle3d_enclose_point(real_rectangle3d *bounds, real_point3d const *point);
inline real_point2d *intersection_point2d(real_point2d const *p0, real_point2d const *p1, real d0, real d1, real_point2d *point);
inline real_point3d *intersection_point3d(real_point3d const *p0, real_point3d const *p1, real d0, real d1, real_point3d *point);
inline long real_to_long_round(real x);
inline long real_to_long_floor(real x);
inline long real_to_long_ceiling(real x);
inline long real_to_long_chop(real x);
inline real_vector4d *subtract_vectors4d(real_vector4d const *a, real_vector4d const *b, real_vector4d *result);
inline bool valid_real_vector3d_right_handed_axes3(real_vector3d const *f, real_vector3d const *l, real_vector3d const *u);
inline bool valid_real_normal2d(real_vector2d const *n);
inline real_vector3d *approximate_normalize3d(real_vector3d *v);
inline bool plane3d_passes_through_point(real_plane3d const *plane, real_point3d const *point, real epsilon);
inline bool valid_real_sine_cosine(real sine, real cosine);
inline bool valid_real_plane2d(real_plane2d const *p);
inline bool rectangle_intersects_rectangle3d(real_rectangle3d const *bounds0, real_rectangle3d const *bounds1);
inline bool limit2d(real_vector2d *vector, real length);
inline long get_real_vector3d_checksum(real_vector3d const *vector);
inline long get_real_point3d_checksum(real_point3d const *point);
inline real approximate_reciprocal(real x);
inline real approximate_reciprocal_square_root(real x);
inline real approximate_square_root(real x);
inline bool valid_real_rgb_color(real_rgb_color const *c);
inline bool valid_real_argb_color(real_argb_color const *c);

/* ---------- globals */

extern real_vector2d const *global_backward2d;
extern real_vector3d const *global_backward3d;
extern real_vector3d const *global_down3d;
extern real_vector2d const *global_forward2d;
extern real_vector3d const *global_forward3d;
extern real_matrix4x3 const *global_identity4x3;
extern real_orientation const *global_identity_orientation;
extern real_quaternion const *global_identity_quaternion;
extern real_vector2d const *global_left2d;
extern real_vector3d const *global_left3d;
extern real_matrix4x3 const *global_negative_identity4x3;
extern real_point2d const *global_negative_x_axis2d;
extern real_point3d const *global_negative_x_axis3d;
extern real_point2d const *global_negative_y_axis2d;
extern real_point3d const *global_negative_y_axis3d;
extern real_point3d const *global_negative_z_axis3d;
extern real_rectangle2d const *global_null_rectangle2d;
extern real_rectangle3d const *global_null_rectangle3d;
extern real_point2d const *global_origin2d;
extern real_point3d const *global_origin3d;
extern real_vector2d const *global_right2d;
extern real_vector3d const *global_right3d;
extern real_vector3d const *global_up3d;
extern real_point2d const *global_x_axis2d;
extern real_point3d const *global_x_axis3d;
extern real_point2d const *global_y_axis2d;
extern real_point3d const *global_y_axis3d;
extern real_point3d const *global_z_axis3d;
extern real_euler_angles2d const *global_zero_angles2d;
extern real_euler_angles3d const *global_zero_angles3d;
extern real_rectangle2d const *global_zero_rectangle2d;
extern real_rectangle3d const *global_zero_rectangle3d;
extern real_vector2d const *global_zero_vector2d;
extern real_vector3d const *global_zero_vector3d;
extern short const global_projection3d_mappings[3][2][2];

/* ---------- inline code */

inline real sine(real angle)
{
	return sin(angle);
}

inline real cosine(real angle)
{
	return cos(angle);
}

inline real tangent(real angle)
{
	return tan(angle);
}

inline real arctangent(real y, real x)
{
	return atan2(y, x);
}

inline real arccosine(real x)
{
	return acos(x);
}

inline real arcsine(real x)
{
	return asin(x);
}

inline real signed_angular_difference(real angle1, real angle2)
{
	real delta = angle2 - angle1;

	if (delta >= _pi)
	{
		delta -= 2.0f * _pi;
	}

	if (delta <= -_pi)
	{
		delta += 2.0f * _pi;
	}

	return delta;
}

inline real square_root(real x)
{
	return sqrt(x);
}

inline real reciprocal_square_root(real x)
{
	return 1.0f / square_root(x);
}

inline real power(real a, real b)
{
	return (real)pow(a, b);
}

inline real shade_scalar(real v0, real v1, real v2, real s, real t)
{
	return (v1 - v0) * s + v0 + (v2 - v0) * t;
}

inline void shade_vector3d(real_vector3d const *v0, real_vector3d const *v1, real_vector3d const *v2, real s, real t, real_vector3d *result)
{
	result->i = shade_scalar(v0->i, v1->i, v2->i, s, t);
	result->j = shade_scalar(v0->j, v1->j, v2->j, s, t);
	result->k = shade_scalar(v0->k, v1->k, v2->k, s, t);
}

inline real_point2d *set_real_point2d(real_point2d *p, real x, real y)
{
	p->n[0] = x;
	p->n[1] = y;
	return p;
}

inline real_vector2d *set_real_vector2d(real_vector2d *v, real i, real j)
{
	v->n[0] = i;
	v->n[1] = j;
	return v;
}

inline real_point2d *point_from_line2d(real_point2d const *p, real_vector2d const *v, real t, real_point2d *result)
{
	result->x = v->i * t + p->x;
	result->y = v->j * t + p->y;

	return result;
}

inline real_vector2d *vector_from_points2d(real_point2d const *a, real_point2d const *b, real_vector2d *result)
{
	result->i = b->x - a->x;
	result->j = b->y - a->y;
	return result;
}

inline real_vector2d *scale_vector2d(real_vector2d const *v, real c, real_vector2d *result)
{
	result->n[0] = c * v->n[0];
	result->n[1] = c * v->n[1];
	return result;
}

inline real_vector2d *rotate_vector2d(real_vector2d const *v, real sine, real cosine, real_vector2d *result)
{
	real j = sine * v->i + cosine * v->j;
	result->i = cosine * v->i - sine * v->j;
	result->j = j;
	return result;
}

inline real magnitude_squared2d(real_vector2d const *v)
{
	return v->i * v->i + v->j * v->j;
}

inline real magnitude2d(real_vector2d const *v)
{
	return square_root(magnitude_squared2d(v));
}

inline real normalize2d(real_vector2d *v)
{
	real magnitude = magnitude2d(v);

	if (!realcmp(magnitude, 0.0f))
	{
		scale_vector2d(v, 1.0f / magnitude, v);
	}
	else
	{
		magnitude = 0.0f;
	}

	return magnitude;
}

inline real_vector2d *fast_normalize2d(real_vector2d *v)
{
	real magnitude_squared = magnitude_squared2d(v);

	if (magnitude_squared != 0.0f)
	{
		scale_vector2d(v, reciprocal_square_root(magnitude_squared), v);
	}

	return v;
}

inline real distance_squared2d(real_point2d const *a, real_point2d const *b)
{
	real_vector2d v;
	return magnitude_squared2d(vector_from_points2d(a, b, &v));
}

inline real distance2d(real_point2d const *a, real_point2d const *b)
{
	return square_root(distance_squared2d(a, b));
}

inline real dot_product2d(real_vector2d const *a, real_vector2d const *b)
{
	return a->n[0] * b->n[0] + a->n[1] * b->n[1];
}

inline real cross_product2d(real_vector2d const *a, real_vector2d const *b)
{
	return a->i * b->j - a->j * b->i;
}

inline real_vector2d *negate_vector2d(real_vector2d const *a, real_vector2d *result)
{
	result->n[0] = -a->n[0];
	result->n[1] = -a->n[1];
	return result;
}

inline short projection_from_vector3d(real_vector3d const *n)
{
	real i = (real)fabs(n->i);
	real j = (real)fabs(n->j);
	real k = (real)fabs(n->k);
	if (k >= j && k >= i)
	{
		return _z;
	}
	else if (j >= i)
	{
		return _y;
	}
	else
	{
		return _x;
	}
}

inline bool projection_sign_from_vector3d(real_vector3d const *n, short projection)
{
	match_assert(REAL_MATH_H, 1051, projection>=_x && projection<=_z);

	return n->n[projection] > 0.0f;
}

inline real_point2d *project_point3d(real_point3d const *p3d, short projection, bool sign, real_point2d *p2d)
{
	match_assert(REAL_MATH_H, 1062, projection>=_x && projection<=_z);

	set_real_point2d(
		p2d,
		p3d->n[global_projection3d_mappings[projection][sign][0]],
		p3d->n[global_projection3d_mappings[projection][sign][1]]);

	return p2d;
}

inline real_point3d *project_point2d(real_point2d const *p2d, real_plane3d const *plane, short projection, bool sign, real_point3d *p3d)
{
	short component_b;
	short component_a;

	component_a = global_projection3d_mappings[projection][sign][0];
	component_b = global_projection3d_mappings[projection][sign][1];

	match_assert(REAL_MATH_H, 1081, projection>=_x && projection<=_z);

	p3d->n[component_a] = p2d->n[0];
	p3d->n[component_b] = p2d->n[1];
	p3d->n[projection] = realcmp(plane->n.n[projection], 0.0f)
		? 0.0f
		: (plane->d - plane->n.n[component_a] * p2d->n[0] - plane->n.n[component_b] * p2d->n[1]) / plane->n.n[projection];
	return p3d;
}

inline real_point3d *set_real_point3d(real_point3d *p, real x, real y, real z)
{
	p->n[0] = x;
	p->n[1] = y;
	p->n[2] = z;
	return p;
}

inline real_vector3d *set_real_vector3d(real_vector3d *v, real i, real j, real k)
{
	v->n[0] = i;
	v->n[1] = j;
	v->n[2] = k;
	return v;
}

inline real_point3d *point_from_line3d(real_point3d const *p, real_vector3d const *v, real t, real_point3d *result)
{
	result->x = v->i * t + p->x;
	result->y = v->j * t + p->y;
	result->z = v->k * t + p->z;

	return result;
}

inline real_vector3d *vector_from_points3d(real_point3d const *a, real_point3d const *b, real_vector3d *result)
{
	result->i = b->n[0] - a->n[0];
	result->j = b->n[1] - a->n[1];
	result->k = b->n[2] - a->n[2];
	return result;
}

inline real_vector3d *scale_vector3d(real_vector3d const *a, real c, real_vector3d *result)
{
	result->n[0] = c * a->n[0];
	result->n[1] = c * a->n[1];
	result->n[2] = c * a->n[2];
	return result;
}

inline real magnitude_squared3d(real_vector3d const *v)
{
	return v->i * v->i + v->j * v->j + v->k * v->k;
}

inline double magnitude_squared3d(double_vector3d const *v)
{
	return v->i * v->i + v->j * v->j + v->k * v->k;
}

inline real magnitude3d(real_vector3d const *v)
{
	return square_root(magnitude_squared3d(v));
}

inline real normalize3d(real_vector3d *v)
{
	real magnitude = magnitude3d(v);

	if (!realcmp(magnitude, 0.0f))
	{
		scale_vector3d(v, 1.0f / magnitude, v);
	}
	else
	{
		magnitude = 0.0f;
	}

	return magnitude;
}

inline real_vector3d *fast_normalize3d(real_vector3d *v)
{
	real magnitude_squared = magnitude_squared3d(v);

	if (magnitude_squared != 0.0f)
	{
		scale_vector3d(v, reciprocal_square_root(magnitude_squared), v);
	}

	return v;
}

inline bool limit3d(real_vector3d *vector, real length)
{
	real magnitude_squared = magnitude_squared3d(vector);
	if (magnitude_squared > length * length)
	{
		scale_vector3d(vector, length * reciprocal_square_root(magnitude_squared), vector);
		return true;
	}
	return false;
}

inline real distance_squared3d(real_point3d const *a, real_point3d const *b)
{
	real_vector3d v;
	return magnitude_squared3d(vector_from_points3d(a, b, &v));
}

inline real distance3d(real_point3d const *a, real_point3d const *b)
{
	return square_root(distance_squared3d(a, b));
}

inline real_point3d *midpoint3d(real_point3d const *p0, real_point3d const *p1, real_point3d *result)
{
	result->n[0] = (p0->n[0] + p1->n[0]) * 0.5f;
	result->n[1] = (p0->n[1] + p1->n[1]) * 0.5f;
	result->n[2] = (p0->n[2] + p1->n[2]) * 0.5f;
	return result;
}

inline real dot_product3d(real_vector3d const *a, real_vector3d const *b)
{
	return a->i * b->i + a->j * b->j + a->k * b->k;
}

inline double dot_product3d(double_vector3d const *a, double_vector3d const *b)
{
	return a->i * b->i + a->j * b->j + a->k * b->k;
}

inline real_vector3d *cross_product3d(real_vector3d const *a, real_vector3d const *b, real_vector3d *result)
{
	real k = a->i * b->j - a->j * b->i;
	real j = a->k * b->i - a->i * b->k;
	result->i = a->j * b->k - a->k * b->j;
	result->j = j;
	result->k = k;
	return result;
}

inline double_vector3d *cross_product3d(double_vector3d const *a, double_vector3d const *b, double_vector3d *result)
{
	double k = a->n[0] * b->n[1] - a->n[1] * b->n[0];
	double j = a->n[2] * b->n[0] - a->n[0] * b->n[2];
	result->n[0] = a->n[1] * b->n[2] - a->n[2] * b->n[1];
	result->n[1] = j;
	result->n[2] = k;
	return result;
}

inline real cross_product_magnitude3d(real_vector3d const *a, real_vector3d const *b)
{
	real_vector3d c;

	return magnitude3d(cross_product3d(a, b, &c));
}

inline real triple_product3d(real_vector3d const *a, real_vector3d const *b, real_vector3d const *n)
{
	real_vector3d c;

	return dot_product3d(cross_product3d(a, b, &c), n);
}

inline real_vector3d *add_vectors3d(real_vector3d const *a, real_vector3d const *b, real_vector3d *result)
{
	result->n[0] = a->n[0] + b->n[0];
	result->n[1] = a->n[1] + b->n[1];
	result->n[2] = a->n[2] + b->n[2];
	return result;
}

inline real_vector3d *subtract_vectors3d(real_vector3d const *a, real_vector3d const *b, real_vector3d *result)
{
	result->n[0] = a->n[0] - b->n[0];
	result->n[1] = a->n[1] - b->n[1];
	result->n[2] = a->n[2] - b->n[2];
	return result;
}

inline real_vector4d *set_real_vector4d(real_vector4d *v, real i, real j, real k, real l)
{
	v->i = i;
	v->j = j;
	v->k = k;
	v->l = l;
	return v;
}

inline real_vector4d *offset_vector4d(real_vector4d const *u, real_vector4d const *v, real t, real_vector4d *result)
{
	result->i = v->i * t + u->i;
	result->j = v->j * t + u->j;
	result->k = v->k * t + u->k;
	result->l = v->l * t + u->l;

	return result;
}

inline real_vector3d *negate_vector3d(real_vector3d const *a, real_vector3d *result)
{
	result->i = -a->i;
	result->j = -a->j;
	result->k = -a->k;
	return result;
}

inline real magnitude4d(real_vector4d const *v)
{
	return square_root(magnitude_squared4d(v));
}

inline real dot_product4d(real_vector4d const *a, real_vector4d const *b)
{
	return a->i * b->i + a->j * b->j + a->k * b->k + a->l * b->l;
}

inline real magnitude_squared4d(real_vector4d const *v)
{
	return v->i * v->i + v->j * v->j + v->k * v->k + v->l * v->l;
}

inline real point_to_line_distance3d(real_point3d const *point, real_point3d const *base, real_vector3d const *height)
{
	real dist_sq = point_to_line_distance_squared3d(point, base, height);
	real result = square_root(dist_sq);
	return result;
}

inline real_plane2d *plane2d_from_points(real_plane2d *plane, real_point2d const *point0, real_point2d const *point1)
{
	plane->n.i = point1->y - point0->y;
	plane->n.j = point0->x - point1->x;

	if (normalize2d(&plane->n) != 0.0f)
	{
		plane->d = dot_product2d((real_vector2d const *)point0, &plane->n);

		return plane;
	}
	else
	{
		plane->d = 0.0f;

		return NULL;
	}
}

inline real plane2d_distance_to_point(real_plane2d const *plane, real_point2d const *point)
{
	return dot_product2d((real_vector2d const *)point, &plane->n) - plane->d;
}

inline real vector_intersect_plane2d(real_point2d const *point, real_vector2d const *vector, real_plane2d const *plane)
{
	real result;
	real plane_dot_vector = dot_product2d(&plane->n, vector);

	if (plane_dot_vector != 0.0f)
	{
		result = -plane2d_distance_to_point(plane, point) / plane_dot_vector;
	}
	else
	{
		match_real_math_vwarn(1502, false, "vector intersecting a parallel plane, no valid result");
		result = 0.0f;
	}

	return result;
}

inline real_plane3d *plane3d_from_point_and_normal(real_plane3d *plane, real_point3d const *point, real_vector3d const *normal)
{
	plane->n = *normal;
	plane->d = dot_product3d((real_vector3d const *)point, &plane->n);

	return plane;
}

inline real_plane3d *plane3d_from_points(real_plane3d *plane, real_point3d const *point0, real_point3d const *point1, real_point3d const *point2)
{
	real_vector3d a;
	real_vector3d b;

	vector_from_points3d(point0, point1, &a);
	vector_from_points3d(point0, point2, &b);
	cross_product3d(&a, &b, &plane->n);

	if (normalize3d(&plane->n) != 0.0f)
	{
		plane->d = dot_product3d((real_vector3d const *)point0, &plane->n);

		return plane;
	}
	else
	{
		plane->d = 0.0f;

		return NULL;
	}
}

inline real_plane3d *plane3d_negate(real_plane3d const *plane, real_plane3d *result)
{
	negate_vector3d(&plane->n, &result->n);
	result->d = -plane->d;

	return result;
}

inline real plane3d_distance_to_point(real_plane3d const *plane, real_point3d const *point)
{
	return point->x * plane->n.i + point->y * plane->n.j + point->z * plane->n.k - plane->d;
}

inline real vector_intersect_plane3d(real_point3d const *point, real_vector3d const *vector, real_plane3d const *plane)
{
	real result;
	real plane_dot_vector = dot_product3d(&plane->n, vector);

	if (plane_dot_vector != 0.0f)
	{
		result = -plane3d_distance_to_point(plane, point) / plane_dot_vector;
	}
	else
	{
		match_real_math_vwarn(1601, false, "vector intersecting a parallel plane, no valid result");
		result = 0.0f;
	}

	return result;
}

inline bool point_in_circle(real_point2d const *point, real_point2d const *center, real radius)
{
	return distance_squared2d(point, center) <= radius * radius;
}

inline bool point_in_sphere(real_point3d const *point, real_point3d const *center, real radius)
{
	return distance_squared3d(point, center) <= radius * radius;
}

inline real_rectangle2d *offset_real_rectangle2d(real_rectangle2d *rectangle, real dx, real dy)
{
	return rectangle->x0 += dx, rectangle->y0 += dy, rectangle->x1 += dx, rectangle->y1 += dy, rectangle;
}

inline bool rectangle_intersects_rectangle2d(real_rectangle2d const *bounds0, real_rectangle2d const *bounds1)
{
	return bounds0->x0 <= bounds1->x1
		&& bounds0->x1 >= bounds1->x0
		&& bounds0->y0 <= bounds1->y1
		&& bounds0->y1 >= bounds1->y0;
}

inline real_quaternion *set_real_quaternion(real_quaternion *q, real i, real j, real k, real w)
{
	q->v.i = i;
	q->v.j = j;
	q->v.k = k;
	q->w = w;

	return q;
}

inline real_euler_angles2d *set_real_euler_angles2d(real_euler_angles2d *angles, real pitch, real yaw)
{
	angles->pitch = pitch;
	angles->yaw = yaw;
	return angles;
}

inline real uniform_cubic_spline(real f0, real f1, real f2, real f3, real t0, real h, real t)
{
	match_assert(REAL_MATH_H, 1690, h > 0.0f);
	match_assert(REAL_MATH_H, 1691, t >= t0 && t <= t0 + 3.0f*h);

	f3 = f3 - f2;
	f2 = f2 - f1;
	f1 = f1 - f0;
	f3 = f3 - f2;
	f2 = f2 - f1;
	f3 = f3 - f2;

	return ((f3 * (t - (t0 + 2.0f * h)) / (3.0f * h)
		+ f2) * (t - (t0 + h)) / (2.0f * h)
		+ f1) * (t - t0) / h + f0;
}

inline void uniform_cubic_spline_vector3d(real_vector3d *result, real_vector3d const *f0, real_vector3d const *f1, real_vector3d const *f2, real_vector3d const *f3, real t0, real h, real t)
{
	result->n[0] = uniform_cubic_spline(f0->n[0], f1->n[0], f2->n[0], f3->n[0], t0, h, t);
	result->n[1] = uniform_cubic_spline(f0->n[1], f1->n[1], f2->n[1], f3->n[1], t0, h, t);
	result->n[2] = uniform_cubic_spline(f0->n[2], f1->n[2], f2->n[2], f3->n[2], t0, h, t);
}

inline real nonuniform_cubic_spline(real f0, real f1, real f2, real f3, real t0, real t1, real t2, real t3, real t)
{
	match_assert(REAL_MATH_H, 1712, t>= t0 && t <= t3);

	f3 = (f3 - f2) / (t3 - t2);
	f2 = (f2 - f1) / (t2 - t1);
	f1 = (f1 - f0) / (t1 - t0);
	f3 = (f3 - f2) / (t3 - t1);
	f2 = (f2 - f1) / (t2 - t0);
	f3 = (f3 - f2) / (t3 - t0);

	return ((f3 * (t - t2) + f2) * (t - t1) + f1) * (t - t0) + f0;
}

inline void nonuniform_cubic_spline_vector3d(real_vector3d *result, real_vector3d const *f0, real_vector3d const *f1, real_vector3d const *f2, real_vector3d const *f3, real t0, real t1, real t2, real t3, real t)
{
	result->i = nonuniform_cubic_spline(f0->i, f1->i, f2->i, f3->i, t0, t1, t2, t3, t);
	result->j = nonuniform_cubic_spline(f0->j, f1->j, f2->j, f3->j, t0, t1, t2, t3, t);
	result->k = nonuniform_cubic_spline(f0->k, f1->k, f2->k, f3->k, t0, t1, t2, t3, t);
}

inline bool valid_real(real n)
{
	return (*(unsigned long *)&n & 0x7F800000) != 0x7F800000;
}

inline bool valid_realcmp(real x, real y)
{
	real d = x - y;
	return valid_real(d) && fabs(d) < _valid_real_epsilon;
}

inline bool valid_real_point2d(real_point2d const *p)
{
	return valid_real(p->n[0]) && valid_real(p->n[1]);
}

inline bool valid_real_vector2d(real_vector2d const *v)
{
	return valid_real(v->n[0]) && valid_real(v->n[1]);
}

inline bool valid_real_point3d(real_point3d const *p)
{
	return valid_real(p->n[0]) && valid_real(p->n[1]) && valid_real(p->n[2]);
}

inline bool valid_real_vector3d(real_vector3d const *v)
{
	return valid_real(v->n[0]) && valid_real(v->n[1]) && valid_real(v->n[2]);
}

inline bool valid_real_normal3d(real_vector3d const *n)
{
	return valid_realcmp(magnitude_squared3d(n), 1.0f);
}

inline bool valid_real_quaternion(real_quaternion const *q)
{
	return valid_realcmp(q->v.i * q->v.i + q->v.j * q->v.j + q->v.k * q->v.k + q->w * q->w, 1.0f);
}

inline bool valid_real_orientation(real_orientation const *o)
{
	return valid_real(o->scale) && valid_real_quaternion(&o->rotation) && valid_real_point3d(&o->translation);
}

inline bool valid_real_plane3d(real_plane3d const *p)
{
	return valid_real_normal3d(&p->n) && valid_real(p->d);
}

inline bool valid_real_vector3d_axes2(real_vector3d const *f, real_vector3d const *u)
{
	return valid_real_normal3d(f)
		&& valid_real_normal3d(u)
		&& valid_realcmp(dot_product3d(f, u), 0.0f);
}

inline bool valid_real_vector3d_axes3(real_vector3d const *f, real_vector3d const *l, real_vector3d const *u)
{
	return valid_real_normal3d(f)
		&& valid_real_normal3d(l)
		&& valid_real_normal3d(u)
		&& valid_realcmp(dot_product3d(f, l), 0.0f)
		&& valid_realcmp(dot_product3d(l, u), 0.0f)
		&& valid_realcmp(dot_product3d(u, f), 0.0f);
}

inline bool valid_real_matrix4x3(real_matrix4x3 const *m)
{
	return valid_real(m->scale)
		&& valid_real_vector3d_axes3(&m->forward, &m->left, &m->up)
		&& valid_real_point3d(&m->position);
}

inline real dequantize_byte_to_real(real min, real max, unsigned char value)
{
	return value == UNSIGNED_CHAR_MAX ? max : (max - min) * (value / (real)UNSIGNED_CHAR_MAX) + min;
}

inline real_rectangle3d *dequantize_byte_to_real_rectangle3d(real_rectangle3d const *parent, byte_rectangle3d const *rectangle, real_rectangle3d *result)
{
	result->x0 = dequantize_byte_to_real(parent->x0, parent->x1, rectangle->x0);
	result->x1 = dequantize_byte_to_real(parent->x0, parent->x1, rectangle->x1);
	result->y0 = dequantize_byte_to_real(parent->y0, parent->y1, rectangle->y0);
	result->y1 = dequantize_byte_to_real(parent->y0, parent->y1, rectangle->y1);
	result->z0 = dequantize_byte_to_real(parent->z0, parent->z1, rectangle->z0);
	result->z1 = dequantize_byte_to_real(parent->z0, parent->z1, rectangle->z1);

	return result;
}

inline void interpolate_scalar(real *current, real desired, real maximum_speed)
{
	real difference = desired - *current;
	*current += CLAMP(difference, -maximum_speed, maximum_speed);
}

inline real_rectangle2d *set_real_rectangle2d(real_rectangle2d *bounds, real x0, real x1, real y0, real y1)
{
	bounds->x0 = x0;
	bounds->x1 = x1;
	bounds->y0 = y0;
	bounds->y1 = y1;
	return bounds;
}

inline real_rectangle3d *set_real_rectangle3d(real_rectangle3d *bounds, real x0, real x1, real y0, real y1, real z0, real z1)
{
	bounds->x0 = x0;
	bounds->x1 = x1;
	bounds->y0 = y0;
	bounds->y1 = y1;
	bounds->z0 = z0;
	bounds->z1 = z1;
	return bounds;
}

inline real_rectangle2d *real_rectangle2d_scale_about_origin(real_rectangle2d const *bounds, real scale, real_rectangle2d *result)
{
	result->x0 = scale * bounds->x0;
	result->x1 = scale * bounds->x1;
	result->y0 = scale * bounds->y0;
	result->y1 = scale * bounds->y1;
	return result;
}

inline real_rectangle2d *real_rectangle2d_expand(real_rectangle2d const *bounds, real delta, real_rectangle2d *result)
{
	result->x0 = bounds->x0 - delta;
	result->x1 = bounds->x1 + delta;
	result->y0 = bounds->y0 - delta;
	result->y1 = bounds->y1 + delta;

	return result;
}

inline real_rectangle2d *real_rectangle2d_enclose_point(real_rectangle2d *bounds, real_point2d const *point)
{
	if (bounds->x0 > point->x)
	{
		bounds->x0 = point->x;
	}
	if (bounds->x1 < point->x)
	{
		bounds->x1 = point->x;
	}
	if (bounds->y0 > point->y)
	{
		bounds->y0 = point->y;
	}
	if (bounds->y1 < point->y)
	{
		bounds->y1 = point->y;
	}
	return bounds;
}

inline real_rectangle3d *real_rectangle3d_enclose_point(real_rectangle3d *bounds, real_point3d const *point)
{
	if (bounds->x0 > point->x)
	{
		bounds->x0 = point->x;
	}
	if (bounds->x1 < point->x)
	{
		bounds->x1 = point->x;
	}
	if (bounds->y0 > point->y)
	{
		bounds->y0 = point->y;
	}
	if (bounds->y1 < point->y)
	{
		bounds->y1 = point->y;
	}
	if (bounds->z0 > point->z)
	{
		bounds->z0 = point->z;
	}
	if (bounds->z1 < point->z)
	{
		bounds->z1 = point->z;
	}
	return bounds;
}

inline real_point2d *intersection_point2d(real_point2d const *p0, real_point2d const *p1, real d0, real d1, real_point2d *point)
{
	real_vector2d v;

	vector_from_points2d(p0, p1, &v);
	point_from_line2d(p0, &v, d0 / (d0 - d1), point);

	return point;
}

inline real_point3d *intersection_point3d(real_point3d const *p0, real_point3d const *p1, real d0, real d1, real_point3d *point)
{
	real_vector3d v;

	vector_from_points3d(p0, p1, &v);
	point_from_line3d(p0, &v, d0 / (d0 - d1), point);

	return point;
}

inline long real_to_long_round(real x)
{
	long result;

	__asm
	{
		fld x
		fistp result
	}

	return result;
}

inline long real_to_long_floor(real x)
{
	long result;
	long shift = 23 - (((*(long *)&x & 0x7FFFFFFF) >> 23) - 127);

	result = ((*(long *)&x & 0x7FFFFF) | 0x800000) >> shift;
	result = (result ^ (*(long *)&x >> 31)) - (*(long *)&x >> 31);
	result &= ~((((*(long *)&x & 0x7FFFFFFF) >> 23) - 127) >> 31);
	if (*(long *)&x & 0x7FFFFFFF)
	{
		result -= (*(long *)&x >> 31)
			&& (((((*(long *)&x & 0x7FFFFFFF) >> 23) - 127) >> 31) || ((*(long *)&x & 0x7FFFFF) & ((1 << shift) - 1)));
	}

	return result;
}

inline long real_to_long_ceiling(real x)
{
	long result;
	long shift = 23 - (((*(long *)&x & 0x7FFFFFFF) >> 23) - 127);

	result = ((*(long *)&x & 0x7FFFFF) | 0x800000) >> shift;
	result = (result ^ (*(long *)&x >> 31)) - (*(long *)&x >> 31);
	result &= ~((((*(long *)&x & 0x7FFFFFFF) >> 23) - 127) >> 31);
	result += !(*(long *)&x >> 31) && *(long *)&x
		&& (((((*(long *)&x & 0x7FFFFFFF) >> 23) - 127) >> 31) || ((*(long *)&x & 0x7FFFFF) & ((1 << shift) - 1)));

	return result;
}

inline long real_to_long_chop(real x)
{
	long result;
	long shift = 23 - (((*(long *)&x & 0x7FFFFFFF) >> 23) - 127);

	result = ((*(long *)&x & 0x7FFFFF) | 0x800000) >> shift;
	result = (result ^ (*(long *)&x >> 31)) - (*(long *)&x >> 31);
	result &= ~((((*(long *)&x & 0x7FFFFFFF) >> 23) - 127) >> 31);

	return result;
}

inline real_vector4d *subtract_vectors4d(real_vector4d const *a, real_vector4d const *b, real_vector4d *result)
{
	result->i = a->i - b->i;
	result->j = a->j - b->j;
	result->k = a->k - b->k;
	result->l = a->l - b->l;

	return result;
}

inline bool valid_real_vector3d_right_handed_axes3(real_vector3d const *f, real_vector3d const *l, real_vector3d const *u)
{
	return valid_real_vector3d_axes3(f, l, u) && triple_product3d(f, l, u) > 0.0f;
}

inline bool valid_real_normal2d(real_vector2d const *n)
{
	return valid_realcmp(magnitude_squared2d(n), 1.0f);
}

inline real_vector3d *approximate_normalize3d(real_vector3d *v)
{
	real magnitude_squared = magnitude_squared3d(v);

	if (magnitude_squared != 0.0f)
	{
		scale_vector3d(v, approximate_reciprocal_square_root(magnitude_squared), v);
	}

	return v;
}

inline bool plane3d_passes_through_point(real_plane3d const *plane, real_point3d const *point, real epsilon)
{
	real tolerance = 2.0f * fabs(plane->d) * FLT_EPSILON;
	real distance = plane3d_distance_to_point(plane, point);

	/* an original bug: distance is signed, so every point behind the plane passes */
	return distance < MAX(epsilon, tolerance);
}

inline bool valid_real_sine_cosine(real sine, real cosine)
{
	return valid_realcmp(sine * sine + cosine * cosine, 1.0f);
}

inline bool valid_real_plane2d(real_plane2d const *p)
{
	return valid_real_vector2d(&p->n) && valid_real(p->d);
}

inline bool rectangle_intersects_rectangle3d(real_rectangle3d const *bounds0, real_rectangle3d const *bounds1)
{
	return bounds0->x0 <= bounds1->x1
		&& bounds0->x1 >= bounds1->x0
		&& bounds0->y0 <= bounds1->y1
		&& bounds0->y1 >= bounds1->y0
		&& bounds0->z0 <= bounds1->z1
		&& bounds0->z1 >= bounds1->z0;
}

inline bool limit2d(real_vector2d *vector, real length)
{
	real magnitude_squared = magnitude_squared2d(vector);

	if (magnitude_squared > length * length)
	{
		scale_vector2d(vector, reciprocal_square_root(magnitude_squared) * length, vector);

		return true;
	}

	return false;
}

inline real_rgb_color *add_real_rgb_colors(real_rgb_color const *a, real_rgb_color const *b, real_rgb_color *result)
{
	match_assert(REAL_MATH_H, 1925, a);
	match_assert(REAL_MATH_H, 1926, b);
	match_assert(REAL_MATH_H, 1927, result);

	result->red = a->red + b->red;
	result->green = a->green + b->green;
	result->blue = a->blue + b->blue;

	return result;
}

inline real_rgb_color *subtract_real_rgb_colors(real_rgb_color const *a, real_rgb_color const *b, real_rgb_color *result)
{
	match_assert(REAL_MATH_H, 1941, a);
	match_assert(REAL_MATH_H, 1942, b);
	match_assert(REAL_MATH_H, 1943, result);

	result->red = a->red - b->red;
	result->green = a->green - b->green;
	result->blue = a->blue - b->blue;

	return result;
}

inline real_rgb_color *scale_real_rgb_color(real_rgb_color const *color, real scale, real_rgb_color *result)
{
	match_assert(REAL_MATH_H, 1957, color);
	match_assert(REAL_MATH_H, 1958, result);

	result->red = scale * color->red;
	result->green = scale * color->green;
	result->blue = scale * color->blue;

	return result;
}

inline long get_real_vector3d_checksum(real_vector3d const *vector)
{
	long checksum;

	match_assert(REAL_MATH_H, 2031, vector);
	checksum = *(long const *)&vector->i ^ *(long const *)&vector->j ^ *(long const *)&vector->k;

	return checksum;
}

inline long get_real_point3d_checksum(real_point3d const *point)
{
	long checksum;

	match_assert(REAL_MATH_H, 2043, point);
	checksum = *(long const *)&point->x ^ *(long const *)&point->y ^ *(long const *)&point->z;

	return checksum;
}

inline real approximate_reciprocal(real x)
{
	long integer_estimate = 0x7f000000 - *(long *)&x;
	real estimate = *(real *)&integer_estimate;

	return *(long *)&x ? (2.0f - x * estimate) * estimate : 0.0f;
}

inline real approximate_reciprocal_square_root(real x)
{
	return approximate_reciprocal(approximate_square_root(x));
}

inline real approximate_square_root(real x)
{
	long result = (*(long *)&x >> 1) + 0x1fc00000;

	return *(real *)&result;
}

inline bool valid_real_rgb_color(real_rgb_color const *c)
{
	return valid_real(c->red) && valid_real(c->green) && valid_real(c->blue)
		&& c->red >= 0.0f && c->red <= 1.0f
		&& c->green >= 0.0f && c->green <= 1.0f
		&& c->blue >= 0.0f && c->blue <= 1.0f;
}

inline bool valid_real_argb_color(real_argb_color const *c)
{
	return valid_real(c->alpha) && c->alpha >= 0.0f && c->alpha <= 1.0f && valid_real_rgb_color(&c->rgb);
}

#endif // __REAL_MATH_H__
