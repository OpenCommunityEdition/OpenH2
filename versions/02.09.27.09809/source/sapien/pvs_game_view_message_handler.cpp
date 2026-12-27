/* ---------- headers */

#include "stdafx.h"

#include "math/real_math.h"
#include "sapien/editor.h"
#include "sapien/editor_facade_interface.h"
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

/* Shows a property of the cluster that the space bar chooses, by the color of the clusters that have it. */
class c_cluster_property_game_view_handler_base : public self_registered_game_view_message_handler
{
protected:
	virtual void process_post(game_view_message const &message)
	{
		switch (message.type)
		{
		case _game_view_message_right_button_down:
			selected_cluster_index = NONE;
			break;

		case _game_view_message_key_down:
			if (message.key == VK_SPACE)
			{
				selected_cluster_index = scenario_cluster_index_from_leaf_index(scenario_leaf_index_from_point(&message.ray_origin));
			}
			break;

		default:
			if (message.type == _game_view_message_render)
			{
				render(message);
			}
			break;
		}
	}

	virtual void cleanup_handler();
	virtual void get_clusters(bit_vector &clusters) = 0;

	void render(game_view_message const &message)
	{
		long cluster_count = global_structure_bsp_get()->clusters.count;
		array_template<real_rgb_color> cluster_colors;
		array_template<real> cluster_intensities;

		cluster_colors.resize_fill(cluster_count, 0);
		cluster_intensities.resize_fill(cluster_count, 0);
		std::fill(cluster_intensities.begin(), cluster_intensities.end(), 0.5f);

		bit_vector rendered_clusters(cluster_count);

		get_clusters(rendered_clusters);

		for (long index = 0; index < cluster_count; index++)
		{
			editor_get_palette_color(0, cluster_colors.get_element(index));

			if (rendered_clusters.get_flag(index))
			{
				real_rgb_color const &color = cluster_colors.element(index);
				real scale = cluster_intensities.element(index);
				real_rgb_color overlay_color;
				real_rgb_color output_color;

				overlay_color.red = scale * color.red;
				overlay_color.green = scale * color.green;
				overlay_color.blue = scale * color.blue;

				output_color.red = overlay_color.red * 0.8f + 0.2f;
				output_color.green = overlay_color.green * 0.8f + 0.2f;
				output_color.blue = overlay_color.blue * 0.8f + 0.2f;

				set_cluster_color(index, output_color);
			}
			else
			{
				reset_cluster_color(index);
			}
		}

		render_cluster_data(rendered_clusters, cluster_colors, cluster_intensities, true);
	}

	long selected_cluster_index;
};

/* Shows which clusters are potentially visible from the selected one. */
class c_pvs_debug_game_view_message_handler : public c_cluster_property_game_view_handler_base
{
private:
	virtual bool can_handle_type(game_view_message_descriptor const &descriptor);
	virtual void get_clusters(bit_vector &clusters);
};

/* ---------- globals */

static c_pvs_debug_game_view_message_handler global_pvs_debug_game_view_message_handler;

/* ---------- code */

void c_cluster_property_game_view_handler_base::cleanup_handler()
{
	reset_all_cluster_colors();
}

bool c_pvs_debug_game_view_message_handler::can_handle_type(game_view_message_descriptor const &descriptor)
{
	selected_cluster_index = NONE;

	return global_editor_facade->get_current_node_tag() == PVS_DEBUG_NODE_TAG;
}

void c_pvs_debug_game_view_message_handler::get_clusters(bit_vector &clusters)
{
	if (selected_cluster_index != NONE)
	{
		clusters.set_bits_direct(structure_bsp_get_cluster_pvs(global_structure_bsp_get(), (short)selected_cluster_index), global_structure_bsp_get()->clusters.count);
	}
	else
	{
		clusters.clear();
	}
}


