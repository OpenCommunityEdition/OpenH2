#ifndef __EDITOR_COLLISION_PLANE_PICKER_H__
#define __EDITOR_COLLISION_PLANE_PICKER_H__
#pragma once

/* ---------- headers */

#include "boost/shared_ptr.hpp"
#include "sapien/create_tool_move_task.h"
#include "sapien/scenario_object_picker_container.h"
#include "sapien/simple_move_tasks.h"

/* ---------- types */

class scenario_object_collection_helper;

/* Moves a collision plane of the editor up and down. */
class c_editor_collision_plane_move_task : public create_tool_default_move_task
{
public:
	virtual void initialize(create_tool_interface *tool, point2d const &screen_point);
	virtual void move_to(create_tool_interface *tool, point2d const &screen_point);

private:
	simple_axis_translate_task m_translate_task;
};

class c_editor_collision_plane_picker : public scenario_object_picker_container
{
public:
	virtual long hit_test(long object_index, real_point3d const &origin, real_vector3d const &direction, real_point3d *hit_point, real *min_distsq) const;
	virtual create_tool_move_task *get_move_task(long selection_type) const;
	virtual bool is_valid_selection_type(long type) const;

	virtual bool suppress_modifier_keys_for_selection() const;
	virtual bool ignore_sphere_center_for_culling() const;
	virtual unsigned long get_collision_flags() const;
	virtual long get_default_type() const;
	virtual bool initialize_object(long object_index, s_editor_collision_result const &collision) const;
	virtual void position_object(long object_index, s_editor_collision_result const &collision) const;
	virtual bool get_render_sphere(long object_index, real_point3d *position, real *radius) const;
	virtual void render_object(long object_index, real_point3d const &camera_position, long selected_type, bool selected, bool highlighted) const;

protected:
	virtual long get_picker_count() const;

private:
	mutable c_editor_collision_plane_move_task m_move_task;
};

/* ---------- globals */

extern boost::shared_ptr<scenario_object_collection_helper> editor_collision_plane_helper;

#endif // __EDITOR_COLLISION_PLANE_PICKER_H__
