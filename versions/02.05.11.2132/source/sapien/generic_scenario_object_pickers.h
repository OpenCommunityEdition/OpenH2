#ifndef __GENERIC_SCENARIO_OBJECT_PICKERS_H__
#define __GENERIC_SCENARIO_OBJECT_PICKERS_H__
#pragma once

/* ---------- headers */

#include "boost/scoped_ptr.hpp"
#include "math/real_math.h"
#include "scenario_object_picker_container.h"

/* ---------- constants */

enum
{
	_generic_object_picker_free_move,
	_generic_object_picker_translate_x,
	_generic_object_picker_translate_y,
	_generic_object_picker_translate_z,
	_generic_object_picker_rotate_x,
	_generic_object_picker_rotate_y,
	_generic_object_picker_rotate_z,
	NUMBER_OF_GENERIC_OBJECT_PICKERS
};

/* ---------- types */

class scenario_object_collection;
class generic_free_move_task;
class generic_translate_task;
class generic_rotate_task;

struct generic_object_picker_datum
{
	real_point3d position;
	real_quaternion orientation;
	real radius;
};

/* One kind of handle of the marker of an object. */
class generic_object_picker_base
{
public:
	virtual bool hit_test(const generic_object_picker_datum &datum, long type, const real_point3d &origin, const real_vector3d &direction, real_point3d *hit_point) = 0;
};

class generic_object_free_move_picker : public generic_object_picker_base
{
public:
	virtual bool hit_test(const generic_object_picker_datum &datum, long type, const real_point3d &origin, const real_vector3d &direction, real_point3d *hit_point);
};

class generic_object_translate_picker : public generic_object_picker_base
{
public:
	virtual bool hit_test(const generic_object_picker_datum &datum, long type, const real_point3d &origin, const real_vector3d &direction, real_point3d *hit_point);
};

class generic_object_rotate_picker : public generic_object_picker_base
{
public:
	virtual bool hit_test(const generic_object_picker_datum &datum, long type, const real_point3d &origin, const real_vector3d &direction, real_point3d *hit_point);
};

/* The handles that move and rotate the objects of a collection. */
class generic_scenario_object_picker_container : public scenario_object_picker_container
{
public:
	generic_scenario_object_picker_container(scenario_object_collection &collection);
	~generic_scenario_object_picker_container();

	virtual long hit_test(long object_index, real_point3d const &origin, real_vector3d const &direction, real_point3d *hit_point, real *min_distsq) const;
	virtual create_tool_move_task *get_move_task(long selection_type) const;
	virtual bool is_valid_type(long type) const;

	virtual bool suppress_modifier_keys_for_selection() const
	{
		return false;
	}

	virtual bool ignore_sphere_center_for_culling() const
	{
		return false;
	}

	virtual void initialize_object(long object_index, collision_result const &collision) const
	{
	}

	virtual void position_object(long object_index, collision_result const &collision) const
	{
	}

	virtual void get_render_sphere(long object_index, real_point3d *position, real *radius) const;
	virtual void render_object(long object_index, real_point3d const &camera_position, long selected_type, bool selected, bool highlighted) const;

protected:
	virtual long get_picker_count() const
	{
		return NUMBER_OF_GENERIC_OBJECT_PICKERS;
	}

	scenario_object_collection &collection;

private:
	boost::scoped_ptr<generic_object_free_move_picker> free_move_picker;
	boost::scoped_ptr<generic_object_translate_picker> translate_picker;
	boost::scoped_ptr<generic_object_rotate_picker> rotate_picker;
	boost::scoped_ptr<generic_free_move_task> free_move_task;
	boost::scoped_ptr<generic_translate_task> translate_task;
	boost::scoped_ptr<generic_rotate_task> rotate_task;
};

#endif // __GENERIC_SCENARIO_OBJECT_PICKERS_H__
