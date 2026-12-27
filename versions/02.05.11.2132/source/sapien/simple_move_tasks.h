#ifndef __SIMPLE_MOVE_TASKS_H__
#define __SIMPLE_MOVE_TASKS_H__
#pragma once

/* ---------- headers */

#include "boost/scoped_ptr.hpp"
#include "math/real_math_types.h"
#include "sapien/create_tool_move_task.h"

/* ---------- types */

struct collision_result;

/* moves a point along the structure below the mouse */
class simple_free_move_task : public create_tool_move_task
{
public:
	simple_free_move_task();

	virtual void initialize(create_tool_interface *tool, point2d const &screen_point);
	virtual void move_to(create_tool_interface *tool, point2d const &screen_point);

	virtual void set_position(real_point3d const &value);
	virtual void get_position(real_point3d *value);
	virtual void get_collision_point(collision_result *result);

private:
	real_vector2d screen_offset;
	real_point3d position;
	boost::scoped_ptr<collision_result> collision;
};

/* moves a point within a plane */
class simple_free_move_on_plane_task : public create_tool_move_task
{
public:
	virtual void initialize(create_tool_interface *tool, point2d const &screen_point);
	virtual void move_to(create_tool_interface *tool, point2d const &screen_point);

	virtual void set_position_and_plane(real_point3d const &new_position, real_plane3d const &new_plane);
	virtual void get_position(real_point3d *value);

private:
	real_vector2d screen_offset;
	real_point3d position;
	real_plane3d plane;
};

/* moves a point along a line */
class simple_axis_translate_task : public create_tool_move_task
{
public:
	virtual void initialize(create_tool_interface *tool, point2d const &screen_point);
	virtual void move_to(create_tool_interface *tool, point2d const &screen_point);

	virtual void set_position_and_vector(real_vector3d const &new_axis, real_point3d const &new_position, real new_offset);
	virtual void get_position(real_point3d *value);

private:
	real_vector3d axis;
	real_point3d position;
	real offset;
};

/* turns an angle around a point, within a plane */
class simple_rotate_angle_task : public create_tool_move_task
{
public:
	virtual void initialize(create_tool_interface *tool, point2d const &screen_point);
	virtual void move_to(create_tool_interface *tool, point2d const &screen_point);

	virtual void set_angle(real_point3d const &new_center, real_vector3d const &axis, real value);
	virtual void get_angle(real_vector3d *axis, real *value);

private:
	void calculate_planar_vector(real_point3d const &point, real_vector3d const &direction, real_vector3d *vector);

	real initial_angle;
	real angle;
	real_plane3d plane;
	real_point3d center;
	real_vector3d initial_vector;
};

#endif // __SIMPLE_MOVE_TASKS_H__
