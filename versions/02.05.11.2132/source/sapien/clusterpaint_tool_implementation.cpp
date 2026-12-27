/* ---------- headers */

#include "stdafx.h"
#include "sapien/clusterpaint_tool_implementation.h"

#include "math/real_math.h"
#include "sapien/cluster_palette_index_helper.h"
#include "sapien/clusterpaint_tool_handler.h"
#include "sapien/editor.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/editor_save.h"
#include "sapien/editor_windows.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- code */

void clusterpaint_tool_implementation::activate()
{
	clusterpaint_tool_initialize();
	reset_cluster_palette_box(m_palette_index, m_palette);
}

void clusterpaint_tool_implementation::deactivate()
{
	clusterpaint_tool_dispose();
}

void clusterpaint_tool_implementation::render()
{
	if (m_palette_index_helper)
	{
		long cluster_index = scenario_cluster_index_from_leaf_index(scenario_leaf_index_from_point(&editor_render_camera.position));

		if (cluster_index != NONE)
		{
			m_palette_index_helper->render(global_structure_bsp_get(), cluster_index);
		}
	}
}

void clusterpaint_tool_implementation::reset()
{
	reset_cluster_palette_box(m_palette_index, m_palette);
}

void clusterpaint_tool_implementation::on_key_down(int key)
{
	switch (key)
	{
	case 'E':
		if (m_palette_index_helper)
		{
			long cluster_index = scenario_cluster_index_from_leaf_index(scenario_leaf_index_from_point(&editor_render_camera.position));

			if (cluster_index != NONE)
			{
				structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->clusters, cluster_index, structure_cluster);

				update_clusterpaint_options(true);
				hack_palette_index = m_palette_index_helper->get_index(cluster) + 1;
				update_clusterpaint_options(false);
			}
		}
		break;

	case VK_SPACE:
		if (m_palette_index_helper)
		{
			if (editor_is_key_down(VK_SHIFT) && editor_is_key_down(VK_CONTROL))
			{
				structure_bsp *structure = global_structure_bsp_get();
				long cluster_index;

				update_clusterpaint_options(true);

				for (cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
				{
					structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);

					if (m_palette_index_helper->get_index(cluster) == NONE)
					{
						m_palette_index_helper->set_index(cluster, hack_palette_index - 1);
					}
				}

				editor_set_modified(NONE, true);
				global_editor_facade->update_views(NULL, NULL, NULL);
			}
			else
			{
				long cluster_index = scenario_cluster_index_from_leaf_index(scenario_leaf_index_from_point(&editor_render_camera.position));

				if (cluster_index != NONE)
				{
					structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->clusters, cluster_index, structure_cluster);

					update_clusterpaint_options(true);
					m_palette_index_helper->set_index(cluster, hack_palette_index - 1);
					editor_set_modified(editor_get_structure_bsp_index(), true);
					global_editor_facade->update_views(NULL, NULL, NULL);
				}
			}
		}
		break;
	}
}

void clusterpaint_tool_implementation::set_data(long palette_index, tag_block_interface *palette, cluster_palette_index_helper *palette_index_helper)
{
	m_palette_index = palette_index;
	m_palette = palette;
	m_palette_index_helper = palette_index_helper;
}

void clusterpaint_tool_implementation::on_kill_focus()
{
}

void clusterpaint_tool_implementation::update(bit_vector const &invalid_items)
{
}

void clusterpaint_tool_implementation::on_new_item(new_item_transaction const &transaction)
{
}

void clusterpaint_tool_implementation::on_delete_selected_items(delete_item_transaction const &transaction)
{
}

void clusterpaint_tool_implementation::on_set_selection(select_item_transaction const &transaction)
{
}

void clusterpaint_tool_implementation::on_activate_selection(select_item_transaction const &transaction)
{
}

void clusterpaint_tool_implementation::on_left_button_down(point2d const &point)
{
}

void clusterpaint_tool_implementation::on_left_button_up(point2d const &point)
{
}

void clusterpaint_tool_implementation::on_right_button_down(point2d const &point)
{
}

void clusterpaint_tool_implementation::on_right_button_up(point2d const &point)
{
}

void clusterpaint_tool_implementation::on_mouse_move(point2d const &point)
{
}
