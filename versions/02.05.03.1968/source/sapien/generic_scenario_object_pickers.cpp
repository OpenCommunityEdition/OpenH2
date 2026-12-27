/* ---------- headers */

#include "stdafx.h"
#include "generic_scenario_object_pickers.h"

#include "sapien/create_tool_cursor.h"
#include "sapien/create_tool_handler.h"
#include "sapien/generic_scenario_object_move_tasks.h"
#include "render/old_render_debug.h"
#include "sapien/scenario_object_collection.h"
#include "sapien/simple_marker_renderer.h"
#include "math/real_math.h"

/* ---------- constants */

#define THIS_FILE "generic_scenario_object_pickers.cpp"

/* ---------- code */

/* Where the line enters the sphere of a handle. */
void generic_scenario_object_picker_container::get_render_sphere(long object_index, real_point3d *position, real *radius) const
{
	collection.position_from_index(object_index, position);
	*radius = marker_config.axis_handle_size;

	return;
}

void generic_scenario_object_picker_container::render_object(long object_index, real_point3d const &camera_position, long selected_type, bool selected, bool highlighted) const
{
	real_point3d position;
	real_quaternion basis;
	real radius = collection.get_object_radius(object_index);
	unsigned long flags;

	collection.position_from_index(object_index, &position);
	collection.active_basis_from_index(object_index, &basis);
	render_simple_marker(position, basis, radius, camera_position, collection.get_movement_flags(object_index), selected_type, selected, highlighted);
	flags = collection.get_movement_flags(object_index);
	if (TEST_FLAG(flags, 4) && !TEST_FLAG(flags, 5))
	{
		game_object_orientation orientation;

		collection.orientation_from_index(object_index, &orientation);
		OLD_render_debug_vector(true, &position, &orientation.forward, editor_get_world_size(position, radius * 1.5, marker_config.axis_length * 1.5), global_real_argb_white);
	}
	if (TEST_FLAG(flags, 7))
	{
		char name[256];

		collection.get_element_name(object_index, name, sizeof(name));
		OLD_render_debug_string_at_point(&position, name, global_real_argb_red);
	}

	return;
}

bool generic_scenario_object_picker_container::is_valid_type(long type) const
{
	return type >= 0 && type < NUMBER_OF_GENERIC_OBJECT_PICKERS;
}

bool generic_object_free_move_picker::hit_test(const generic_object_picker_datum &datum, long type, const real_point3d &origin, const real_vector3d &direction, real_point3d *hit_point)
{
	bool hit = false;

	if (marker_config.center_position)
	{
		real distance = fast_vector_intersection_with_sphere(&origin, &direction, &datum.position, editor_get_world_size(datum.position, (marker_config.center_handle_size / marker_config.axis_length) * datum.radius, marker_config.center_handle_size) * marker_config.hit_test_scale);

		hit = distance < REAL_MAX;

		if (hit)
		{
			point_from_line3d(&origin, &direction, distance, hit_point);
		}
	}

	return hit;
}

bool generic_object_translate_picker::hit_test(const generic_object_picker_datum &datum, long type, const real_point3d &origin, const real_vector3d &direction, real_point3d *hit_point)
{
	bool hit = false;

	if (marker_config.translation && !marker_config.gravity)
	{
		real_point3d center;

		csmemset(&center, 0, sizeof(center));
		center.n[type - _generic_object_picker_translate_x] = editor_get_world_size(datum.position, datum.radius, marker_config.axis_length);
		quaternion_transform_point(&datum.orientation, &center, &center);
		add_vectors3d((real_vector3d *)&center, (const real_vector3d *)&datum.position, (real_vector3d *)&center);

		real distance = fast_vector_intersection_with_sphere(&origin, &direction, &center, editor_get_world_size(datum.position, datum.radius / marker_config.axis_length * marker_config.axis_handle_size, marker_config.axis_handle_size) * marker_config.hit_test_scale);

		hit = distance < REAL_MAX;

		if (hit)
		{
			point_from_line3d(&origin, &direction, distance, hit_point);
		}
	}

	return hit;
}

