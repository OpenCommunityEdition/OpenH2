#ifndef __AI_HINT_PARALLELOGRAM_PICKER_H__
#define __AI_HINT_PARALLELOGRAM_PICKER_H__
#pragma once

/* ---------- headers */

#include "boost/scoped_ptr.hpp"
#include "ai/ai_hint_definitions.h"
#include "sapien/ai_hint_base_picker.h"

/* ---------- types */

class c_ai_hint_quad_point_draw_position_task;
class c_ai_hint_quad_point_move_position_task;

extern tag_block_definition user_hint_parallelogram_block;

/* The four corners of a jump hint. */
class c_ai_hint_quad_picker : public c_ai_hint_base_picker<user_hint_parallelogram, user_hint_parallelogram_block>
{
public:
	c_ai_hint_quad_picker(scenario_object_collection &collection);
	~c_ai_hint_quad_picker();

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

	virtual bool initialize_object(long object_index, s_editor_collision_result const &collision) const;
	virtual bool get_render_sphere(long object_index, real_point3d *position, real *radius) const;
	virtual void render_object(long object_index, real_point3d const &camera_position, long selected_type, bool selected, bool highlighted) const;

protected:
	virtual long get_picker_count() const;

private:
	boost::scoped_ptr<c_ai_hint_quad_point_move_position_task> m_move_position_task;
	boost::scoped_ptr<c_ai_hint_quad_point_draw_position_task> m_draw_position_task;

	/* the class has 20 bytes; neither the constructor nor the known functions use the last four */
	long unknown10;
};

#endif // __AI_HINT_PARALLELOGRAM_PICKER_H__
