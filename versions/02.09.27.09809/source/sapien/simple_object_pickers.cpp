/* ---------- headers */

#include "stdafx.h"

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "sapien/create_tool_cursor.h"
#include "sapien/create_tool_handler.h"
#include "sapien/generic_scenario_object_pickers.h"
#include "sapien/simple_marker_renderer.h"

/* ---------- constants */

#define MAXIMUM_PICK_DISTANCE 1.05f
#define HANDLE_FACES_VIEWER_ANGLE (15.0f * _pi / 180.0f)
#define PLANE_FACES_VIEWER_ANGLE (75.0f * _pi / 180.0f)

/* ---------- prototypes */

inline real fast_abs(real x);
bool free_move_hit_test(real_point3d const &position, real_quaternion const &orientation, real_point3d const &origin, real_vector3d const &direction, real radius, bool ignore_marker_options, real_point3d *hit_point);
bool translate_hit_test(real_point3d const &position, real_quaternion const &orientation, real_point3d const &origin, real_vector3d const &direction, real radius, bool ignore_marker_options, long axis_index, real_point3d *hit_point);
bool rotate_hit_test(real_point3d const &position, real_quaternion const &orientation, real_point3d const &origin, real_vector3d const &direction, real radius, bool ignore_marker_options, long plane_index, real_point3d *hit_point);
bool rotate_world_hit_test(real_point3d const &position, real_quaternion const &orientation, real_point3d const &origin, real_vector3d const &direction, real radius, bool ignore_marker_options, long plane_index, real_point3d *hit_point);

/* ---------- code */

bool free_move_hit_test(real_point3d const &position, real_quaternion const &orientation, real_point3d const &origin, real_vector3d const &direction, real radius, bool ignore_marker_options, real_point3d *hit_point)
{
	bool hit = false;

	if (marker_config.center_position)
	{
		real size;
		real distance;

		if (ignore_marker_options)
		{
			size = radius;
		}
		else
		{
			size = editor_get_world_size(position, (marker_config.center_handle_size / marker_config.axis_length) * radius, marker_config.center_handle_size) * marker_config.hit_test_scale;
		}

		distance = fast_vector_intersection_with_sphere(&origin, &direction, &position, size);
		hit = PIN(distance, 0.0f, MAXIMUM_PICK_DISTANCE) == distance;
		if (hit)
		{
			point_from_line3d(&origin, &direction, distance, hit_point);
		}
	}

	return hit;
}

bool translate_hit_test(real_point3d const &position, real_quaternion const &orientation, real_point3d const &origin, real_vector3d const &direction, real radius, bool ignore_marker_options, long axis_index, real_point3d *hit_point)
{
	bool hit = false;

	if (marker_config.translation && !marker_config.gravity)
	{
		real_point3d axis;
		real_vector3d eye_vector;

		csmemset(&axis, 0, sizeof(axis));
		axis.n[axis_index] = editor_get_world_size(position, radius, marker_config.axis_length);
		quaternion_transform_point(&orientation, &axis, &axis);

		vector_from_points3d(&origin, &position, &eye_vector);
		normalize3d(&eye_vector);
		if (sin(angle_between_vectors3d(&eye_vector, (real_vector3d const *)&axis)) > sin(HANDLE_FACES_VIEWER_ANGLE))
		{
			real distance;

			add_vectors3d((real_vector3d const *)&axis, (real_vector3d const *)&position, (real_vector3d *)&axis);
			distance = fast_vector_intersection_with_sphere(&origin, &direction, &axis, editor_get_world_size(position, (marker_config.axis_handle_size / marker_config.axis_length) * radius, marker_config.axis_handle_size) * marker_config.hit_test_scale);
			hit = PIN(distance, 0.0f, MAXIMUM_PICK_DISTANCE) == distance;
			if (hit)
			{
				point_from_line3d(&origin, &direction, distance, hit_point);
			}
		}
	}

	return hit;
}

