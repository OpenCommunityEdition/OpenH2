#ifndef __REAL_POLYGON_H__
#define __REAL_POLYGON_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"
#include "memory/array.h"

/* ---------- types */

/* The clip functions return the number of points that are left. With snap_to_plane a polygon is not cut when only
	less than epsilon of it is on the other side of the plane. */

struct real_polygon2d : public array_template<real_point2d>
{
	real area() const;
	void distance(real_plane2d const &plane, real &minimum_distance, real &maximum_distance) const;
	long clip(real_plane2d const &plane, bool clip_above, real epsilon, bool snap_to_plane, real_polygon2d &result) const;
	long clip(real_plane2d const &plane, bool clip_above, real epsilon, bool snap_to_plane);
};

struct real_polygon3d : public array_template<real_point3d>
{
	real area(real_plane3d const &plane) const;
	void normal(real_vector3d &normal) const;
	void distance(real_plane3d const &plane, real &minimum_distance, real &maximum_distance) const;
	long clip(real_plane3d const &plane, bool clip_above, real epsilon, bool snap_to_plane, real_polygon3d &result) const;
	long clip(real_plane3d const &plane, bool clip_above, real epsilon, bool snap_to_plane);
};

#endif // __REAL_POLYGON_H__
