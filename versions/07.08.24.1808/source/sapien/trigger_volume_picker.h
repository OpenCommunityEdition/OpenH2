#ifndef __TRIGGER_VOLUME_PICKER_H__
#define __TRIGGER_VOLUME_PICKER_H__
#pragma once

/* ---------- headers */

#include "boost/shared_ptr.hpp"
#include "sapien/scenario_object_picker_container.h"

/* ---------- types */

class scenario_object_collection;
class trigger_volume_move_side_task;

/* Picks the sides of trigger volumes. The type of a selection is the side: twice the axis, plus one for the far side. */
class trigger_volume_picker : public scenario_object_picker_container
{
public:
	trigger_volume_picker(scenario_object_collection &collection);

	virtual long hit_test(long object_index, real_point3d const &origin, real_vector3d const &direction, real_point3d *hit_point, real *min_distsq) const;
	virtual create_tool_move_task *get_move_task(long selection_type) const;
	virtual bool is_valid_selection_type(long selection_type) const;

	virtual bool suppress_modifier_keys_for_selection() const;
	virtual bool ignore_sphere_center_for_culling() const;
	virtual long get_default_type() const;
	virtual bool initialize_object(long object_index, s_editor_collision_result const &collision) const;
	virtual void position_object(long object_index, s_editor_collision_result const &collision) const;
	virtual bool get_render_sphere(long object_index, real_point3d *position, real *radius) const;
	virtual void render_object(long object_index, real_point3d const &camera_position, long selected_type, bool selected, bool highlighted) const;

protected:
	virtual long get_picker_count() const;

private:
	scenario_object_collection &m_collection;
	boost::shared_ptr<trigger_volume_move_side_task> m_move_side_task;
};

#endif // __TRIGGER_VOLUME_PICKER_H__
