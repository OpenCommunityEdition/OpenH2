#ifndef __LIGHT_VOLUME_PICKER_H__
#define __LIGHT_VOLUME_PICKER_H__
#pragma once

/* ---------- headers */

#include "boost/scoped_ptr.hpp"
#include "boost/shared_ptr.hpp"
#include "cseries/cseries.h"
#include "math/real_math.h"
#include "sapien/scenario_object_collection_helper.h"
#include "sapien/scenario_object_picker_container.h"

/* ---------- types */

class light_volume_adjust_scale_task;
class light_volume_move_axis_task;
class light_volume_move_plane_task;
class light_volume_move_position_task;
class light_volume_move_target_point_task;
class light_volume_rotate_task;
class property_view_interface;
class scenario_object_collection;

struct flags_definition;
struct s_scenario_light;

/* The light volumes of the scenario in the game view: the handles with which they are moved, turned and scaled. */
class light_volume_picker : public scenario_object_picker_container
{
public:
	light_volume_picker(scenario_object_collection &new_collection);
	~light_volume_picker();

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
	scenario_object_collection &collection;
	boost::scoped_ptr<light_volume_move_plane_task> move_plane_task;
	boost::scoped_ptr<light_volume_move_position_task> move_position_task;
	boost::scoped_ptr<light_volume_move_target_point_task> move_target_point_task;
	boost::scoped_ptr<light_volume_move_axis_task> move_axis_task;
	boost::scoped_ptr<light_volume_rotate_task> rotate_task;
	boost::scoped_ptr<light_volume_adjust_scale_task> adjust_scale_task;
};

/* ---------- prototypes */

void initialize_scenario_light(s_scenario_light *light);
void reset_light_to_definition(s_scenario_light *light);
void update_light_from_definition(s_scenario_light *light);
void set_light_to_position_and_orientation(long light_count, long light_index, s_scenario_light *light, real_point3d const &position, real_quaternion const &orientation);

bool on_light_editing_flags_update(unsigned long flags, long bit_index, bool value, property_view_interface *view);

/* ---------- globals */

extern flags_definition light_volume_editing_flags_definition;
extern unsigned long global_light_volume_editing_flags_value;
extern real light_plane_alpha;
extern boost::shared_ptr<scenario_object_collection_helper> light_volume_helper;

#endif // __LIGHT_VOLUME_PICKER_H__
