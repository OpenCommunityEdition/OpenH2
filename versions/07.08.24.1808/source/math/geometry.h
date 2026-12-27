#ifndef __GEOMETRY_H__
#define __GEOMETRY_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"

/* ---------- constants */

static long const k_vertices_per_quadrilateral_count = 4;
static long const k_triangles_per_quadrilateral_count = 2;

/* ---------- prototypes */

void geometry_compute_points_minimum_bounding_sphere(real_point3d *points, long point_count, real_point3d *sphere_center, real *sphere_radius);
void geometry_compute_points_bounding_box_sphere(real_point3d *input_points, long input_point_count, real_point3d *sphere_center, real *sphere_radius);
long geometry_get_approximate_exterior_points(real_point3d *input_points, long input_point_count, real percentage_close, real_point3d *output_points, long max_output_point_count);

#endif // __GEOMETRY_H__