bool generic_object_rotate_picker::hit_test(const generic_object_picker_datum &datum, long type, const real_point3d &origin, const real_vector3d &direction, real_point3d *hit_point)
{
	bool hit = false;

	if (marker_config.rotation)
	{
		long axis = type - _generic_object_picker_rotate_x;
		real_point3d center = { 0.0f, 0.0f, 0.0f };

		center.n[axis] = editor_get_world_size(datum.position, datum.radius, marker_config.axis_length) / sqrt(2.0);
		center.n[(axis + 1) % 3] = editor_get_world_size(datum.position, datum.radius, marker_config.axis_length) / sqrt(2.0);
		quaternion_transform_point(&datum.orientation, &center, &center);
		add_vectors3d((real_vector3d *)&center, (const real_vector3d *)&datum.position, (real_vector3d *)&center);

		real distance = fast_vector_intersection_with_sphere(&origin, &direction, &center, editor_get_world_size(datum.position, datum.radius / marker_config.axis_length * marker_config.plane_hit_test_size, marker_config.plane_hit_test_size) * marker_config.hit_test_scale);

		hit = distance < REAL_MAX;

		if (hit)
		{
			point_from_line3d(&origin, &direction, distance, hit_point);
		}
	}

	return hit;
}

long generic_scenario_object_picker_container::hit_test(long object_index, real_point3d const &origin, real_vector3d const &direction, real_point3d *hit_point, real *min_distsq) const
{
	long selection_type = NONE;
	unsigned long flags = collection.get_movement_flags(object_index);
	generic_object_picker_datum picker_datum;
	real_point3d hit_pt;
	long type;

	collection.position_from_index(object_index, &picker_datum.position);
	collection.active_basis_from_index(object_index, &picker_datum.orientation);
	picker_datum.radius = collection.get_object_radius(object_index);

	generic_object_picker_base *pickers[NUMBER_OF_GENERIC_OBJECT_PICKERS] =
	{
		free_move_picker.get(),
		translate_picker.get(),
		translate_picker.get(),
		translate_picker.get(),
		rotate_picker.get(),
		rotate_picker.get(),
		rotate_picker.get()
	};

	for (type = 0; type < NUMBER_OF_GENERIC_OBJECT_PICKERS; type++)
	{
		if (TEST_FLAG(flags, type) && pickers[type]->hit_test(picker_datum, type, origin, direction, &hit_pt))
		{
			update_selection_type(&selection_type, 0, type, origin, hit_pt, min_distsq);
		}
	}
	if (selection_type != NONE)
	{
		*hit_point = hit_pt;
	}

	return selection_type;
}

create_tool_move_task *generic_scenario_object_picker_container::get_move_task(long selection_type) const
{
	create_tool_move_task *task = NULL;

	switch (selection_type)
	{
		case _generic_object_picker_free_move:
			task = free_move_task.get();
			break;
		case _generic_object_picker_translate_x:
		case _generic_object_picker_translate_y:
		case _generic_object_picker_translate_z:
			translate_task->set_axis(selection_type - _generic_object_picker_translate_x);
			task = translate_task.get();
			break;
		case _generic_object_picker_rotate_x:
		case _generic_object_picker_rotate_y:
		case _generic_object_picker_rotate_z:
			rotate_task->set_plane(selection_type - _generic_object_picker_rotate_x);
			task = rotate_task.get();
			break;
		default:
			match_unreachable(THIS_FILE, 147);
	}

	return task;
}

generic_scenario_object_picker_container::generic_scenario_object_picker_container(scenario_object_collection &collection) :
	collection(collection),
	free_move_picker(new generic_object_free_move_picker),
	translate_picker(new generic_object_translate_picker),
	rotate_picker(new generic_object_rotate_picker),
	free_move_task(new generic_free_move_task(collection)),
	translate_task(new generic_translate_task(collection)),
	rotate_task(new generic_rotate_task(collection))
{
}

generic_scenario_object_picker_container::~generic_scenario_object_picker_container()
{
}