bool rotate_hit_test(real_point3d const &position, real_quaternion const &orientation, real_point3d const &origin, real_vector3d const &direction, real radius, bool ignore_marker_options, long plane_index, real_point3d *hit_point)
{
	bool hit = false;

	if (marker_config.rotation)
	{
		real_point3d point = { 0.0f, 0.0f, 0.0f };
		real_point3d plane_normal = { 0.0f };
		real_vector3d eye_vector;

		point.n[plane_index] = editor_get_world_size(position, radius, marker_config.axis_length) * 0.70710677f;
		point.n[(plane_index + 1) % 3] = editor_get_world_size(position, radius, marker_config.axis_length) * 0.70710677f;
		plane_normal.n[(plane_index + 2) % 3] = 1.0f;
		quaternion_transform_point(&orientation, &point, &point);
		quaternion_transform_point(&orientation, &plane_normal, &plane_normal);

		vector_from_points3d(&origin, &position, &eye_vector);
		normalize3d(&eye_vector);
		if (fast_abs(cos(angle_between_vectors3d(&eye_vector, (real_vector3d const *)&plane_normal))) > cos(PLANE_FACES_VIEWER_ANGLE))
		{
			real distance;

			add_vectors3d((real_vector3d const *)&point, (real_vector3d const *)&position, (real_vector3d *)&point);
			distance = fast_vector_intersection_with_sphere(&origin, &direction, &point, editor_get_world_size(position, (marker_config.plane_hit_test_size / marker_config.axis_length) * radius, marker_config.plane_hit_test_size) * marker_config.hit_test_scale);
			hit = PIN(distance, 0.0f, MAXIMUM_PICK_DISTANCE) == distance;
			if (hit)
			{
				point_from_line3d(&origin, &direction, distance, hit_point);
			}
		}
	}

	return hit;
}

bool rotate_world_hit_test(real_point3d const &position, real_quaternion const &orientation, real_point3d const &origin, real_vector3d const &direction, real radius, bool ignore_marker_options, long plane_index, real_point3d *hit_point)
{
	bool hit = false;

	if (marker_config.rotation)
	{
		real_point3d point = { 0.0f, 0.0f, 0.0f };
		real_point3d plane_normal = { 0.0f };
		real_vector3d eye_vector;

		point.n[plane_index] = editor_get_world_size(position, radius, marker_config.axis_length) * 0.70710677f;
		point.n[(plane_index + 1) % 3] = editor_get_world_size(position, radius, marker_config.axis_length) * 0.70710677f;
		plane_normal.n[(plane_index + 2) % 3] = 1.0f;

		vector_from_points3d(&origin, &position, &eye_vector);
		normalize3d(&eye_vector);
		if (fast_abs(cos(angle_between_vectors3d(&eye_vector, (real_vector3d const *)&plane_normal))) > cos(PLANE_FACES_VIEWER_ANGLE))
		{
			real_matrix4x3 matrix;
			real distance;

			/* only the heading of the object turns the handle */
			matrix4x3_rotation_from_quaternion(&matrix, &orientation);
			matrix4x3_rotation_from_angles(&matrix, signed_angle_between_vectors2d(global_left2d, (real_vector2d const *)&matrix.left), 0.0f, 0.0f);
			matrix4x3_transform_point(&matrix, &point, &point);

			add_vectors3d((real_vector3d const *)&point, (real_vector3d const *)&position, (real_vector3d *)&point);
			distance = fast_vector_intersection_with_sphere(&origin, &direction, &point, editor_get_world_size(position, (marker_config.plane_hit_test_size / marker_config.axis_length) * radius, marker_config.plane_hit_test_size) * marker_config.hit_test_scale);
			hit = PIN(distance, 0.0f, MAXIMUM_PICK_DISTANCE) == distance;
			if (hit)
			{
				point_from_line3d(&origin, &direction, distance, hit_point);
			}
		}
	}

	return hit;
}

inline real fast_abs(real x)
{
	*(unsigned long *)&x &= 0x7fffffff;

	return x;
}

bool simple_marker_hit_test(real_point3d const &position, real_quaternion const &orientation, real_point3d const &origin, real_vector3d const &direction, real radius, long type, bool ignore_marker_options, real_point3d *hit_point)
{
	bool hit = false;

	switch (type)
	{
		case _generic_object_picker_free_move:
			hit = free_move_hit_test(position, orientation, origin, direction, radius, ignore_marker_options, hit_point);
			break;
		case _generic_object_picker_translate_x:
		case _generic_object_picker_translate_y:
		case _generic_object_picker_translate_z:
			hit = translate_hit_test(position, orientation, origin, direction, radius, ignore_marker_options, type - _generic_object_picker_translate_x, hit_point);
			break;
		case _generic_object_picker_rotate_x:
		case _generic_object_picker_rotate_y:
		case _generic_object_picker_rotate_z:
			hit = rotate_hit_test(position, orientation, origin, direction, radius, ignore_marker_options, type - _generic_object_picker_rotate_x, hit_point);
			break;
		case _generic_object_picker_rotate_world_z:
			hit = rotate_world_hit_test(position, orientation, origin, direction, radius, ignore_marker_options, 0, hit_point);
			break;
	}

	return hit;
}
