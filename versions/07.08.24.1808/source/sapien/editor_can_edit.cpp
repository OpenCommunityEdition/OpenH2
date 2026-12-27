/* ---------- headers */

#include "stdafx.h"
#include "sapien/editor_can_edit.h"

#include "cseries/cseries.h"
#include "sapien/tag_block_interface.h"
#include "scenario/scenario.h"
#include "scenario/scenario_resource_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\editor_can_edit.cpp"

/* ---------- globals */

extern tag_block_definition scenario_object_names_block;

/* read by main_game_change_immediate; the name is ours */
extern bool main_game_show_load_failure;

static bool exit_requested;

/* ---------- code */

bool editor_exit_requested(void)
{
	return exit_requested;
}

void editor_set_exit_requested(bool requested)
{
	exit_requested = requested;
	main_game_show_load_failure = !requested;
}

bool editor_can_edit_block(long tag_index, tag_block_interface const *block_interface)
{
	match_line_base(18);

	match_assert(THIS_FILE, __LINE__Var + 1, block_interface);

	tag_block_definition const *definition = block_interface->get_definition();
	bool result = true;

	if (tag_index != NONE)
	{
		unsigned long group_tag = tag_get_group_tag(tag_index);
		bool block_in_resource;

		switch (group_tag)
		{
		case SCENARIO_GROUP_TAG:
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
		case STRUCTURE_BSP_TAG:
			result = false;
			break;
		default:
			result = !tag_file_read_only(tag_get_group_tag(tag_index), tag_get_name(tag_index));
			break;
		}
	}
	else
	{
		result = false;
	}

	return result;
}
