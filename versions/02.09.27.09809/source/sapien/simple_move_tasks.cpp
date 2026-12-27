/* ---------- headers */

#include "stdafx.h"
#include "sapien/simple_move_tasks.h"
#include "math/real_math.h"
#include "sapien/create_tool_cursor.h"
#include "sapien/create_tool_handler.h"
#include "sapien/game_view_interface.h"
#include "sapien/generic_scenario_object_move_tasks.h"

/* ---------- constants */

#define THIS_FILE "simple_move_tasks.cpp"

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

static real const k_marker_maximum_hit_fraction = 1.05f;
static real const k_marker_plane_handle_scale = 0.70710677f;

/* ---------- code */

simple_free_move_task::simple_free_move_task() :
	collision(new editor_collision_result)
{
}

void simple_free_move_task::set_position(real_point3d const &value)
{
	position = value;
}

void simple_free_move_task::get_position(real_point3d *value)
{
	*value = position;
}

void simple_free_move_task::get_collision_point(editor_collision_result *result)
{
	*result = *collision.get();
}

void simple_free_move_task::initialize(point2d const &screen_point)
{
	real_point2d screen_pos;

	global_game_view->world_position_to_screen_point(position, &screen_pos);
	screen_offset.i = screen_pos.x - screen_point.x;
	screen_offset.j = screen_pos.y - screen_point.y;
}

void simple_free_move_task::move_to(point2d const &screen_point)
{
	real_point3d world_pos;
	real_vector3d world_ray;
	point2d true_pt;

	true_pt = screen_point;
	true_pt.x = (short)(true_pt.x + screen_offset.i);
	true_pt.y = (short)(true_pt.y + screen_offset.j);
	global_game_view->inverse_transform_screen_point(true_pt, &world_pos, &world_ray);
	if (global_game_view->collide_vector(world_pos, world_ray, 0, NONE, collision.get()))
	{
		position = collision->point;
	}
}

void simple_free_move_on_plane_task::set_position(real_point3d const &value)
{
	position = value;
}

void simple_free_move_on_plane_task::set_plane(real_plane3d const &new_plane)
{
	plane = new_plane;
}

void simple_free_move_on_plane_task::get_position(real_point3d *value)
{
	*value = position;
}

void simple_free_move_on_plane_task::initialize(point2d const &screen_point)
{
	real_point2d screen_pos;

	global_game_view->world_position_to_screen_point(position, &screen_pos);
	screen_offset.i = screen_pos.x - screen_point.x;
	screen_offset.j = screen_pos.y - screen_point.y;
}

void simple_free_move_on_plane_task::move_to(point2d const &screen_point)
{
	real_point3d world_pos;
	real_vector3d world_ray;
	point2d true_pt;
	real t;

	true_pt = screen_point;
	true_pt.x = (short)(true_pt.x + screen_offset.i);
	true_pt.y = (short)(true_pt.y + screen_offset.j);
	global_game_view->inverse_transform_screen_point(true_pt, &world_pos, &world_ray);
	t = vector_intersect_plane3d(&world_pos, &world_ray, &plane);
	if (t >= 0.0f)
	{
		point_from_line3d(&world_pos, &world_ray, t, &position);
	}
}

void simple_axis_translate_task::set_axis(real_vector3d const &new_axis)
{
	axis = new_axis;
}

void simple_axis_translate_task::set_position(real_point3d const &value)
{
	position = value;
}

void simple_axis_translate_task::get_position(real_point3d *value)
{
	*value = position;
}

void simple_axis_translate_task::initialize(point2d const &screen_point)
{
	real_point3d world_pos;
	real_vector3d world_ray;

	global_game_view->inverse_transform_screen_point(screen_point, &world_pos, &world_ray);
	initial_offset = find_closest_point_to_ray_from_ray(&position, &axis, &world_pos, &world_ray);
	offset = 0.0f;
}

void simple_axis_translate_task::move_to(point2d const &screen_point)
{
	real_point3d world_pos;
	real_vector3d world_ray;

	global_game_view->inverse_transform_screen_point(screen_point, &world_pos, &world_ray);
	offset = find_closest_point_to_ray_from_ray(&position, &axis, &world_pos, &world_ray) - initial_offset;
	point_from_line3d(&position, &axis, offset, &position);
}

void simple_rotate_angle_task::set_angle(real_point3d const &new_center, real_vector3d const &axis, real value)
{
	center = new_center;
	plane3d_from_point_and_normal(&plane, &new_center, &axis);
	initial_angle = value;
	angle = value;
}

void simple_rotate_angle_task::get_angle(real_vector3d *axis, real *value)
{
	*axis = plane.n;
	*value = angle;
}

