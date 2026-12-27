/* ---------- headers */

#include "cseries/cseries.h"
#include "math/geometry.h"

/* ---------- constants */

#define THIS_FILE "..\\math\\geometry.cpp"

/* ---------- templates */

/* like _assert_return, for any type; the name is ours */
template<typename t_type>
inline t_type check_value(t_type value, char const *string, char const *file, long line)
{
	if (!value)
	{
		display_assert(string, file, line, true);
		halt(true);
	}

	return value;
}

/* ---------- public code */

void geometry_compute_points_minimum_bounding_sphere(real_point3d *points, long point_count, real_point3d *sphere_center, real *sphere_radius)
{
	real_point3d farthest_center;
	long farthest_points[2] = { 0, 0 };
	real farthest_points_radius = 0.0f;
	real farthest_points_distance_squared = 0.0f;

	match_assert(THIS_FILE, 25, points && sphere_center && sphere_radius);

	if (point_count > 1)
	{
		for (long j = 0; j < point_count; j++)
		{
			for (long i = j + 1; i < point_count; i++)
			{
				real radius_sqr = distance_squared3d(&points[i], &points[j]);
				if (radius_sqr > farthest_points_distance_squared)
				{
					farthest_points_distance_squared = radius_sqr;
					farthest_points[0] = i;
					farthest_points[1] = j;
				}
			}
		}

		farthest_center.x = (points[farthest_points[0]].x + points[farthest_points[1]].x) * 0.5f;
		farthest_center.y = (points[farthest_points[0]].y + points[farthest_points[1]].y) * 0.5f;
		farthest_center.z = (points[farthest_points[0]].z + points[farthest_points[1]].z) * 0.5f;
		farthest_points_radius = sqrt(farthest_points_distance_squared) / 2.0f;
		*sphere_center = farthest_center;

		{
			real new_radius = 0.0f;

			for (long i = 0; i < point_count; i++)
			{
				real dist = distance3d(&points[i], sphere_center);
				if (dist > farthest_points_radius && new_radius < dist)
				{
					new_radius = dist;
				}
			}

			if (new_radius > 0.0f)
			{
				*sphere_radius = new_radius;
			}
			else
			{
				*sphere_radius = farthest_points_radius;
			}
		}
	}
	else
	{
		*sphere_radius = 0.0f;
		if (point_count == 0)
		{
			*sphere_center = *global_origin3d;
		}
		else
		{
			match_assert(THIS_FILE, 97, point_count==1);
			*sphere_center = points[0];
		}
	}
}

void geometry_compute_points_bounding_box_sphere(real_point3d *input_points, long input_point_count, real_point3d *sphere_center, real *sphere_radius)
{
	match_assert(THIS_FILE, 111, input_points && sphere_center && sphere_radius);
	match_assert(THIS_FILE, 112, input_point_count>0);

	real_point3d box_min;
	real_point3d box_max;
	box_min = box_max = input_points[0];

	for (long index = 1; index < input_point_count; index++)
	{
		box_max.x = MAX(box_max.x, input_points[index].x);
		box_max.y = MAX(box_max.y, input_points[index].y);
		box_max.z = MAX(box_max.z, input_points[index].z);
		box_min.x = MIN(box_min.x, input_points[index].x);
		box_min.y = MIN(box_min.y, input_points[index].y);
		box_min.z = MIN(box_min.z, input_points[index].z);
	}

	sphere_center->x = (box_min.x + box_max.x) * 0.5f;
	sphere_center->y = (box_min.y + box_max.y) * 0.5f;
	sphere_center->z = (box_min.z + box_max.z) * 0.5f;

	*sphere_radius = distance3d(sphere_center, &box_max);

	{
		real farthest_distance = 0.0f;
		real new_radius = 0.0f;
		long farthest_point = 0;

		for (long index = 0; index < input_point_count; index++)
		{
			real dist = distance3d(&input_points[index], sphere_center);

			if (dist > *sphere_radius && farthest_distance < dist)
			{
				farthest_distance = dist;
			}

			if (dist > new_radius)
			{
				new_radius = dist;
				farthest_point = index;
			}
		}

		if (farthest_distance != 0.0f)
		{
			*sphere_radius = farthest_distance;
		}
		else
		{
			*sphere_radius = new_radius;
		}
	}
}

long geometry_get_approximate_exterior_points(real_point3d *input_points, long input_point_count, real percentage_close, real_point3d *output_points, long max_output_point_count)
{
	unsigned long output_point_count = 0;

	match_assert(THIS_FILE, 171, max_output_point_count>=input_point_count);

	if (input_point_count > 2)
	{
		real_point3d bounding_box_sphere_approximation_center;
		real bounding_box_sphere_approximation_radius_squared;

		geometry_compute_points_bounding_box_sphere(input_points, input_point_count, &bounding_box_sphere_approximation_center, &bounding_box_sphere_approximation_radius_squared);
		bounding_box_sphere_approximation_radius_squared *= bounding_box_sphere_approximation_radius_squared;

		for (long index = 0; index < input_point_count; index++)
		{
			if (distance_squared3d(&bounding_box_sphere_approximation_center, &input_points[index]) > bounding_box_sphere_approximation_radius_squared * percentage_close)
			{
				if (check_value(output_point_count < max_output_point_count, "output_point_count < max_output_point_count", THIS_FILE, 188))
				{
					output_points[output_point_count] = input_points[index];
					output_point_count++;
				}
			}
		}
	}
	else
	{
		if (input_point_count > 1)
		{
			output_points[1] = input_points[1];
			output_point_count = 2;
		}

		if (input_point_count > 0)
		{
			/* An original bug: two points come back as one. */
			output_points[0] = input_points[0];
			output_point_count = 1;
		}
	}

	return output_point_count;
}
