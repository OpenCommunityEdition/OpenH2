/* ---------- headers */

#include "stdafx.h"
#include "sapien/fire_point_picker.h"

#include "ai/ai_scenario_definitions.h"
#include "ai/firing_positions.h"
#include "math/real_math.h"
#include "sapien/scenario_object_collection.h"
#include "sapien/simple_marker_renderer.h"

/* ---------- constants */

#define THIS_FILE "fire_point_picker.cpp"

#define FIRE_POINT_MARKER_SIZE 0.25f
#define FIRE_POINT_MARKER_HEIGHT 0.05f

enum
{
	NUMBER_OF_FIRE_POINT_BASE_COLORS = 16
};

/* ---------- globals */

static real_rgb_color fire_point_base_colors[NUMBER_OF_FIRE_POINT_BASE_COLORS] =
{
	{ 1.0f, 0.0f, 0.0f },
	{ 0.0f, 1.0f, 0.0f },
	{ 0.0f, 0.0f, 1.0f },
	{ 1.0f, 1.0f, 0.0f },
	{ 1.0f, 0.0f, 1.0f },
	{ 0.0f, 1.0f, 1.0f },
	{ 1.0f, 0.5f, 0.0f },
	{ 0.0f, 1.0f, 0.5f },
	{ 0.5f, 0.0f, 1.0f },
	{ 1.0f, 1.0f, 0.5f },
	{ 1.0f, 0.5f, 1.0f },
	{ 0.5f, 1.0f, 1.0f },
	{ 1.0f, 0.25f, 0.5f },
	{ 0.5f, 1.0f, 0.25f },
	{ 0.25f, 0.5f, 1.0f },
	{ 1.0f, 0.25f, 0.75f }
};

bool render_marker_info;

/* ---------- code */

/* Firing positions of one area have the same color; from the seventeenth area on the colors repeat, darker. */
void fire_position_get_base_color(firing_position_definition *firing_position, real_rgb_color *color)
{
	match_assert(THIS_FILE, 38, color);

	*color = fire_point_base_colors[firing_position->area_index & (NUMBER_OF_FIRE_POINT_BASE_COLORS - 1)];

	if (firing_position->area_index > NUMBER_OF_FIRE_POINT_BASE_COLORS - 1)
	{
		color->red *= 0.5f;
		color->green *= 0.5f;
		color->blue *= 0.5f;
	}
}

fire_point_picker::fire_point_picker(scenario_object_collection &collection) :
	generic_scenario_object_picker_container(collection)
{
}

void fire_point_picker::get_render_sphere(long index, real_point3d *position, real *radius) const
{
	match_assert(THIS_FILE, 59, position);
	match_assert(THIS_FILE, 60, radius);

	collection.position_from_index(index, position);
	position->z += FIRE_POINT_MARKER_HEIGHT;
	*radius = FIRE_POINT_MARKER_SIZE;
}

void fire_point_picker::render_object(long index, const real_point3d &camera_position, long selected_type, bool selected, bool highlighted) const
{
	real_point3d world_position;
	firing_position_definition *firing_position;
	real_rgb_color color;
	unsigned long movement_flags;

	collection.position_from_index(index, &world_position);
	world_position.z += FIRE_POINT_MARKER_HEIGHT;
	firing_position = (firing_position_definition *)collection.get_element_direct_only_use_for_extreme_measures(index, &firing_positions_block);
	fire_position_get_base_color(firing_position, &color);
	movement_flags = collection.get_movement_flags(index) & ~FLAG(_generic_object_picker_free_move);

	if (movement_flags)
	{
		real_quaternion default_orientation;

		set_real_quaternion(&default_orientation, 0.0f, 0.0f, 0.0f, 1.0f);
		render_simple_marker(world_position, default_orientation, FIRE_POINT_MARKER_SIZE, camera_position, movement_flags, selected_type, selected, highlighted);
		render_debug_quad(&world_position, &color, (selected_type == NONE || selected_type == _generic_object_picker_free_move) && highlighted, (selected_type == NONE || selected_type == _generic_object_picker_free_move) && selected, FIRE_POINT_MARKER_SIZE);
	}
	else
	{
		render_debug_quad(&world_position, &color, highlighted, selected, FIRE_POINT_MARKER_SIZE);
	}
}