void simple_rotate_angle_task::initialize(point2d const &screen_point)
{
	real_point3d world_pos;
	real_vector3d world_ray;

	global_game_view->inverse_transform_screen_point(screen_point, &world_pos, &world_ray);
	calculate_planar_vector(world_pos, world_ray, &initial_vector);
}

void simple_rotate_angle_task::move_to(point2d const &screen_point)
{
	real_point3d world_pos;
	real_vector3d world_ray;
	real_vector3d new_dir;

	global_game_view->inverse_transform_screen_point(screen_point, &world_pos, &world_ray);
	calculate_planar_vector(world_pos, world_ray, &new_dir);
	if (normalize3d(&new_dir) != 0.0f)
	{
		real_vector3d axis;
		real angle_change = angle_between_vectors3d(&initial_vector, &new_dir);

		cross_product3d(&initial_vector, &new_dir, &axis);
		normalize3d(&axis);
		if (dot_product3d(&axis, &plane.n) < 0.0f)
		{
			angle_change = -angle_change;
		}
		angle = initial_angle + angle_change;
	}
}

void simple_rotate_angle_task::calculate_planar_vector(real_point3d const &point, real_vector3d const &direction, real_vector3d *vector)
{
	real_point3d projected_pos;

	point_from_line3d(&point, &direction, vector_intersect_plane3d(&point, &direction, &plane), &projected_pos);
	vector_from_points3d(&center, &projected_pos, vector);
}

static bool simple_marker_center_hit_test(real_point3d const &position, real_quaternion const &rotation, real_point3d const &point, real_vector3d const &vector, real size, bool exact_size, real_point3d *hit_position)
{
	if (!marker_config.center_position)
	{
		return false;
	}

	real radius = exact_size ? size : editor_get_world_size(position, marker_config.center_handle_size / marker_config.axis_length * size, marker_config.center_handle_size) * marker_config.hit_test_scale;
	real t = fast_vector_intersection_with_sphere(&point, &vector, &position, radius);

	if (PIN(t, 0.0f, k_marker_maximum_hit_fraction) == t)
	{
		point_from_line3d(&point, &vector, t, hit_position);
		return true;
	}

	return false;
}

static bool simple_marker_axis_hit_test(real_point3d const &position, real_quaternion const &rotation, real_point3d const &point, real_vector3d const &vector, real size, bool exact_size, long axis_index, real_point3d *hit_position)
{
	if (!marker_config.translation || marker_config.gravity)
	{
		return false;
	}

	real_point3d handle;
	real_vector3d direction;

	csmemset(&handle, 0, sizeof(handle));
	handle.n[axis_index] = editor_get_world_size(position, size, marker_config.axis_length);
	quaternion_transform_point(&rotation, &handle, &handle);
	vector_from_points3d(&point, &position, &direction);
	normalize3d(&direction);

	/* an axis that points at the camera cannot be moved along */
	if (sin(angle_between_vectors3d(&direction, (real_vector3d const *)&handle)) <= sin(_pi / 12.0f))
	{
		return false;
	}

	handle.x += position.x;
	handle.y += position.y;
	handle.z += position.z;

	real t = fast_vector_intersection_with_sphere(&point, &vector, &handle, editor_get_world_size(position, marker_config.axis_handle_size / marker_config.axis_length * size, marker_config.axis_handle_size) * marker_config.hit_test_scale);

	if (PIN(t, 0.0f, k_marker_maximum_hit_fraction) == t)
	{
		point_from_line3d(&point, &vector, t, hit_position);
		return true;
	}

	return false;
}

static bool simple_marker_plane_hit_test(real_point3d const &position, real_quaternion const &rotation, real_point3d const &point, real_vector3d const &vector, real size, bool exact_size, long axis_index, real_point3d *hit_position)
{
	if (!marker_config.rotation)
	{
		return false;
	}

	real_point3d handle = { 0.0f, 0.0f, 0.0f };
	real_point3d normal = { 0.0f, 0.0f, 0.0f };
	real_vector3d direction;

	handle.n[axis_index] = editor_get_world_size(position, size, marker_config.axis_length) * k_marker_plane_handle_scale;
	handle.n[(axis_index + 1) % 3] = editor_get_world_size(position, size, marker_config.axis_length) * k_marker_plane_handle_scale;
	normal.n[(axis_index + 2) % 3] = 1.0f;
	quaternion_transform_point(&rotation, &handle, &handle);
	quaternion_transform_point(&rotation, &normal, &normal);
	vector_from_points3d(&point, &position, &direction);
	normalize3d(&direction);

	/* a plane that is seen from the side cannot be turned in */
	if (fabs(cos(angle_between_vectors3d(&direction, (real_vector3d const *)&normal))) <= cos(_pi * 5.0f / 12.0f))
	{
		return false;
	}

	handle.x += position.x;
	handle.y += position.y;
	handle.z += position.z;

	real t = fast_vector_intersection_with_sphere(&point, &vector, &handle, editor_get_world_size(position, marker_config.plane_hit_test_size / marker_config.axis_length * size, marker_config.plane_hit_test_size) * marker_config.hit_test_scale);

	if (PIN(t, 0.0f, k_marker_maximum_hit_fraction) == t)
	{
		point_from_line3d(&point, &vector, t, hit_position);
		return true;
	}

	return false;
}

