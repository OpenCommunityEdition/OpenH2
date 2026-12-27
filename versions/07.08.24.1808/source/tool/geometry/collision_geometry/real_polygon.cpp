/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "tool/geometry/collision_geometry/real_polygon.h"

/* ---------- constants */

#define THIS_FILE ".\\geometry\\collision_geometry\\real_polygon.cpp"

/* ---------- code */

real real_polygon2d::area() const
{
	return polygon2d_area(count, get_elements());
}

real real_polygon3d::area(real_plane3d const &plane) const
{
	return polygon3d_area(count, get_elements(), &plane.n);
}

void real_polygon2d::distance(real_plane2d const &plane, real &minimum_distance, real &maximum_distance) const
{
	plane2d_distance_to_polygon(&plane, count, get_elements(), &minimum_distance, &maximum_distance);
}

void real_polygon3d::distance(real_plane3d const &plane, real &minimum_distance, real &maximum_distance) const
{
	plane3d_distance_to_polygon(&plane, count, get_elements(), &minimum_distance, &maximum_distance);
}

/* of the first three points */
void real_polygon3d::normal(real_vector3d &normal) const
{
	real_point3d const *points;
	real_vector3d b_minus_a;
	real_vector3d c_minus_a;

	match_assert(THIS_FILE, 80, this->count>=3);

	points = get_elements();
	vector_from_points3d(&points[0], &points[1], &b_minus_a);
	vector_from_points3d(&points[0], &points[2], &c_minus_a);
	cross_product3d(&b_minus_a, &c_minus_a, &normal);
	normalize3d(&normal);
}

long real_polygon2d::clip(real_plane2d const &plane, bool clip_above, real epsilon, bool snap_to_plane, real_polygon2d &result) const
{
	if (snap_to_plane && epsilon != 0.0f)
	{
		real min_d;
		real max_d;
		bool above;
		bool below;

		distance(plane, min_d, max_d);
		above = max_d > epsilon;
		below = -epsilon > min_d;

		if ((clip_above && above) || (!clip_above && below) || (!above && !below))
		{
			clip(plane, clip_above, 0.0f, false, result);
		}
		else
		{
			result.clear();
		}
	}
	else
	{
		result.resize(2 * count);
		result.resize(plane2d_clip_polygon(&plane, clip_above, epsilon, count, get_elements(), result.count, result.get_elements()));
	}

	return result.count;
}

long real_polygon2d::clip(real_plane2d const &plane, bool clip_above, real epsilon, bool snap_to_plane)
{
	real_polygon2d result;

	clip(plane, clip_above, epsilon, snap_to_plane, result);
	swap(this, &result);

	return count;
}

long real_polygon3d::clip(real_plane3d const &plane, bool clip_above, real epsilon, bool snap_to_plane, real_polygon3d &result) const
{
	if (snap_to_plane && epsilon != 0.0f)
	{
		real min_d;
		real max_d;
		bool above;
		bool below;

		distance(plane, min_d, max_d);
		above = max_d > epsilon;
		below = -epsilon > min_d;

		if ((clip_above && above) || (!clip_above && below) || (!above && !below))
		{
			clip(plane, clip_above, 0.0f, false, result);
		}
		else
		{
			result.clear();
		}
	}
	else
	{
		result.resize(2 * count);
		result.resize(plane3d_clip_polygon(&plane, clip_above, epsilon, count, get_elements(), result.count, result.get_elements()));
	}

	return result.count;
}

long real_polygon3d::clip(real_plane3d const &plane, bool clip_above, real epsilon, bool snap_to_plane)
{
	real_polygon3d result;

	clip(plane, clip_above, epsilon, snap_to_plane, result);
	swap(this, &result);

	return count;
}

real_polygon3d &real_polygon2d::project(real_plane3d const *plane, long projection_axis, bool projection_sign, real_polygon3d &result) const
{
	result.resize(count);
	project_polygon2d(count, get_elements(), plane, projection_axis, projection_sign, result.get_elements());

	return result;
}

real_polygon2d &real_polygon3d::project(long projection_axis, bool projection_sign, real_polygon2d &result) const
{
	result.resize(count);
	project_polygon3d(count, get_elements(), projection_axis, projection_sign, result.get_elements());

	return result;
}

real_polygon2d &real_polygon2d::set_from_projection(real_polygon3d const &polygon, long projection_axis, bool projection_sign)
{
	resize(polygon.count);
	project_polygon3d(polygon.count, polygon.get_elements(), projection_axis, projection_sign, get_elements());

	return *this;
}

real_polygon3d &real_polygon3d::set_from_projection(real_polygon2d const &polygon, real_plane3d const *plane, long projection_axis, bool projection_sign)
{
	resize(polygon.count);
	project_polygon2d(polygon.count, polygon.get_elements(), plane, projection_axis, projection_sign, get_elements());

	return *this;
}
