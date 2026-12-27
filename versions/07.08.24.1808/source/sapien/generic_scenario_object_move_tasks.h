#ifndef __GENERIC_SCENARIO_OBJECT_MOVE_TASKS_H__
#define __GENERIC_SCENARIO_OBJECT_MOVE_TASKS_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"
#include "sapien/create_tool_move_task.h"
#include "sapien/undo_redo_translation.h"

#include <boost/shared_ptr.hpp>

/* ---------- types */

class scenario_object_collection;

/* Moves the selected objects along one axis of the object that has the focus. */
class generic_translate_task : public create_tool_default_move_task
{
public:
	generic_translate_task(scenario_object_collection &collection);

	virtual void initialize(create_tool_interface *tool, point2d const &point);
	virtual void move_to(create_tool_interface *tool, point2d const &point);
	virtual void debug_render();
	virtual void set_axis(long axis);

private:
	long m_axis;
	scenario_object_collection &m_collection;
	real_point3d m_position;
	real m_initial_distance;
	boost::shared_ptr<c_undo_redo_translation> m_undo;
};

/* Turns the selected objects in one plane of the object that has the focus. */
class generic_rotate_task : public create_tool_default_move_task
{
public:
	generic_rotate_task(scenario_object_collection &collection);

	virtual void initialize(create_tool_interface *tool, point2d const &point);
	virtual void move_to(create_tool_interface *tool, point2d const &point);
	virtual void set_plane(long plane);
	virtual void set_world_plane(long plane);

private:
	void calculate_planar_vector(point2d const &point, real_vector3d *vector);

	/* Turns around an axis of the world, not one of the object. */
	bool m_world_space;
	long m_plane;
	scenario_object_collection &m_collection;
	real_plane3d m_rotation_plane;
	real_point3d m_center;
	real_vector3d m_planar_vector;
	boost::shared_ptr<c_undo_redo_translation> m_undo;
};

/* Moves the selected objects to the place in the level below the mouse. */
class generic_free_move_task : public create_tool_default_move_task
{
public:
	generic_free_move_task(scenario_object_collection &collection);

	virtual void initialize(create_tool_interface *tool, point2d const &point);
	virtual void move_to(create_tool_interface *tool, point2d const &point);

protected:
	/* The name is ours. */
	scenario_object_collection &get_collection() const
	{
		return m_collection;
	}

	scenario_object_collection &m_collection;
	boost::shared_ptr<c_undo_redo_translation> m_undo;
};

/* ---------- prototypes */

real find_closest_point_to_ray_from_ray(real_point3d const *point0, real_vector3d const *vector0, real_point3d const *point1, real_vector3d const *vector1);

#endif // __GENERIC_SCENARIO_OBJECT_MOVE_TASKS_H__
