/* ---------- headers */

#include "stdafx.h"
#include "math/real_math.h"
#include "object_picker_container_composite.h"

#include <algorithm>
#include <boost/bind.hpp>
#include <boost/ref.hpp>

/* ---------- constants */

#define THIS_FILE "object_picker_container_composite.cpp"

/* ---------- code */

bool scenario_object_picker_container::dont_clip_selection_ray() const
{
	return false;
}

void scenario_object_picker_container::update_selection_type(long *selected_type, long base_type, long type, real_point3d const &origin, real_point3d const &hit_point, real *min_distsq)
{
	if (type != NONE)
	{
		real_vector3d marker_vec;
		real distsq = magnitude_squared3d(vector_from_points3d(&origin, &hit_point, &marker_vec));

		if (distsq < *min_distsq)
		{
			*selected_type = base_type + type;
			*min_distsq = distsq;
		}
	}
}

object_picker_composite_init::object_picker_composite_init() :
	picker_count(0)
{
	first_types.push_back(0);
}

object_picker_composite_init &object_picker_composite_init::add_picker(scenario_object_picker_container const *picker)
{
	picker_count += picker->get_picker_count();
	child_containers.push_back(picker);
	first_types.push_back(picker_count);

	return *this;
}

object_picker_container_composite::object_picker_container_composite(object_picker_composite_init &init)
{
	dynamic_array_swap_elements(&child_containers, &init.child_containers);
	dynamic_array_swap_elements(&first_types, &init.first_types);
}

long object_picker_container_composite::hit_test(long object_index, real_point3d const &origin, real_vector3d const &direction, real_point3d *hit_point, real *min_distsq) const
{
	match_assert(THIS_FILE, 64, min_distsq);

	long selection_type = NONE;
	long first_type = 0;
	long container_count = child_containers.size();

	for (long container_index = 0; container_index < container_count; container_index++)
	{
		real_point3d pt;
		real min_distsq_copy = *min_distsq;
		long type = child_containers[container_index]->hit_test(object_index, origin, direction, &pt, &min_distsq_copy);
		real_point3d const &picked_point = pt;

		update_selection_type(&selection_type, first_type, type, origin, picked_point, min_distsq);
		first_type += first_types[container_index + 1];
	}

	return selection_type;
}

create_tool_move_task *object_picker_container_composite::get_move_task(long selection_type) const
{
	long relative_type;
	long container_index = get_container_index_and_relative_type(selection_type, &relative_type);

	match_assert(THIS_FILE, 94, container_index!=NONE);

	return child_containers[container_index]->get_move_task(relative_type);
}

bool object_picker_container_composite::is_valid_type(long type) const
{
	long relative_type;
	long container_index = get_container_index_and_relative_type(type, &relative_type);

	match_assert(THIS_FILE, 104, container_index!=NONE);

	return child_containers[container_index]->is_valid_type(relative_type);
}

bool object_picker_container_composite::suppress_modifier_keys_for_selection() const
{
	bool result = false;
	long container_count = child_containers.size();

	for (long container_index = 0; container_index < container_count; container_index++)
	{
		result = result || child_containers[container_index]->suppress_modifier_keys_for_selection();
	}

	return result;
}

bool object_picker_container_composite::ignore_sphere_center_for_culling() const
{
	bool result = false;
	long container_count = child_containers.size();

	for (long container_index = 0; container_index < container_count; container_index++)
	{
		result = result || child_containers[container_index]->ignore_sphere_center_for_culling();
	}

	return result;
}

void object_picker_container_composite::initialize_object(long object_index, collision_result const &collision) const
{
	std::for_each(child_containers.begin(), child_containers.end(), boost::bind(&scenario_object_picker_container::initialize_object, _1, object_index, boost::cref(collision)));
}

void object_picker_container_composite::position_object(long object_index, collision_result const &collision) const
{
	std::for_each(child_containers.begin(), child_containers.end(), boost::bind(&scenario_object_picker_container::position_object, _1, object_index, boost::cref(collision)));
}

long object_picker_container_composite::get_container_index_and_relative_type(long type, long *relative_type) const
{
	long container_index = NONE;

	if (type != NONE)
	{
		long const *first_type = std::upper_bound(first_types.begin(), first_types.end(), type) - 1;

		container_index = first_type - first_types.begin();
		match_assert(THIS_FILE, 166, container_index<child_containers.size());
		*relative_type = type - *first_type;
	}
	else
	{
		*relative_type = NONE;
	}

	return container_index;
}

void object_picker_container_composite::get_render_sphere(long object_index, real_point3d *position, real *radius) const
{
	match_assert(THIS_FILE, 193, position);
	match_assert(THIS_FILE, 194, radius);

	real_point3d current_position;
	real total_radius;
	long container_count = child_containers.size();

	for (long container_index = 0; container_index < container_count; container_index++)
	{
		real_point3d temp_position;
		real temp_radius;

		child_containers[container_index]->get_render_sphere(object_index, &temp_position, &temp_radius);

		if (container_index > 0)
		{
			real_vector3d diff;
			real distance;

			vector_from_points3d(&current_position, &temp_position, &diff);
			distance = magnitude3d(&diff);

			if (distance < _valid_real_epsilon)
			{
				total_radius = MAX(temp_radius, total_radius) + _valid_real_epsilon;
			}
			else if (distance + temp_radius > total_radius)
			{
				point_from_line3d(&current_position, &diff, (distance + temp_radius - total_radius) / (2.0f * distance), &current_position);
				total_radius = (total_radius + distance + temp_radius) * 0.5f;
			}
		}
		else
		{
			current_position = temp_position;
			total_radius = temp_radius;
		}
	}

	*position = current_position;
	*radius = total_radius;
}

void object_picker_container_composite::render_object(long object_index, real_point3d const &camera_position, long selected_type, bool selected, bool highlighted) const
{
	long relative_type;
	long selected_container_index = get_container_index_and_relative_type(selected_type, &relative_type);
	long container_count = child_containers.size();

	for (long container_index = 0; container_index < container_count; container_index++)
	{
		if (container_index == selected_container_index)
		{
			child_containers[container_index]->render_object(object_index, camera_position, relative_type, selected, highlighted);
		}
		else
		{
			child_containers[container_index]->render_object(object_index, camera_position, NONE, selected, highlighted);
		}
	}
}

long object_picker_container_composite::get_picker_count() const
{
	scenario_object_picker_container const *const *end = child_containers.end();
	long picker_count = 0;

	for (scenario_object_picker_container const *const *container = child_containers.begin(); container != end; ++container)
	{
		picker_count += (*container)->get_picker_count();
	}

	return picker_count;
}
