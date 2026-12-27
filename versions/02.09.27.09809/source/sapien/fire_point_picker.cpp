/* ---------- headers */

#include "stdafx.h"
#include "sapien/fire_point_picker.h"

#include "ai/ai.h"
#include "ai/ai_debug.h"
#include "ai/firing_positions.h"
#include "ai/sector_analysis.h"
#include "ai/zone.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "sapien/bit_vector.h"
#include "sapien/create_tool_cursor.h"
#include "sapien/create_tool_interface.h"
#include "sapien/custom_field_dialogs.h"
#include "sapien/editor_facade.h"
#include "sapien/scenario_object_collection.h"
#include "sapien/simple_marker_renderer.h"
#include "sapien/tag_block_interface.h"
#include "scenario/scenario.h"

/* ---------- constants */

#define THIS_FILE ".\\fire_point_picker.cpp"

#define FIRE_POINT_MARKER_SIZE 0.25f
#define FIRE_POINT_MARKER_HEIGHT 0.05f
#define FIRE_POINT_GROUND_MARKER_SIZE 0.15f
#define MAXIMUM_CLEARANCE_ABOVE_FIRE_POINT 4.0f
#define MAXIMUM_CEILING_TESTS 200

enum
{
	/* the modifier key that shows the second marker, on the ground */
	_fire_point_ground_modifier_bit = 2,

	/* zone_definition.flags and area_definition.flags */
	_zone_manual_structure_bsp_bit = 0,
	_area_vehicle_bit = 0
};

/* ---------- prototypes */

/* in ai_debug.cpp; its header lacks them */
void ai_debug_render_firing_position(firing_position_ref firing_position_index, real_argb_color const *color, bool fill, bool diagonal, bool corner);
void ai_debug_render_firing_position_with_info(firing_position_ref firing_position_index, bool fill);

static void render_firing_position_internal(long index, firing_position_definition const *firing_position, tag_block_interface *areas_interface, real_rgb_color const *color, unsigned long movement_flags, long selected_type, bool highlighted, bool selected);
static real firing_position_get_height_above_ground(ai_point3d const *point);

/* ---------- globals */

extern tag_block_definition areas_block;
extern tag_block_definition firing_positions_block;
extern tag_block_definition zone_block;

/* ---------- code */

static bool zone_can_be_edited(scenario_object_collection &collection)
{
	zone_definition const *zone = (zone_definition const *)collection.get_block()->resolve_element_reference(&zone_block)->get_element(0);

	return !TEST_FLAG(zone->flags, _zone_manual_structure_bsp_bit) || zone->runtime_structure_bsp_reference_index == global_structure_bsp_index_get();
}

long fire_point_picker::get_picker_count() const
{
	return generic_scenario_object_picker_container::get_picker_count() + 1;
}

bool fire_point_picker::is_valid_selection_type(long type) const
{
	return IN_RANGE(type, 0, get_picker_count() - 1);
}

create_tool_move_task *fire_point_picker::get_move_task(long selection_type) const
{
	if (zone_can_be_edited(m_collection))
	{
		if (selection_type < generic_scenario_object_picker_container::get_picker_count())
		{
			return generic_scenario_object_picker_container::get_move_task(selection_type);
		}

		return const_cast<c_fire_point_ground_task *>(&m_ground_task);
	}

	return NULL;
}

bool fire_point_picker::initialize_object(long object_index, editor_collision_result const &collision) const
{
	real_point3d point = collision.point;

	real height = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 311, -firing_point_variance, firing_point_variance);

	point.z += height + firing_point_height;
	m_collection.set_item_position(object_index, point);
	ai_handle_firing_position_move((short)m_collection.get_block()->resolve_element_index(&zone_block), (short)object_index, &collision.plane.n);

	return true;
}

void fire_point_picker::position_object(long object_index, editor_collision_result const &collision) const
{
	ai_handle_firing_position_move((short)m_collection.get_block()->resolve_element_index(&zone_block), (short)object_index, &collision.plane.n);
}

