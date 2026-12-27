#ifndef __CREATE_TOOL_INTERFACE_H__
#define __CREATE_TOOL_INTERFACE_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"
#include "sapien/selection_user_interface.h"

/* ---------- types */

class create_tool_move_task;
class visible_object_collection;

/* The tool that selects, creates and moves the objects of a scenario, as its tasks see it. */
class __declspec(novtable) create_tool_interface : public selection_user_interface
{
public:
	virtual bit_vector const &get_selected_items() = 0;
	virtual long get_focus_index() = 0;
	virtual long get_selection_type() = 0;
	virtual void set_selection_type(long selection_type) = 0;
	virtual void set_hilight_index(long index) = 0;
	virtual void set_object_collection(visible_object_collection *collection) = 0;
	virtual create_tool_move_task *get_move_task(long selection_type) = 0;
	virtual long index_from_ray(real_point3d const &origin, real_vector3d const &direction, long *selection_type) = 0;
	virtual long position_item(long index, real_point3d const &origin, real_vector3d const &direction) = 0;
	virtual bool get_item_screen_position(long index, real_point2d *screen_position) = 0;
	virtual bool suppress_modifier_keys_for_selection() const = 0;
	virtual bool use_object_local_axes() const = 0;
	virtual void move_selected_objects_along_axis(real distance, long axis, real_quaternion const &basis) = 0;
	virtual void move_selected_objects_to_position(real_point3d const &position, real_vector3d const &normal) = 0;
	virtual void rotate_selected_objects_with_vector_and_angle(real_vector3d const &axis, real angle, bool world_axes) = 0;
};

#endif // __CREATE_TOOL_INTERFACE_H__
