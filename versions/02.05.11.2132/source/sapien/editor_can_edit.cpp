/* ---------- headers */

#include "stdafx.h"
#include "sapien/editor_can_edit.h"

#include "math/real_math.h"
#include "scenario/scenario_definitions.h"
#include "scenario/scenario_resource_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "tag_files/tag_group_tags.h"

/* ---------- code */

bool editor_can_edit_block(long tag_index, tag_block_definition const *definition)
{
	bool result;

	switch (tag_get_group_tag(tag_index))
	{
	default:
		result = !tag_file_read_only(tag_get_group_tag(tag_index), tag_get_name(tag_index));
		break;
	case SCENARIO_GROUP_TAG:
	{
		bool block_in_resource;

		result = scenario_resource_can_edit_block_definition(tag_index, definition, &block_in_resource);

		if (!block_in_resource)
		{
			result = !tag_file_read_only(tag_get_group_tag(tag_index), tag_get_name(tag_index));
		}

		if (definition == &scenario_object_names_block || definition == &scenario_environment_object_block)
		{
			result = true;
		}
		break;
	}
	case STRUCTURE_BSP_TAG:
		result = false;
		break;
	}

	return result;
}
