#ifndef __SCENARIO_OBJECT_PICKERS_H__
#define __SCENARIO_OBJECT_PICKERS_H__
#pragma once

/* ---------- headers */

#include <vector>

#include "boost/shared_ptr.hpp"
#include "math/real_math.h"
#include "sapien/create_tool_move_task.h"
#include "sapien/scenario_object_picker_container.h"

/* ---------- types */

class scenario_object_collection;

struct s_picker_object_reference
{
	scenario_object_collection *collection;
	long object_index;
};

struct s_picker_ray
{
	real_point3d origin;
	real_vector3d direction;
};

/* one handle of an object */
class c_scenario_object_picker
{
public:
	virtual bool hit_test(s_picker_object_reference const &object, s_picker_ray const &ray, long type, real_point3d *hit_point) = 0;
};

/* A container whose pickers, and the tasks that belong to them, are objects of their own. */
class c_scenario_object_picker_container_base : public scenario_object_picker_container
{
public:
	virtual long hit_test(long object_index, real_point3d const &origin, real_vector3d const &direction, real_point3d *hit_point, real *min_distsq) const;
	virtual create_tool_move_task *get_move_task(long selection_type) const;
	virtual bool is_valid_selection_type(long type) const;

	virtual long get_default_type() const
	{
		return 0;
	}

	virtual bool initialize_object(long object_index, s_editor_collision_result const &collision) const;

	virtual void position_object(long object_index, s_editor_collision_result const &collision) const
	{
	}


protected:
	virtual long get_picker_count() const;
	virtual long get_move_task_count() const;

	/* one bit for each picker that the keys allow */
	virtual unsigned long get_active_picker_flags() const = 0;

	virtual scenario_object_collection &get_collection() const = 0;
	virtual c_scenario_object_picker *get_picker(long picker_index) const;
	virtual create_tool_move_task *get_picker_move_task(long move_task_index) const;

	void set_picker(long picker_task_index, c_scenario_object_picker *picker, create_tool_move_task *move_task);

private:
	std::vector<boost::shared_ptr<c_scenario_object_picker> > m_pickers;
	std::vector<boost::shared_ptr<create_tool_move_task> > m_tasks;
};

/* The height of a sound scenery. */
class c_scenario_sound_scenery_picker : public c_scenario_object_picker_container_base
{
public:
	c_scenario_sound_scenery_picker(scenario_object_collection &collection);

	virtual bool suppress_modifier_keys_for_selection() const
	{
		return false;
	}

	virtual bool ignore_sphere_center_for_culling() const
	{
		return true;
	}

	virtual bool get_render_sphere(long object_index, real_point3d *position, real *radius) const;
	virtual void render_object(long object_index, real_point3d const &camera_position, long selected_type, bool selected, bool highlighted) const;

protected:
	virtual unsigned long get_active_picker_flags() const;

	virtual scenario_object_collection &get_collection() const
	{
		return m_collection;
	}

private:
	scenario_object_collection &m_collection;
};

/* The scale of a placed object. */
class c_scenario_placement_object_picker : public c_scenario_object_picker_container_base
{
public:
	c_scenario_placement_object_picker(scenario_object_collection &collection);

	virtual bool suppress_modifier_keys_for_selection() const
	{
		return false;
	}

	virtual bool ignore_sphere_center_for_culling() const
	{
		return false;
	}

	virtual bool get_render_sphere(long object_index, real_point3d *position, real *radius) const;
	virtual void render_object(long object_index, real_point3d const &camera_position, long selected_type, bool selected, bool highlighted) const;

protected:
	virtual unsigned long get_active_picker_flags() const;

	virtual scenario_object_collection &get_collection() const
	{
		return m_collection;
	}

private:
	scenario_object_collection &m_collection;
};

#endif // __SCENARIO_OBJECT_PICKERS_H__
