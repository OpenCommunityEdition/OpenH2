/* ---------- headers */

#include "stdafx.h"

#include "math/real_math.h"
#include "physics/collisions.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/game_view_message.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"

/* ---------- constants */

enum
{
	LEAF_DEBUG_NODE_TAG = 'leaf'
};

/* ---------- classes */

/* Draws the leaf of the structure that a click or the space bar chooses; without one, the leaf below the cursor. */
class c_leaf_debug_game_view_message_handler : public self_registered_game_view_message_handler
{
private:
	virtual bool can_handle_type(game_view_message_descriptor const &descriptor);
	virtual void process_post(game_view_message const &message);
	virtual void cleanup_handler();

	void render(game_view_message const &message);

	long selected_leaf_index;
};

/* ---------- prototypes */

/* in leaf_map.cpp; its header has a structure that structure_bsp_definitions.h has, too */
void render_debug_leaf(leaf_map const *map, long leaf_index, bool draw_outline, bool draw_faces, bool draw_connection_outlines, bool draw_connection_faces);

long leaf_index_from_ray(real_point3d const *point, real_vector3d const *vector);

/* ---------- globals */

static c_leaf_debug_game_view_message_handler global_leaf_debug_game_view_message_handler;

/* ---------- code */

bool c_leaf_debug_game_view_message_handler::can_handle_type(game_view_message_descriptor const &descriptor)
{
	selected_leaf_index = NONE;

	return global_editor_facade->get_current_node_tag() == LEAF_DEBUG_NODE_TAG;
}

void c_leaf_debug_game_view_message_handler::cleanup_handler()
{
}

long leaf_index_from_ray(real_point3d const *point, real_vector3d const *vector)
{
	long leaf_index = NONE;
	collision_result result;

	if (collision_test_vector(FLAG(_collision_test_structure_bit) | FLAG(_collision_test_front_facing_surfaces_bit), point, vector, NONE, NONE, &result))
	{
		leaf_index = result.location.leaf_index;
	}

	return leaf_index;
}

void c_leaf_debug_game_view_message_handler::render(game_view_message const &message)
{
	long leaf_index = selected_leaf_index;

	if (leaf_index == NONE)
	{
		leaf_index = leaf_index_from_ray(&message.ray_origin, &message.ray_vector);
	}

	structure_bsp *bsp = global_structure_bsp_get();

	if (IN_RANGE(leaf_index, 0, bsp->leaf_map.leaves.count - 1))
	{
		render_debug_leaf(&bsp->leaf_map, leaf_index, true, true, false, false);
	}
}

void c_leaf_debug_game_view_message_handler::process_post(game_view_message const &message)
{
	switch (message.type)
	{
	case _game_view_message_left_button_down:
		selected_leaf_index = leaf_index_from_ray(&message.ray_origin, &message.ray_vector);
		break;

	case _game_view_message_render:
		render(message);
		break;

	case _game_view_message_key_down:
		if (message.key == VK_SPACE)
		{
			selected_leaf_index = scenario_leaf_index_from_point(&message.ray_origin);
		}
		break;

	case _game_view_message_right_button_down:
		selected_leaf_index = NONE;
		break;
	}
}