static void render_firing_position_internal(long index, firing_position_definition const *firing_position, tag_block_interface *areas_interface, real_rgb_color const *color, unsigned long movement_flags, long selected_type, bool highlighted, bool selected)
{
	real_point3d position;

	ai_point_get_position(&firing_position->position, &position);
	position.z += FIRE_POINT_MARKER_HEIGHT;

	bool vehicle_area = areas_interface &&
		IN_RANGE(firing_position->area_index, 0, areas_interface->count() - 1) &&
		TEST_FLAG(((area_definition const *)areas_interface->get_element(firing_position->area_index))->flags, _area_vehicle_bit);
	bool flagged = TEST_FLAG(firing_position->flags, _firing_position_wall_lean_bit);
	firing_position_ref ref;

	ref.firing_position_index = (short)index;
	ref.source_index = (short)areas_interface->resolve_element_index(&zone_block);

	bool marked = (selected_type == NONE || !selected_type) && (highlighted || selected);

	if (color)
	{
		real_argb_color argb_color;

		argb_color.alpha = 1.0f;
		argb_color.rgb = *color;
		ai_debug_render_firing_position(ref, &argb_color, marked, vehicle_area, flagged);
	}
	else
	{
		ai_debug_render_firing_position_with_info(ref, marked);
	}
}

void c_fire_point_ground_task::move_to(create_tool_interface *tool, point2d const &point)
{
	generic_free_move_task::move_to(tool, point);

	bit_vector const &items = tool->get_selected_items();
	scenario_object_collection &collection = m_collection;
	long height_index;

	long index;

	for (index = items.first_set_flag(), height_index = 0; index != NONE; index = items.next_set_flag(index), height_index++)
	{
		firing_position_definition *firing_position = (firing_position_definition *)collection.get_element_direct_only_use_for_extreme_measures(index, &firing_positions_block);

		firing_position->position.point.z += m_heights.element(height_index);
	}
}

long fire_point_picker::get_default_type() const
{
	if (realcmp(firing_point_height, 0.0f) && realcmp(firing_point_variance, 0.0f))
	{
		return generic_scenario_object_picker_container::get_default_type();
	}

	return generic_scenario_object_picker_container::get_picker_count();
}

void render_firing_position(long index, firing_position_definition const *firing_position, tag_block_interface *areas_interface, bit_vector const *selected_areas, real_point3d const &camera_position, real_rgb_color const *color)
{
	bool selected = selected_areas && IN_RANGE(firing_position->area_index, 0, areas_interface->count() - 1) && (*selected_areas)[firing_position->area_index];

	render_firing_position_internal(index, firing_position, areas_interface, color, 0, NONE, selected, selected);
}

/* Up to the next ceiling, but through what is in the way below the point, and then down again. */
static real firing_position_get_height_above_ground(ai_point3d const *point)
{
	real_vector3d up;
	real_vector3d down;
	real_point3d position;
	editor_collision_result collision;
	scale_vector3d(global_up3d, MAXIMUM_CLEARANCE_ABOVE_FIRE_POINT, &up);
	scale_vector3d(global_down3d, 1000.0f, &down);
	ai_point_get_position(point, &position);

	real_point3d start = position;

	start.z += 0.1f;

	long ignored_object_index = NONE;
	long test_index = 0;

	do
	{
		editor_collision_test_vector(&position, &up, 0, ignored_object_index, &collision);

		if (collision.type != 1)
		{
			break;
		}

		ignored_object_index = collision.object_index;
	}
	while (collision.point.z <= start.z && test_index++ < MAXIMUM_CEILING_TESTS);

	if (test_index < MAXIMUM_CEILING_TESTS && collision.type != NONE && collision.point.z >= start.z)
	{
		start = collision.point;
		start.z = (start.z + position.z) * 0.5f;
	}
	else
	{
		start = position;
		start.z += MAXIMUM_CLEARANCE_ABOVE_FIRE_POINT;
	}

	if (editor_collision_test_vector(&start, &down, 0, NONE, &collision))
	{
		return position.z - collision.point.z;
	}

	return 0.0f;
}