static bool simple_marker_yaw_hit_test(real_point3d const &position, real_quaternion const &rotation, real_point3d const &point, real_vector3d const &vector, real size, bool exact_size, long axis_index, real_point3d *hit_position)
{
	if (!marker_config.rotation)
	{
		return false;
	}

	real_point3d handle = { 0.0f, 0.0f, 0.0f };
	real_point3d normal = { 0.0f, 0.0f, 0.0f };
	real_vector3d direction;

	handle.n[axis_index] = editor_get_world_size(position, size, marker_config.axis_length) * k_marker_plane_handle_scale;
	handle.n[(axis_index + 1) % 3] = editor_get_world_size(position, size, marker_config.axis_length) * k_marker_plane_handle_scale;
	normal.n[(axis_index + 2) % 3] = 1.0f;
	vector_from_points3d(&point, &position, &direction);
	normalize3d(&direction);

	/* a plane that is seen from the side cannot be turned in */
	if (fabs(cos(angle_between_vectors3d(&direction, (real_vector3d const *)&normal))) <= cos(_pi * 5.0f / 12.0f))
	{
		return false;
	}

	real_matrix4x3 matrix;

	matrix4x3_rotation_from_quaternion(&matrix, &rotation);
	matrix4x3_rotation_from_angles(&matrix, signed_angle_between_vectors2d(global_left2d, (real_vector2d const *)&matrix.left), 0.0f, 0.0f);
	matrix4x3_transform_point(&matrix, &handle, &handle);
	handle.x += position.x;
	handle.y += position.y;
	handle.z += position.z;

	real t = fast_vector_intersection_with_sphere(&point, &vector, &handle, editor_get_world_size(position, marker_config.plane_hit_test_size / marker_config.axis_length * size, marker_config.plane_hit_test_size) * marker_config.hit_test_scale);

	if (PIN(t, 0.0f, k_marker_maximum_hit_fraction) == t)
	{
		point_from_line3d(&point, &vector, t, hit_position);
		return true;
	}

	return false;
}

bool simple_marker_hit_test(real_point3d const &position, real_quaternion const &rotation, real_point3d const &point, real_vector3d const &vector, real size, long handle_index, bool exact_size, real_point3d *hit_position)
{
	bool result = false;

	switch (handle_index)
	{
	case _simple_marker_center:
		result = simple_marker_center_hit_test(position, rotation, point, vector, size, exact_size, hit_position);
		break;
	case _simple_marker_axis_x:
	case _simple_marker_axis_y:
	case _simple_marker_axis_z:
		result = simple_marker_axis_hit_test(position, rotation, point, vector, size, exact_size, handle_index - _simple_marker_axis_x, hit_position);
		break;
	case _simple_marker_plane_xy:
	case _simple_marker_plane_yz:
	case _simple_marker_plane_zx:
		result = simple_marker_plane_hit_test(position, rotation, point, vector, size, exact_size, handle_index - _simple_marker_plane_xy, hit_position);
		break;
	case _simple_marker_yaw:
		result = simple_marker_yaw_hit_test(position, rotation, point, vector, size, exact_size, 0, hit_position);
		break;
	}

	return result;
}

long simple_marker_hit_test_handles(real_point3d const &position, real_quaternion const &rotation, real_point3d const &point, real_vector3d const &vector, real size, unsigned long handle_flags, bool exact_size, real_point3d *in_out_hit_point, real *in_out_min_distsq)
{
	real_point3d hit_pt = *in_out_hit_point;
	real closest_distance_squared = *in_out_min_distsq;
	long closest_handle_index = NONE;

	for (long handle_index = 0; handle_index < NUMBER_OF_SIMPLE_MARKER_HANDLES; handle_index++)
	{
		if (TEST_BIT(handle_flags, handle_index) &&
			simple_marker_hit_test(position, rotation, point, vector, size, handle_index, exact_size, &hit_pt))
		{
			if (handle_index != NONE)
			{
				real distance_squared = distance_squared3d(&point, &hit_pt);

				if (distance_squared < closest_distance_squared)
				{
					closest_distance_squared = distance_squared;
					closest_handle_index = handle_index;
				}
			}
		}
	}

	if (closest_handle_index != NONE)
	{
		*in_out_hit_point = hit_pt;
		*in_out_min_distsq = closest_distance_squared;
	}

	return closest_handle_index;
}
