/* ---------- headers */

#include "stdafx.h"
#include "sapien/editor_can_edit.h"

#include "ai/cl_engine.h"
#include "cseries/cseries.h"
#include "sapien/tag_block_interface.h"
#include "scenario/scenario.h"
#include "scenario/scenario_resource_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE ".\\editor_can_edit.cpp"

/* ---------- globals */

extern tag_block_definition cs_point_block;
extern tag_block_definition cs_point_set_block;
extern tag_block_definition scenario_object_names_block;

/* ---------- code */

bool editor_can_edit_block(long tag_index, tag_block_interface const *block_interface)
{
	match_assert(THIS_FILE, 18, block_interface);

	tag_block_definition const *definition = block_interface->get_definition();
	bool result;

	if (tag_index == NONE)
	{
		result = false;
	}
	else
	{
		switch (tag_get_group_tag(tag_index))
		{
		case STRUCTURE_BSP_TAG:
			result = false;
			break;
		case SCENARIO_GROUP_TAG:
		{
			bool block_in_resource;

			result = scenario_block_writeable(tag_index, definition, &block_in_resource);

			if (!block_in_resource)
			{
				result = !tag_file_read_only(tag_get_group_tag(tag_index), tag_get_name(tag_index));
			}

			if (definition == &scenario_object_names_block)
			{
				result = true;
			}
			break;
		}
		default:
			result = !tag_file_read_only(tag_get_group_tag(tag_index), tag_get_name(tag_index));
			break;
		}
	}

	/* The points of a set that belongs to one structure can be edited only in that structure. */
	if (result && definition == &cs_point_block)
	{
		tag_block_interface *point_sets = const_cast<tag_block_interface *>(block_interface)->resolve_element_reference(&cs_point_set_block);

		if (point_sets)
		{
			cs_point_set const *point_set = (cs_point_set const *)point_sets->get_element(0);

			if (point_set->manual_bsp_index == NONE || point_set->manual_bsp_index == global_structure_bsp_index_get())
			{
				result = true;
			}
			else
			{
				result = false;
			}
		}
	}

	return result;
}
