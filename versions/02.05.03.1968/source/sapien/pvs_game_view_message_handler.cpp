/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries_windows.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "sapien/editor.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/field_information_extractor.h"
#include "sapien/game_view_message.h"
#include "sapien/structure_cluster_renderer.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"

/* ---------- constants */

enum
{
	PVS_DEBUG_NODE_TAG = 'pvs!'
};

/* ---------- classes */

/* Shows which clusters are potentially visible from the cluster below the cursor: the space bar chooses it. */
class c_pvs_debug_game_view_message_handler : public self_registered_game_view_message_handler
{
private:
	virtual bool can_handle_type(game_view_message_descriptor const &descriptor)
	{
		descriptor.field_extractor->get_fields();
		selected_cluster_index = NONE;

		return global_editor_facade->get_current_node_tag() == PVS_DEBUG_NODE_TAG;
	}

	virtual void process_post(game_view_message const &message)
	{
		long cluster_index = scenario_cluster_index_from_leaf_index(scenario_leaf_index_from_point(&message.ray_origin));

		switch (message.type)
		{
		case _game_view_message_right_button_down:
			selected_cluster_index = NONE;
			break;

		case _game_view_message_key_down:
			if (message.key == VK_SPACE)
			{
				selected_cluster_index = cluster_index;
			}
			break;

		case _game_view_message_render:
			render(message, NONE);
			break;
		}
	}

	virtual void cleanup_handler()
	{
		reset_all_cluster_colors();
	}

	void render(game_view_message const &message, long cluster_index);

	long selected_cluster_index;
};

/* ---------- globals */

static c_pvs_debug_game_view_message_handler global_pvs_debug_game_view_message_handler;

/* ---------- code */

inline void c_pvs_debug_game_view_message_handler::render(game_view_message const &message, long cluster_index)
{
	long cluster_count = global_structure_bsp_get()->clusters.count;
	array_template<real_rgb_color> colors;
	array_template<real> alphas;
	real alpha;

	colors.resize_fill(cluster_count, 0);
	alphas.resize_fill(cluster_count, 0);

	if (selected_cluster_index != NONE)
	{
		alpha = 0.5f;
	}
	else
	{
		alpha = ((real)sin(system_milliseconds() * (_full_circle / 1000.0f)) + 1.0f) * 0.25f + 0.15f;
	}

	std::fill(alphas.begin(), alphas.end(), alpha);

	bit_vector visible_clusters(cluster_count);

	if (selected_cluster_index != NONE)
	{
		visible_clusters.set_bits_direct(structure_bsp_get_cluster_pvs(global_structure_bsp_get(), (short)selected_cluster_index), cluster_count);
	}
	else if (cluster_index != NONE)
	{
		visible_clusters.set_bits_direct(structure_bsp_get_cluster_pvs(global_structure_bsp_get(), (short)cluster_index), cluster_count);
	}
	else
	{
		visible_clusters.clear();
	}

	for (long index = 0; index < cluster_count; index++)
	{
		editor_get_palette_color(0, colors.get_element(index));

		if (visible_clusters.get_flag(index))
		{
			real_rgb_color const &color = colors.element(index);
			real scale = alphas.element(index);
			real_rgb_color scaled_color;
			real_rgb_color cluster_color;

			scaled_color.red = scale * color.red;
			scaled_color.green = scale * color.green;
			scaled_color.blue = scale * color.blue;

			cluster_color.red = scaled_color.red * 0.8f + 0.2f;
			cluster_color.green = scaled_color.green * 0.8f + 0.2f;
			cluster_color.blue = scaled_color.blue * 0.8f + 0.2f;

			set_cluster_color(index, cluster_color);
		}
		else
		{
			reset_cluster_color(index);
		}
	}

	render_cluster_data(visible_clusters, colors, alphas, true);
}
