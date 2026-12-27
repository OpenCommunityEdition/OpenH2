#ifndef __AI_HINT_WELL_PICKER_H__
#define __AI_HINT_WELL_PICKER_H__
#pragma once

/* ---------- headers */

#include "sapien/scenario_object_picker_container.h"

/* ---------- types */

/* The points of a well hint. */
class c_ai_hint_well_picker : public scenario_object_picker_container
{
public:
	~c_ai_hint_well_picker();

	virtual long hit_test(long object_index, real_point3d const &origin, real_vector3d const &direction, real_point3d *hit_point, real *min_distsq) const;
	virtual create_tool_move_task *get_move_task(long selection_type) const;
	virtual bool is_valid_selection_type(long type) const;
	virtual bool suppress_modifier_keys_for_selection() const;
	virtual bool ignore_sphere_center_for_culling() const;
	virtual bool dont_clip_selection_ray() const;
	virtual long get_default_type() const;
	virtual bool initialize_object(long object_index, s_editor_collision_result const &collision) const;
	virtual void position_object(long object_index, s_editor_collision_result const &collision) const;
	virtual bool get_render_sphere(long object_index, real_point3d *position, real *radius) const;
	virtual void render_object(long object_index, real_point3d const &camera_position, long selected_type, bool selected, bool highlighted) const;

protected:
	virtual long get_picker_count() const;
};

#endif // __AI_HINT_WELL_PICKER_H__
