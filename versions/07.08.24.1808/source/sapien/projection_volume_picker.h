#ifndef __PROJECTION_VOLUME_PICKER_H__
#define __PROJECTION_VOLUME_PICKER_H__
#pragma once

/* ---------- headers */

#include "boost/shared_ptr.hpp"
#include "sapien/generic_scenario_object_pickers.h"

/* ---------- types */

class c_projection_volume_scale_task;
class c_projection_volume_surface_move_task;

/* The sides of the box from which a decal of decorators is projected. */
class c_projection_volume_picker : public scenario_object_picker_container
{
public:
	c_projection_volume_picker(scenario_object_collection &collection);

	virtual long hit_test(long object_index, real_point3d const &origin, real_vector3d const &direction, real_point3d *hit_point, real *min_distsq) const;
	virtual create_tool_move_task *get_move_task(long selection_type) const;
	virtual bool is_valid_selection_type(long type) const;

	virtual bool suppress_modifier_keys_for_selection() const
	{
		return true;
	}

	virtual bool ignore_sphere_center_for_culling() const
	{
		return true;
	}

	virtual long get_default_type() const
	{
		return 0;
	}

	virtual bool initialize_object(long object_index, s_editor_collision_result const &collision) const;

	virtual void position_object(long object_index, s_editor_collision_result const &collision) const
	{
	}

	virtual bool get_render_sphere(long object_index, real_point3d *position, real *radius) const;
	virtual void render_object(long object_index, real_point3d const &camera_position, long selected_type, bool selected, bool highlighted) const;

protected:
	virtual long get_picker_count() const;

private:
	/* The name is ours. */
	bool is_scaling() const;

	scenario_object_collection &m_collection;
	boost::shared_ptr<c_projection_volume_scale_task> m_scale_task;
};

/* The usual handles for the box, but it moves along the surfaces. */
class c_projection_volume_default_picker : public generic_scenario_object_picker_container
{
public:
	c_projection_volume_default_picker(scenario_object_collection &collection, bool ignore_marker_options);

	virtual create_tool_move_task *get_move_task(long selection_type) const;

private:
	boost::shared_ptr<c_projection_volume_surface_move_task> m_surface_move_task;
};

#endif // __PROJECTION_VOLUME_PICKER_H__
