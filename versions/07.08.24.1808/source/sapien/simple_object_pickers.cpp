/* ---------- headers */

#include "stdafx.h"
#include "sapien/simple_move_tasks.h"
#include "math/real_math.h"
#include "sapien/create_tool_cursor.h"
#include "sapien/create_tool_handler.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\simple_object_pickers.cpp"

/* the handles of a marker: its center, the ends of its axes, the planes in which it turns, and the plane of the yaw alone */
enum
{
	_simple_marker_center = 0,
	_simple_marker_axis_x,
	_simple_marker_axis_y,
	_simple_marker_axis_z,
	_simple_marker_plane_xy,
	_simple_marker_plane_yz,
	_simple_marker_plane_zx,
	_simple_marker_yaw,
	NUMBER_OF_SIMPLE_MARKER_HANDLES
};

/* ---------- prototypes */

static bool simple_marker_center_hit_test(real_point3d const &position, real_quaternion const &rotation, real_point3d const &origin, real_vector3d const &vector, real size, bool exact_size, real_point3d *hit_point);
static bool simple_marker_axis_hit_test(real_point3d const &position, real_quaternion const &rotation, real_point3d const &origin, real_vector3d const &vector, real size, bool exact_size, long axis_index, real_point3d *hit_point);
static bool simple_marker_plane_hit_test(real_point3d const &position, real_quaternion const &rotation, real_point3d const &origin, real_vector3d const &vector, real size, bool exact_size, long plane_index, real_point3d *hit_point);
static bool simple_marker_yaw_hit_test(real_point3d const &position, real_quaternion const &rotation, real_point3d const &origin, real_vector3d const &vector, real size, bool exact_size, long plane_index, real_point3d *hit_point);

/* ---------- inline code */

static inline real fast_abs(real x)
{
	*(unsigned long *)&x &= 0x7fffffff;

	return x;
}

/* ---------- code */

bool simple_marker_hit_test(real_point3d const &position, real_quaternion const &rotation, real_point3d const &origin, real_vector3d const &vector, real size, long handle_index, bool exact_size, real_point3d *hit_point)
{
	bool result = false;

	switch (handle_index)
	{
	case _simple_marker_center:
		result = simple_marker_center_hit_test(position, rotation, origin, vector, size, exact_size, hit_point);
		break;
	case _simple_marker_axis_x:
	case _simple_marker_axis_y:
	case _simple_marker_axis_z:
		result = simple_marker_axis_hit_test(position, rotation, origin, vector, size, exact_size, handle_index - _simple_marker_axis_x, hit_point);
		break;
	case _simple_marker_plane_xy:
	case _simple_marker_plane_yz:
	case _simple_marker_plane_zx:
		result = simple_marker_plane_hit_test(position, rotation, origin, vector, size, exact_size, handle_index - _simple_marker_plane_xy, hit_point);
		break;
	case _simple_marker_yaw:
		result = simple_marker_yaw_hit_test(position, rotation, origin, vector, size, exact_size, handle_index - _simple_marker_yaw, hit_point);
		break;
	}

	return result;
}

long simple_marker_hit_test_handles(real_point3d const &position, real_quaternion const &rotation, real_point3d const &origin, real_vector3d const &vector, real size, unsigned long handle_flags, bool exact_size, real_point3d *in_out_hit_point, real *in_out_min_distsq)
{
	match_line_base(102);
	match_assert(THIS_FILE, __LINE__Var + 1, in_out_hit_point);
	match_assert(THIS_FILE, __LINE__Var + 2, in_out_min_distsq);

	long closest_handle_index = NONE;
	real_point3d hit_pt = *in_out_hit_point;
	real min_distsq = *in_out_min_distsq;

	for (long handle_index = 0; handle_index < NUMBER_OF_SIMPLE_MARKER_HANDLES; ++handle_index)
	{
		if (TEST_FLAG(handle_flags, handle_index) &&
			simple_marker_hit_test(position, rotation, origin, vector, size, handle_index, exact_size, &hit_pt) &&
			handle_index != NONE)
		{
			real_vector3d marker_vec;

			vector_from_points3d(&origin, &hit_pt, &marker_vec);

			real distsq = magnitude_squared3d(&marker_vec);

			if (distsq < min_distsq)
			{
				closest_handle_index = handle_index;
				min_distsq = distsq;
			}
		}
	}

	if (closest_handle_index != NONE)
	{
		*in_out_hit_point = hit_pt;
		*in_out_min_distsq = min_distsq;
	}

	return closest_handle_index;
}

static bool simple_marker_center_hit_test(real_point3d const &position, real_quaternion const &rotation, real_point3d const &origin, real_vector3d const &vector, real size, bool exact_size, real_point3d *hit_point)
{
	bool result = false;

	if (marker_config.center_position)
	{
		real t = fast_vector_intersection_with_sphere(&origin, &vector, &position, exact_size ? size : editor_get_world_size(position, marker_config.center_handle_size / marker_config.axis_length * size, marker_config.center_handle_size) * marker_config.hit_test_scale);

		result = IN_RANGE(t, 0.0f, 1.05f);

		if (result)
		{
			point_from_line3d(&origin, &vector, t, hit_point);
		}
	}

	return result;
}

