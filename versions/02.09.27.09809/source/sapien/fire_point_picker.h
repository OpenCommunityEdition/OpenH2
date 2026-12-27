#ifndef __FIRE_POINT_PICKER_H__
#define __FIRE_POINT_PICKER_H__
#pragma once

/* ---------- headers */

#include "memory/array.h"
#include "sapien/generic_scenario_object_move_tasks.h"
#include "sapien/generic_scenario_object_pickers.h"

/* ---------- types */

class bit_vector;
class tag_block_interface;
struct firing_position_definition;
union real_rgb_color;

/* Moves firing positions over the ground, each at the height that it had above it. */
class c_fire_point_ground_task : public generic_free_move_task
{
public:
	c_fire_point_ground_task(scenario_object_collection &collection) :
		generic_free_move_task(collection)
	{
	}

	virtual void initialize(create_tool_interface *tool, point2d const &point);
	virtual void move_to(create_tool_interface *tool, point2d const &point);

private:
	array_template<real> m_heights;
};

/* The handles of a firing position, and while the alt key is down a second one on the ground below it. */
class fire_point_picker : public generic_scenario_object_picker_container
{
public:
	fire_point_picker(scenario_object_collection &collection);

	virtual long hit_test(long object_index, real_point3d const &origin, real_vector3d const &direction, real_point3d *hit_point, real *min_distsq) const;
	virtual create_tool_move_task *get_move_task(long selection_type) const;
	virtual bool is_valid_selection_type(long type) const;
	virtual long get_default_type() const;
	virtual bool initialize_object(long object_index, editor_collision_result const &collision) const;
	virtual void position_object(long object_index, editor_collision_result const &collision) const;
	virtual bool get_render_sphere(long object_index, real_point3d *position, real *radius) const;
	virtual void render_object(long object_index, real_point3d const &camera_position, long selected_type, bool selected, bool highlighted) const;

protected:
	virtual long get_picker_count() const;

private:
	c_fire_point_ground_task m_ground_task;
	/* hit_test wants the sphere of the marker without the ground below it */
	mutable bool m_hit_testing;
};

/* ---------- prototypes */

void render_firing_position(long index, firing_position_definition const *firing_position, tag_block_interface *areas_interface, bit_vector const *selected_areas, real_point3d const &camera_position, real_rgb_color const *color);

#endif // __FIRE_POINT_PICKER_H__