long fire_point_picker::hit_test(long object_index, real_point3d const &origin, real_vector3d const &direction, real_point3d *hit_point, real *min_distsq) const
{
	m_hit_testing = true;

	long type = generic_scenario_object_picker_container::hit_test(object_index, origin, direction, hit_point, min_distsq);

	m_hit_testing = false;

	if (zone_can_be_edited(m_collection) && TEST_FLAG(editor_get_modifier_keys(), _fire_point_ground_modifier_bit))
	{
		firing_position_definition const *firing_position = (firing_position_definition const *)m_collection.get_element_direct_only_use_for_extreme_measures(object_index, &firing_positions_block);
		real height = firing_position_get_height_above_ground(&firing_position->position);

		if (!realcmp(height, 0.0f))
		{
			real_point3d ground_point;

			ai_point_get_position(&firing_position->position, &ground_point);
			ground_point.z -= height;

			real distance = fast_vector_intersection_with_sphere(&origin, &direction, &ground_point, FIRE_POINT_GROUND_MARKER_SIZE);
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

bool fire_point_picker::get_render_sphere(long object_index, real_point3d *position, real *radius) const
{
	if (m_collection.position_from_index(object_index, position))
	{
		firing_position_ref ref;
		real_vector3d normal;

		tag_block_interface *block = m_collection.get_block();

		ref.firing_position_index = (short)object_index;
		ref.source_index = (short)block->resolve_element_index(&zone_block);

		if (!firing_position_get_normal(ref, &normal))
		{
			normal = *global_up3d;
		}

		point_from_line3d(position, &normal, FIRE_POINT_MARKER_HEIGHT, position);

		firing_position_definition const *firing_position = (firing_position_definition const *)m_collection.get_element_direct_only_use_for_extreme_measures(object_index, &firing_positions_block);
		real height = firing_position_get_height_above_ground(&firing_position->position);

		if (!m_hit_testing && TEST_FLAG(editor_get_modifier_keys(), _fire_point_ground_modifier_bit) && !realcmp(height, 0.0f))
		{
			real half_height = height * 0.5f;

			position->z -= half_height;
			*radius = half_height + FIRE_POINT_MARKER_SIZE;
		}
		else
		{
			*radius = FIRE_POINT_MARKER_SIZE;
		}

		return true;
	}

	return false;
}


void fire_point_picker::render_object(long object_index, real_point3d const &camera_position, long selected_type, bool selected, bool highlighted) const
{
	firing_position_definition const *firing_position = (firing_position_definition const *)m_collection.get_element_direct_only_use_for_extreme_measures(object_index, &firing_positions_block);

	render_firing_position_internal(object_index, firing_position, m_collection.resolve_block_reference(&areas_block), NULL, m_collection.get_movement_flags(object_index), selected_type, highlighted, selected);

	if (zone_can_be_edited(m_collection))
	{
		real_quaternion default_orientation;
		real_point3d world_position;

		set_real_quaternion(&default_orientation, 0.0f, 0.0f, 0.0f, 1.0f);
		ai_point_get_position(&firing_position->position, &world_position);
		render_simple_marker(world_position, default_orientation, FIRE_POINT_MARKER_SIZE, camera_position, m_collection.get_movement_flags(object_index) & ~FLAG(_generic_object_picker_free_move), selected_type, selected, highlighted);

		bool ground_selected = selected_type == generic_scenario_object_picker_container::get_picker_count();

		if (TEST_FLAG(editor_get_modifier_keys(), _fire_point_ground_modifier_bit) || ground_selected)
		{
			real height = firing_position_get_height_above_ground(&firing_position->position);
			real_point3d ground_point = world_position;

			ground_point.z -= height;
			render_simple_marker(ground_point, *global_identity_quaternion, FIRE_POINT_MARKER_SIZE, camera_position, FLAG(_generic_object_picker_free_move), selected_type - generic_scenario_object_picker_container::get_picker_count(), selected, highlighted);
		}
	}
}

void c_fire_point_ground_task::initialize(create_tool_interface *tool, point2d const &point)
{
	generic_free_move_task::initialize(tool, point);

	bit_vector const &items = tool->get_selected_items();
	scenario_object_collection &collection = m_collection;
	long height_index;

	m_heights.resize(items.set_flag_count());

	long index;

	for (index = items.first_set_flag(), height_index = 0; index != NONE; index = items.next_set_flag(index), height_index++)
	{
		firing_position_definition const *firing_position = (firing_position_definition const *)collection.get_element_direct_only_use_for_extreme_measures(index, &firing_positions_block);

		m_heights.element(height_index) = firing_position_get_height_above_ground(&firing_position->position);
	}
}

fire_point_picker::fire_point_picker(scenario_object_collection &collection) :
	generic_scenario_object_picker_container(collection, true),
	m_ground_task(collection),
	m_hit_testing(false)
{
}
