#ifndef __AI_FLIGHT_HINT_PICKER_H__
#define __AI_FLIGHT_HINT_PICKER_H__
#pragma once

/* ---------- headers */

#include "boost/scoped_ptr.hpp"
#include "sapien/scenario_object_picker_container.h"

/* ---------- types */

class scenario_object_collection;
class c_ai_flight_hint_point_draw_position_task;
class c_ai_flight_hint_point_move_position_task;

struct user_flight_hint;

/* The points of a flight hint. */
class c_ai_flight_hint_picker : public scenario_object_picker_container
{
public:
	c_ai_flight_hint_picker(scenario_object_collection &collection);
	~c_ai_flight_hint_picker();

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

	virtual bool dont_clip_selection_ray() const
	{
		return true;
	}

	virtual long get_default_type() const;

	virtual bool initialize_object(long object_index, editor_collision_result const &collision) const;
	virtual bool get_render_sphere(long object_index, real_point3d *position, real *radius) const;
	virtual void render_object(long object_index, real_point3d const &camera_position, long selected_type, bool selected, bool highlighted) const;

protected:
	virtual long get_picker_count() const;
	virtual user_flight_hint *get_hint(long object_index) const;

private:
	boost::scoped_ptr<c_ai_flight_hint_point_move_position_task> m_move_position_task;
	boost::scoped_ptr<c_ai_flight_hint_point_draw_position_task> m_draw_position_task;
	scenario_object_collection &m_collection;
};

#endif // __AI_FLIGHT_HINT_PICKER_H__