static bool simple_marker_axis_hit_test(real_point3d const &position, real_quaternion const &rotation, real_point3d const &origin, real_vector3d const &vector, real size, bool exact_size, long axis_index, real_point3d *hit_point)
{
	match_line_base(182);
	match_assert(THIS_FILE, __LINE__Var + 1, hit_point);
	match_assert(THIS_FILE, __LINE__Var + 2, IN_RANGE(axis_index, _x, _z));

	bool result = false;

	if (marker_config.translation && !marker_config.gravity)
	{
		real_vector3d axis;
		real_vector3d eye_vector;

		csmemset(&axis, 0, sizeof(axis));
		axis.n[axis_index] = editor_get_world_size(position, size, marker_config.axis_length);
		quaternion_transform_point(&rotation, (real_point3d const *)&axis, (real_point3d *)&axis);
		vector_from_points3d(&origin, &position, &eye_vector);
		normalize3d(&eye_vector);

		/* an axis that points at the camera cannot be moved along */
		if (sine(angle_between_vectors3d(&eye_vector, &axis)) > sine(_pi / 12.0f))
		{
			point_from_line3d(&position, &axis, 1.0f, (real_point3d *)&axis);

			real t = fast_vector_intersection_with_sphere(&origin, &vector, (real_point3d const *)&axis, editor_get_world_size(position, size * marker_config.axis_handle_size / marker_config.axis_length, marker_config.axis_handle_size) * marker_config.hit_test_scale);

			result = IN_RANGE(t, 0.0f, 1.05f);

			if (result)
			{
				point_from_line3d(&origin, &vector, t, hit_point);
			}
		}
	}

	return result;
}

static bool simple_marker_plane_hit_test(real_point3d const &position, real_quaternion const &rotation, real_point3d const &origin, real_vector3d const &vector, real size, bool exact_size, long plane_index, real_point3d *hit_point)
{
	match_line_base(228);
	match_assert(THIS_FILE, __LINE__Var + 1, IN_RANGE(plane_index, _x, _z));

	bool result = false;

	if (marker_config.rotation)
	{
		long axis0 = plane_index;
		long axis1 = (axis0 + 1) % 3;
		long axis2 = (axis0 + 2) % 3;
		real_point3d point = { 0.0f, 0.0f, 0.0f };
		real_vector3d plane_normal = { 0.0f };
		real_vector3d eye_vector;

		point.n[axis0] = editor_get_world_size(position, size, marker_config.axis_length) / 1.4142135f;
		point.n[axis1] = editor_get_world_size(position, size, marker_config.axis_length) / 1.4142135f;
		plane_normal.n[axis2] = 1.0f;
		quaternion_transform_point(&rotation, &point, &point);
		quaternion_transform_point(&rotation, (real_point3d const *)&plane_normal, (real_point3d *)&plane_normal);
		vector_from_points3d(&origin, &position, &eye_vector);
		normalize3d(&eye_vector);

		/* a plane that is seen from the side cannot be turned in */
		if (fast_abs(cosine(angle_between_vectors3d(&eye_vector, &plane_normal))) > cosine(_pi / 12.0f * 5.0f))
		{
			point_from_line3d(&position, (real_vector3d const *)&point, 1.0f, &point);

			real t = fast_vector_intersection_with_sphere(&origin, &vector, &point, editor_get_world_size(position, size * marker_config.plane_hit_test_size / marker_config.axis_length, marker_config.plane_hit_test_size) * marker_config.hit_test_scale);

			result = IN_RANGE(t, 0.0f, 1.05f);

			if (result)
			{
				point_from_line3d(&origin, &vector, t, hit_point);
			}
		}
	}

	return result;
}

static bool simple_marker_yaw_hit_test(real_point3d const &position, real_quaternion const &rotation, real_point3d const &origin, real_vector3d const &vector, real size, bool exact_size, long plane_index, real_point3d *hit_point)
{
	match_line_base(282);
	match_assert(THIS_FILE, __LINE__Var + 1, IN_RANGE(plane_index, _x, _z));

	bool result = false;

	match_assert(THIS_FILE, __LINE__Var + 4, plane_index==_x);

	if (marker_config.rotation)
	{
		long axis0 = plane_index;
		long axis1 = (axis0 + 1) % 3;
		long axis2 = (axis0 + 2) % 3;
		real_point3d point = { 0.0f, 0.0f, 0.0f };
		real_vector3d plane_normal = { 0.0f };
		real_vector3d eye_vector;

		point.n[axis0] = editor_get_world_size(position, size, marker_config.axis_length) / 1.4142135f;
		point.n[axis1] = editor_get_world_size(position, size, marker_config.axis_length) / 1.4142135f;
		plane_normal.n[axis2] = 1.0f;
		vector_from_points3d(&origin, &position, &eye_vector);
		normalize3d(&eye_vector);

		/* a plane that is seen from the side cannot be turned in */
		if (fast_abs(cosine(angle_between_vectors3d(&eye_vector, &plane_normal))) > cosine(_pi / 12.0f * 5.0f))
		{
			real_matrix4x3 matrix;

			matrix4x3_rotation_from_quaternion(&matrix, &rotation);
			matrix4x3_rotation_from_angles(&matrix, signed_angle_between_vectors2d(global_left2d, (real_vector2d const *)&matrix.left), 0.0f, 0.0f);
			matrix4x3_transform_point(&matrix, &point, &point);
			point_from_line3d(&position, (real_vector3d const *)&point, 1.0f, &point);

			real t = fast_vector_intersection_with_sphere(&origin, &vector, &point, editor_get_world_size(position, size * marker_config.plane_hit_test_size / marker_config.axis_length, marker_config.plane_hit_test_size) * marker_config.hit_test_scale);

			result = IN_RANGE(t, 0.0f, 1.05f);

			if (result)
			{
				point_from_line3d(&origin, &vector, t, hit_point);
			}
		}
	}

	return result;
}
