#ifndef __SCENARIO_OBJECT_PICKER_CONTAINER_H__
#define __SCENARIO_OBJECT_PICKER_CONTAINER_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"

/* ---------- forward declarations */

class create_tool_move_task;

struct editor_collision_result;

/* ---------- classes */

/* What can be picked and dragged on the objects of a scenario block: a container has one or more pickers (position, rotation, radius ...), a type is the
	number of one of them. The code of update_selection_type and dont_clip_selection_ray is in object_picker_container_composite.cpp. */
class scenario_object_picker_container
{
	friend class object_picker_container_composite;
	friend struct object_picker_composite_init;

public:
	virtual long hit_test(long object_index, real_point3d const &origin, real_vector3d const &direction, real_point3d *hit_point, real *min_distsq) const = 0;
	virtual create_tool_move_task *get_move_task(long selection_type) const = 0;
	virtual bool is_valid_selection_type(long type) const = 0;
	virtual bool suppress_modifier_keys_for_selection() const = 0;
	virtual bool ignore_sphere_center_for_culling() const = 0;
	virtual bool dont_clip_selection_ray() const;

	/* the flags of editor_collision_test_vector for the surfaces on which an object can lie */
	virtual unsigned long get_collision_flags() const
	{
		return 0;
	}

	/* the handle that moves a new object */
	virtual long get_default_type() const
	{
		return 0;
	}

	virtual bool initialize_object(long object_index, editor_collision_result const &collision) const = 0;

	virtual void position_object(long object_index, editor_collision_result const &collision) const
	{
	}

	virtual bool get_render_sphere(long object_index, real_point3d *position, real *radius) const = 0;
	virtual void render_object(long object_index, real_point3d const &camera_position, long selected_type, bool selected, bool highlighted) const = 0;

protected:
	virtual long get_picker_count() const = 0;

	static void update_selection_type(long *selected_type, long base_type, long type, real_point3d const &origin, real_point3d const &hit_point, real *min_distsq);
};

#endif // __SCENARIO_OBJECT_PICKER_CONTAINER_H__
