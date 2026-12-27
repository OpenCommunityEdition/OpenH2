/* ---------- headers */

#include "stdafx.h"
#include "sapien/simple_move_tasks.h"
#include "math/real_math.h"
#include "physics/collisions.h"
#include "sapien/game_view_interface.h"
#include "sapien/generic_scenario_object_move_tasks.h"

/* ---------- constants */

#define THIS_FILE "simple_move_tasks.cpp"

/* ---------- code */

simple_free_move_task::simple_free_move_task() :
	collision(new collision_result)
{
}

void simple_free_move_task::set_position(real_point3d const &value)
{
	position = value;
}

void simple_free_move_task::get_position(real_point3d *value)
{
	match_assert(THIS_FILE, 24, value);
	*value = position;
}

void simple_free_move_task::get_collision_point(collision_result *result)
{
	match_assert(THIS_FILE, 30, result);
	match_assert(THIS_FILE, 31, collision.get());
	*result = *collision.get();
}

void simple_free_move_task::initialize(create_tool_interface *tool, point2d const &screen_point)
{
	real_point2d screen_pos;

	global_game_view->world_position_to_screen_point(position, &screen_pos);
	screen_offset.i = screen_pos.x - screen_point.x;
	screen_offset.j = screen_pos.y - screen_point.y;
}

void simple_free_move_task::move_to(create_tool_interface *tool, point2d const &screen_point)
{
	real_point3d world_pos;
	real_vector3d world_ray;
	point2d true_pt;

	match_assert(THIS_FILE, 50, collision.get());
	true_pt = screen_point;
	true_pt.x = (short)(true_pt.x + screen_offset.i);
	true_pt.y = (short)(true_pt.y + screen_offset.j);
	global_game_view->inverse_transform_screen_point(true_pt, &world_pos, &world_ray);
	if (global_game_view->collide_vector(world_pos, world_ray, collision.get()))
	{
		position = collision->point;
	}
}

void simple_free_move_on_plane_task::set_position_and_plane(real_point3d const &new_position, real_plane3d const &new_plane)
{
	position = new_position;
	plane = new_plane;
}

void simple_free_move_on_plane_task::get_position(real_point3d *value)
{
	match_assert(THIS_FILE, 80, value);
	*value = position;
}

void simple_free_move_on_plane_task::initialize(create_tool_interface *tool, point2d const &screen_point)
{
	real_point2d screen_pos;

	global_game_view->world_position_to_screen_point(position, &screen_pos);
	screen_offset.i = screen_pos.x - screen_point.x;
	screen_offset.j = screen_pos.y - screen_point.y;
}

void simple_free_move_on_plane_task::move_to(create_tool_interface *tool, point2d const &screen_point)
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

void simple_axis_translate_task::set_position_and_vector(real_vector3d const &new_axis, real_point3d const &new_position, real new_offset)
{
	axis = new_axis;
	position = new_position;
	offset = new_offset;
}

void simple_axis_translate_task::get_position(real_point3d *value)
{
	match_assert(THIS_FILE, 133, value);
	*value = position;
}

void simple_axis_translate_task::initialize(create_tool_interface *tool, point2d const &screen_point)
{
	real_point3d world_pos;
	real_vector3d world_ray;

	global_game_view->inverse_transform_screen_point(screen_point, &world_pos, &world_ray);
	offset = find_closest_point_to_ray_from_ray(&position, &axis, &world_pos, &world_ray);
}

void simple_axis_translate_task::move_to(create_tool_interface *tool, point2d const &screen_point)
{
	real_point3d world_pos;
	real_vector3d world_ray;

	global_game_view->inverse_transform_screen_point(screen_point, &world_pos, &world_ray);
	point_from_line3d(&position, &axis, find_closest_point_to_ray_from_ray(&position, &axis, &world_pos, &world_ray) - offset, &position);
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
	match_assert(THIS_FILE, 172, axis);
	match_assert(THIS_FILE, 173, value);
	*axis = plane.n;
	*value = angle;
}

void simple_rotate_angle_task::initialize(create_tool_interface *tool, point2d const &screen_point)
{
	real_point3d world_pos;
	real_vector3d world_ray;

	global_game_view->inverse_transform_screen_point(screen_point, &world_pos, &world_ray);
	calculate_planar_vector(world_pos, world_ray, &initial_vector);
}

void simple_rotate_angle_task::move_to(create_tool_interface *tool, point2d const &screen_point)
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

	match_assert(THIS_FILE, 240, vector);
	point_from_line3d(&point, &direction, vector_intersect_plane3d(&point, &direction, &plane), &projected_pos);
	vector_from_points3d(&center, &projected_pos, vector);
}
