/* ---------- headers */

#include "cseries/cseries.h"
#include "math/geometry.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\math\\geometry.cpp"

__declspec(noinline) real distance_squared3d(real_point3d const *a, real_point3d const *b);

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
