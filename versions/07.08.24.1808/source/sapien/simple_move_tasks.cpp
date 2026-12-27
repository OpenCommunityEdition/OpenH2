/* ---------- headers */

#include "stdafx.h"
#include "sapien/simple_move_tasks.h"
#include "math/real_math.h"
#include "sapien/create_tool_cursor.h"
#include "sapien/create_tool_handler.h"
#include "sapien/game_view_interface.h"
#include "sapien/generic_scenario_object_move_tasks.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\simple_move_tasks.cpp"

/* ---------- code */

simple_free_move_task::simple_free_move_task() :
	collision(new s_editor_collision_result)
{
}

void simple_free_move_task::set_position(real_point3d const &value)
{
	position = value;
}

void simple_free_move_task::get_position(real_point3d *value)
{
	match_line_base(25);
	match_assert(THIS_FILE, __LINE__Var + 1, value);

	*value = position;
}

void simple_free_move_task::get_collision_point(s_editor_collision_result *result)
{
	match_line_base(31);
	match_assert(THIS_FILE, __LINE__Var + 1, result);
	match_assert(THIS_FILE, __LINE__Var + 2, collision.get());

	*result = *collision;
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
	match_line_base(49);
	match_assert(THIS_FILE, __LINE__Var + 1, collision.get());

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
	match_line_base(85);
	match_assert(THIS_FILE, __LINE__Var + 1, value);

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
	match_line_base(139);
	match_assert(THIS_FILE, __LINE__Var + 1, value);

	*value = position;
}

real simple_axis_translate_task::get_offset()
{
	return offset;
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
	real new_offset = find_closest_point_to_ray_from_ray(&position, &axis, &world_pos, &world_ray);

	offset = new_offset - initial_offset;
	point_from_line3d(&position, &axis, new_offset - initial_offset, &position);
}

void simple_rotate_angle_task::set_angle(real_point3d const &new_center, real_vector3d const &axis, real value)
{
	center = new_center;
	plane3d_from_point_and_normal(&plane, &new_center, &axis);
	angle = initial_angle = value;
}

void simple_rotate_angle_task::get_angle(real_vector3d *axis, real *value)
{
	match_line_base(184);
	match_assert(THIS_FILE, __LINE__Var + 1, axis);
	match_assert(THIS_FILE, __LINE__Var + 2, value);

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
	real_vector3d new_dir;
	real_point3d world_pos;
	real_vector3d world_ray;

	global_game_view->inverse_transform_screen_point(screen_point, &world_pos, &world_ray);
	calculate_planar_vector(world_pos, world_ray, &new_dir);

	if (normalize3d(&new_dir) != 0.0f)
	{
		real angle_change;
		real_vector3d const *vector0 = &initial_vector;
		real_vector3d const *vector1 = &new_dir;
		real_vector3d axis;

		angle_change = angle_between_vectors3d(vector0, vector1);
		cross_product3d(vector0, vector1, &axis);
		normalize3d(&axis);

		real direction = dot_product3d(&axis, &plane.n);

		if (direction < 0.0f)
		{
			angle_change = -angle_change;
		}

		angle = initial_angle + angle_change;
	}
}

void simple_rotate_angle_task::calculate_planar_vector(real_point3d const &point, real_vector3d const &direction, real_vector3d *vector)
{
	match_line_base(250);
	match_assert(THIS_FILE, __LINE__Var + 1, vector);

	real t = vector_intersect_plane3d(&point, &direction, &plane);
	real_point3d projected_pos;

	point_from_line3d(&point, &direction, t, &projected_pos);
	vector_from_points3d(&center, &projected_pos, vector);
}
