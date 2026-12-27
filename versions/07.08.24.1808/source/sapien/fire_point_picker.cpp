/* ---------- headers */

#include "stdafx.h"
#include "sapien/fire_point_picker.h"

#include "math/random_math.h"
#include "math/real_math.h"
#include "sapien/bit_vector.h"
#include "sapien/create_tool_cursor.h"
#include "sapien/create_tool_interface.h"
#include "sapien/custom_field_dialogs.h"
#include "sapien/editor_facade.h"
#include "sapien/scenario_object_collection.h"
#include "sapien/simple_marker_renderer.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\fire_point_picker.cpp"

#define FIRE_POINT_MARKER_HEIGHT 0.05f

static real const k_fire_point_ground_marker_size = 0.15f;
static real const k_fire_point_marker_size = 0.25f;

enum
{
	/* the modifier key that shows the second marker, on the ground */
	_fire_point_ground_modifier_bit = 2
};

/* ---------- code */

/* All that belongs to the AI is gone since 2004: what the functions did with the firing position, its zone and its height above the ground. */

void c_fire_point_ground_task::move_to(create_tool_interface *tool, point2d const &point)
{
	generic_free_move_task::move_to(tool, point);

	bit_vector const &items = tool->get_selected_items();
	long index;
	long height_index;

	for (index = items.first_set_flag(), height_index = 0; index != NONE; index = items.next_set_flag(index), height_index++)
	{
	}
}

long fire_point_picker::get_default_type() const
{
	return realcmp(firing_point_height, 0.0f) && realcmp(firing_point_variance, 0.0f) ?
		generic_scenario_object_picker_container::get_default_type() :
		generic_scenario_object_picker_container::get_picker_count();
}

long fire_point_picker::get_picker_count() const
{
	return generic_scenario_object_picker_container::get_picker_count() + 1;
}

bool fire_point_picker::is_valid_selection_type(long type) const
{
	return IN_RANGE(type, 0, get_picker_count() - 1);
}

bool fire_point_picker::zone_can_be_edited() const
{
	return false;
}

long fire_point_picker::hit_test(long object_index, real_point3d const &origin, real_vector3d const &direction, real_point3d *hit_point, real *min_distsq) const
{
	match_line_base(228);

	m_hit_testing = true;

	long type = generic_scenario_object_picker_container::hit_test(object_index, origin, direction, hit_point, min_distsq);

	m_hit_testing = false;

	if (zone_can_be_edited() && TEST_FLAG(editor_get_modifier_keys(), _fire_point_ground_modifier_bit))
	{
		match_assert(THIS_FILE, __LINE__Var + 13, hit_point);
		match_assert(THIS_FILE, __LINE__Var + 14, min_distsq);

		if (!realcmp(firing_point_height, 0.0f))
		{
			real_point3d ground_point;

			csmemset(&ground_point, 0, sizeof(ground_point));
			ground_point.z -= firing_point_height;

			real distance = fast_vector_intersection_with_sphere(&origin, &direction, &ground_point, k_fire_point_ground_marker_size);
			bool hit = IN_RANGE(distance, 0.0f, 1.05f);
			real distance_squared = distance_squared3d(&ground_point, &origin);

			if (hit && (type == NONE || distance_squared < *min_distsq))
			{
				*min_distsq = distance_squared;
				*hit_point = ground_point;
				type = generic_scenario_object_picker_container::get_picker_count();
			}
		}
	}

	return type;
}

create_tool_move_task *fire_point_picker::get_move_task(long selection_type) const
{
	if (zone_can_be_edited())
	{
		if (selection_type < generic_scenario_object_picker_container::get_picker_count())
		{
			return generic_scenario_object_picker_container::get_move_task(selection_type);
		}
		else
		{
			return const_cast<c_fire_point_ground_task *>(&m_ground_task);
		}
	}

	return NULL;
}

bool fire_point_picker::get_render_sphere(long object_index, real_point3d *position, real *radius) const
{
	match_line_base(296);

	match_assert(THIS_FILE, __LINE__Var + 1, position);
	match_assert(THIS_FILE, __LINE__Var + 2, radius);

	bool result = false;

	if (m_collection.position_from_index(object_index, position))
	{
		/* the function that set it is gone */
		real_vector3d normal;

		point_from_line3d(position, &normal, FIRE_POINT_MARKER_HEIGHT, position);

		if (m_hit_testing || !TEST_FLAG(editor_get_modifier_keys(), _fire_point_ground_modifier_bit) || realcmp(firing_point_height, 0.0f))
		{
			*radius = k_fire_point_marker_size;
		}
		else
		{
			position->z -= firing_point_height / 2.0f;
			*radius = firing_point_height / 2.0f + k_fire_point_marker_size;
		}

		result = true;
	}

	return result;
}

bool fire_point_picker::initialize_object(long object_index, s_editor_collision_result const &collision) const
{
	match_line_base(347);

	real_point3d point = collision.point;

	point.z += _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, __LINE__Var + 2, -firing_point_variance, firing_point_variance) + firing_point_height;
	m_collection.set_item_position(object_index, point);

	return true;
}

void fire_point_picker::position_object(long object_index, s_editor_collision_result const &collision) const
{
}

void fire_point_picker::render_object(long object_index, real_point3d const &camera_position, long selected_type, bool selected, bool highlighted) const
{
	if (zone_can_be_edited())
	{
		/* the function that set it is gone */
		real_point3d world_position;
		real_quaternion default_orientation = { 0.0f, 0.0f, 0.0f, 1.0f };

		render_simple_marker(world_position, default_orientation, k_fire_point_marker_size, camera_position, m_collection.get_movement_flags(object_index) & ~FLAG(_generic_object_picker_free_move), selected_type, selected, highlighted);

		bool ground_selected = selected_type == generic_scenario_object_picker_container::get_picker_count();

		if (TEST_FLAG(editor_get_modifier_keys(), _fire_point_ground_modifier_bit) || ground_selected)
		{
			real_point3d ground_point = world_position;

			ground_point.z -= firing_point_height;
			render_simple_marker(ground_point, *global_identity_quaternion, k_fire_point_marker_size, camera_position, FLAG(_generic_object_picker_free_move), selected_type - generic_scenario_object_picker_container::get_picker_count(), selected, highlighted);
		}
	}
}
