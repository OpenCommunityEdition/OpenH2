#ifndef __DECAL_PICKER_H__
#define __DECAL_PICKER_H__
#pragma once

/* ---------- headers */

#include "boost/scoped_ptr.hpp"
#include "boost/shared_ptr.hpp"
#include "math/real_math.h"
#include "sapien/scenario_object_picker_container.h"

/* ---------- forward declarations */

class decal_move_position_task;
class decal_rotate_task;
class scenario_object_collection;
class scenario_object_collection_helper;

struct s_editor_collision_result;
struct scenario_decal;

/* ---------- classes */

class scenario_decal_picker : public scenario_object_picker_container
{
public:
	enum
	{
		_picker_position = 0,
		_picker_rotate,
		k_picker_count
	};

	scenario_decal_picker(scenario_object_collection &collection);
	~scenario_decal_picker();

	virtual long hit_test(long object_index, real_point3d const &origin, real_vector3d const &direction, real_point3d *hit_point, real *min_distsq) const;
	virtual create_tool_move_task *get_move_task(long selection_type) const;
	virtual bool is_valid_selection_type(long type) const;
	virtual bool suppress_modifier_keys_for_selection() const;
	virtual bool ignore_sphere_center_for_culling() const;
	virtual bool dont_clip_selection_ray() const
	{
		return false;
	}

	virtual long get_default_type() const;
	virtual bool initialize_object(long object_index, s_editor_collision_result const &collision) const;
	virtual void position_object(long object_index, s_editor_collision_result const &collision) const;
	virtual bool get_render_sphere(long object_index, real_point3d *position, real *radius) const;
	virtual void render_object(long object_index, real_point3d const &camera_position, long selected_type, bool selected, bool highlighted) const;

protected:
	virtual long get_picker_count() const
	{
		return k_picker_count;
	}

private:
	boost::scoped_ptr<decal_move_position_task> m_move_position_task;
	boost::scoped_ptr<decal_rotate_task> m_rotate_task;
	scenario_object_collection &m_collection;
};

/* ---------- prototypes */

bool get_decal_forward_up(scenario_decal const &decal, real_vector3d *forward, real_vector3d *up);
void set_decal_forward_up(scenario_decal *decal, real_vector3d const &forward, real_vector3d const &up);
bool set_decal_from_collision(scenario_decal *decal, s_editor_collision_result const &collision);

/* ---------- globals */

extern boost::shared_ptr<scenario_object_collection_helper> scenario_decal_helper;

#endif // __DECAL_PICKER_H__
