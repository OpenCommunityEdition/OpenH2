/* Reconstructed. No code of this file is left in sapien.exe: nothing used the class any more, so the linker dropped it. The link map names the file
	for the run-time type information of node_information_helper, so it had a class derived from that one. What it did is a guess, after
	scenario_object_node_helper.cpp: clusterpaint_tool_interface::set_data has no other caller, and new_hierarchy_items.cpp still has a map from
	cluster_palette_index_helper to node_information_helper. */

/* ---------- headers */

#include "stdafx.h"
#include "sapien/cluster_palette_node_helper.h"
#include "sapien/assert_cast.h"
#include "sapien/clusterpaint_tool_interface.h"
#include "sapien/field_information_extractor.h"
#include "sapien/node_information_facade.h"
#include "sapien/tag_block_interface.h"

/* ---------- code */

cluster_palette_node_helper::cluster_palette_node_helper(cluster_palette_index_helper *palette_index_helper) :
	palette_index_helper(palette_index_helper)
{
}

void cluster_palette_node_helper::reset(node_information_facade *facade)
{
	clusterpaint_tool_interface *clusterpaint_tool = facade->get_user_interface() ? assert_cast<clusterpaint_tool_interface *>(facade->get_user_interface()) : NULL;

	if (clusterpaint_tool)
	{
		clusterpaint_tool->set_data(0, facade->get_field_extractor()->get_tag_block(), palette_index_helper);
	}
}

void cluster_palette_node_helper::activate(node_information_facade *facade)
{
	reset(facade);
}
