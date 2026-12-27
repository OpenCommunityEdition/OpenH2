#ifndef __SIMPLE_MOVE_TASKS_H__
#define __SIMPLE_MOVE_TASKS_H__
#pragma once

/* ---------- headers */

#include "boost/scoped_ptr.hpp"
#include "math/real_math.h"

/* ---------- types */

struct s_editor_collision_result;

/* What a drag with the mouse does with a point or an angle, without knowing what it belongs to. */
class c_simple_move_task
{
public:
	virtual void set_position(real_point3d const &value) = 0;
	virtual void get_position(real_point3d *value) = 0;
	virtual void initialize(point2d const &screen_point) = 0;
	virtual void move_to(point2d const &screen_point) = 0;
};

/* moves a point along the structure below the mouse */
class simple_free_move_task : public c_simple_move_task
{
public:
	simple_free_move_task();

	virtual void set_position(real_point3d const &value);
	virtual void get_position(real_point3d *value);
	virtual void initialize(point2d const &screen_point);
	virtual void move_to(point2d const &screen_point);
	virtual void get_collision_point(s_editor_collision_result *result);

private:
	real_vector2d screen_offset;
	real_point3d position;
	boost::scoped_ptr<s_editor_collision_result> collision;
};

/* moves a point within a plane */
class simple_free_move_on_plane_task : public c_simple_move_task
{
public:
	virtual void set_position(real_point3d const &value);
	virtual void get_position(real_point3d *value);
	virtual void initialize(point2d const &screen_point);
	virtual void move_to(point2d const &screen_point);
	virtual void set_plane(real_plane3d const &new_plane);

private:
	real_vector2d screen_offset;
	real_point3d position;
	real_plane3d plane;
};

/* moves a point along a line */
class simple_axis_translate_task : public c_simple_move_task
{
public:
	virtual void set_position(real_point3d const &value);
	virtual void get_position(real_point3d *value);
	virtual void initialize(point2d const &screen_point);
	virtual void move_to(point2d const &screen_point);
	virtual void set_axis(real_vector3d const &new_axis);

	virtual real get_offset();

private:
	real_vector3d axis;
	real_point3d position;
	real initial_offset;
	real offset;
};

/* turns an angle around a point, within a plane */
class simple_rotate_angle_task
{
public:
	virtual void set_angle(real_point3d const &new_center, real_vector3d const &axis, real value);
	virtual void get_angle(real_vector3d *axis, real *value);
	virtual void initialize(point2d const &screen_point);
	virtual void move_to(point2d const &screen_point);

private:
	void calculate_planar_vector(real_point3d const &point, real_vector3d const &direction, real_vector3d *vector);

	real initial_angle;
	real angle;
	real_plane3d plane;
	real_point3d center;
	real_vector3d initial_vector;
};

/* ---------- prototypes/SIMPLE_OBJECT_PICKERS.CPP */

bool simple_marker_hit_test(real_point3d const &position, real_quaternion const &rotation, real_point3d const &point, real_vector3d const &vector, real size, long handle_index, bool exact_size, real_point3d *hit_point);
long simple_marker_hit_test_handles(real_point3d const &position, real_quaternion const &rotation, real_point3d const &point, real_vector3d const &vector, real size, unsigned long handle_flags, bool exact_size, real_point3d *in_out_hit_point, real *in_out_min_distsq);

#endif // __SIMPLE_MOVE_TASKS_H__
