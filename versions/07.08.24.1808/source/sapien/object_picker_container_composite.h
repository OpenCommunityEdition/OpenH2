#ifndef __OBJECT_PICKER_CONTAINER_COMPOSITE_H__
#define __OBJECT_PICKER_CONTAINER_COMPOSITE_H__
#pragma once

/* ---------- headers */

#include "sapien/scenario_object_picker_container.h"
#include "sapien/utility_wrappers.h"

/* ---------- types */

/* The name is ours. */
struct object_picker_composite_data
{
	object_picker_composite_data();

	dynamic_array_wrapper<scenario_object_picker_container const *> child_containers;
	dynamic_array_wrapper<long> first_types;
	long picker_count;
	long default_container_index;
};

/* The containers of an object_picker_container_composite, which takes them over. */
struct object_picker_composite_init : public object_picker_composite_data
{
	object_picker_composite_init();

	object_picker_composite_init &add_picker(scenario_object_picker_container const *picker);
	/* the one that moves a new object */
	object_picker_composite_init &add_default_picker(scenario_object_picker_container const *picker);

private:
	/* The name is ours. */
	object_picker_composite_init &add_container(scenario_object_picker_container const *picker);
};

/* Several containers as one: their types follow each other. */
class object_picker_container_composite : public scenario_object_picker_container
{
public:
	object_picker_container_composite(object_picker_composite_init &init);

	virtual long hit_test(long object_index, real_point3d const &origin, real_vector3d const &direction, real_point3d *hit_point, real *min_distsq) const;
	virtual create_tool_move_task *get_move_task(long selection_type) const;
	virtual bool is_valid_selection_type(long type) const;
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
	static long add_picker_count(long picker_count, scenario_object_picker_container const *container);
	long get_container_index_and_relative_type(long type, long *relative_type) const;

	dynamic_array_wrapper<scenario_object_picker_container const *> child_containers;
	dynamic_array_wrapper<long> first_types;
	long default_container_index;
};

#endif // __OBJECT_PICKER_CONTAINER_COMPOSITE_H__
