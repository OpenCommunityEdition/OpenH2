#ifndef __SPAWN_DATA_PICKER_H__
#define __SPAWN_DATA_PICKER_H__
#pragma once

/* ---------- headers */

#include "sapien/scenario_object_placement_picker.h"

/* ---------- types */

/* The radius and the height of a spawn zone. */
class c_spawn_area_picker : public c_scenario_object_picker_container_base
{
public:
	c_spawn_area_picker(scenario_object_collection &collection);

	virtual bool suppress_modifier_keys_for_selection() const
	{
		return true;
	}

	virtual bool ignore_sphere_center_for_culling() const
	{
		return true;
	}

	virtual bool initialize_object(long object_index, s_editor_collision_result const &collision) const;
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

#endif // __SPAWN_DATA_PICKER_H__
