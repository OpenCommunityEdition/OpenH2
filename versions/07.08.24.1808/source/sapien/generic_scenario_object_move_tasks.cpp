/* ---------- headers */

#include "stdafx.h"
#include "sapien/generic_scenario_object_move_tasks.h"
#include "sapien/create_tool_interface.h"
#include "sapien/game_view_interface.h"
#include "sapien/scenario_object_collection.h"
#include "math/real_math.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\generic_scenario_object_move_tasks.cpp"

/* ---------- code */

real find_closest_point_to_ray_from_ray(real_point3d const *point0, real_vector3d const *vector0, real_point3d const *point1, real_vector3d const *vector1)
{
	real_vector3d dp;
	real_vector3d perp;
	real_vector3d temp;

	vector_from_points3d(point1, point0, &dp);
	cross_product3d(vector1, vector0, &perp);
	cross_product3d(&dp, vector1, &temp);

	return dot_product3d(&temp, &perp) / magnitude_squared3d(&perp);
}

generic_free_move_task::generic_free_move_task(scenario_object_collection &collection) :
	m_collection(collection)
{
}

void generic_free_move_task::initialize(create_tool_interface *tool, point2d const &point)
{
	match_line_base(40);

	bool undo_ready = false;
	boost::shared_ptr<c_undo_redo_translation> undo(new c_undo_redo_translation());

	match_assert(THIS_FILE, __LINE__Var + 5, undo != NULL);

	undo_ready = undo->initialize(m_collection, tool->get_selected_items());

	if (!undo_ready)
	{
		return;
	}

	undo_redo_push(undo);
	m_undo = undo;
}

void generic_free_move_task::move_to(create_tool_interface *tool, point2d const &point)
{
	match_line_base(56);

	real_point3d world_pos;
	real_vector3d world_ray;

	global_game_view->inverse_transform_screen_point(point, &world_pos, &world_ray);
	m_collection.move_selected_objects_to_position(world_pos, world_ray, tool->get_focus_index(), tool->get_selected_items());

	match_assert(THIS_FILE, __LINE__Var + 5, m_undo != NULL);

	m_undo->finish();
}

generic_translate_task::generic_translate_task(scenario_object_collection &collection) :
	m_collection(collection)
{
}

void generic_translate_task::set_axis(long axis)
{
	m_axis = axis;
}

void generic_translate_task::initialize(create_tool_interface *tool, point2d const &point)
{
	match_line_base(78);

	long focus_index = tool->get_focus_index();
	real_point3d world_pos;
	real_vector3d world_ray;
	real_vector3d axis;
	real_point3d position;
	real_quaternion basis;

	csmemset(&axis, 0, sizeof(axis));
	axis.n[m_axis] = 1.0f;
	m_collection.active_basis_from_index(focus_index, &basis);
	bool has_position = m_collection.position_from_index(focus_index, &position);
	match_warn(THIS_FILE, __LINE__Var + 14, has_position);
	quaternion_transform_point(&basis, (real_point3d const *)&axis, (real_point3d *)&axis);
	global_game_view->inverse_transform_screen_point(point, &world_pos, &world_ray);
	m_initial_distance = find_closest_point_to_ray_from_ray(&position, &axis, &world_pos, &world_ray);

	bool undo_ready = false;
	boost::shared_ptr<c_undo_redo_translation> undo(new c_undo_redo_translation());

	match_assert(THIS_FILE, __LINE__Var + 23, undo != NULL);

	undo_ready = undo->initialize(m_collection, tool->get_selected_items());

	if (!undo_ready)
	{
		return;
	}

	undo_redo_push(undo);
	m_undo = undo;
}

void generic_translate_task::move_to(create_tool_interface *tool, point2d const &point)
{
	match_line_base(114);

	long focus_index = tool->get_focus_index();
	real_point3d world_pos;
	real_vector3d world_ray;
	real_vector3d axis;
	real_point3d position;
	real distance;
	real_quaternion basis;

	csmemset(&axis, 0, sizeof(axis));
	axis.n[m_axis] = 1.0f;
	m_collection.active_basis_from_index(focus_index, &basis);
	bool has_position = m_collection.position_from_index(focus_index, &position);
	match_warn(THIS_FILE, __LINE__Var + 15, has_position);
	quaternion_transform_point(&basis, (real_point3d const *)&axis, (real_point3d *)&axis);
	global_game_view->inverse_transform_screen_point(point, &world_pos, &world_ray);
	distance = find_closest_point_to_ray_from_ray(&position, &axis, &world_pos, &world_ray);
	tool->move_selected_objects_along_axis(distance - m_initial_distance, m_axis, basis);
	point_from_line3d(&position, &axis, distance, &m_position);

	match_assert(THIS_FILE, __LINE__Var + 26, m_undo != NULL);

	m_undo->finish();
}

void generic_translate_task::debug_render()
{
}

generic_rotate_task::generic_rotate_task(scenario_object_collection &collection) :
	m_collection(collection)
{
}

void generic_rotate_task::set_plane(long plane)
{
	m_plane = plane;
	m_world_space = false;
}

void generic_rotate_task::set_world_plane(long plane)
{
	m_plane = plane;
	m_world_space = true;
}

void generic_rotate_task::initialize(create_tool_interface *tool, point2d const &point)
{
	match_line_base(177);

	long focus_index = tool->get_focus_index();
	real_quaternion basis;
	real_vector3d normal;

	csmemset(&normal, 0, sizeof(normal));
	normal.n[(m_plane + 2) % 3] = 1.0f;

	if (!m_world_space)
	{
		m_collection.active_basis_from_index(focus_index, &basis);
		quaternion_transform_point(&basis, (real_point3d const *)&normal, (real_point3d *)&normal);
		normalize3d(&normal);
	}

	m_collection.position_from_index(focus_index, &m_center);
	plane3d_from_point_and_normal(&m_rotation_plane, &m_center, &normal);
	calculate_planar_vector(point, &m_planar_vector);

	bool undo_ready = false;
	boost::shared_ptr<c_undo_redo_translation> undo(new c_undo_redo_translation(5150));

	match_assert(THIS_FILE, __LINE__Var + 26, undo != NULL);

	undo_ready = undo->initialize(m_collection, tool->get_selected_items());

	if (!undo_ready)
	{
		return;
	}

	undo_redo_push(undo);
	m_undo = undo;
}

void generic_rotate_task::move_to(create_tool_interface *tool, point2d const &point)
{
	match_line_base(216);

	real_vector3d new_dir;

	calculate_planar_vector(point, &new_dir);

	if (normalize3d(&new_dir) != 0.0f)
	{
		real angle;
		real_vector3d const *old_vector = &m_planar_vector;
		real_vector3d const *new_vector = &new_dir;

		angle = angle_between_vectors3d(old_vector, new_vector);

		real_vector3d axis;

		cross_product3d(old_vector, new_vector, &axis);
		normalize3d(&axis);

		real direction = dot_product3d(&axis, &m_rotation_plane.n);

		if (direction < 0.0f)
		{
			angle = -angle;
		}

		real_vector3d normal;

		csmemset(&normal, 0, sizeof(normal));
		normal.n[(m_plane + 2) % 3] = 1.0f;
		m_collection.rotate_selected_objects_with_vector_and_angle(normal, angle, tool->get_selected_items(), m_world_space);
		m_planar_vector = new_dir;
	}

	match_assert(THIS_FILE, __LINE__Var + 39, m_undo != NULL);

	m_undo->finish();
}

void generic_rotate_task::calculate_planar_vector(point2d const &point, real_vector3d *vector)
{
	match_line_base(262);

	real_point3d world_pos;
	real_vector3d world_ray;
	real distance;
	real_point3d projected_pos;

	match_assert(THIS_FILE, __LINE__Var + 1, vector);

	global_game_view->inverse_transform_screen_point(point, &world_pos, &world_ray);
	distance = vector_intersect_plane3d(&world_pos, &world_ray, &m_rotation_plane);
	point_from_line3d(&world_pos, &world_ray, distance, &projected_pos);
	vector_from_points3d(&m_center, &projected_pos, vector);
}
