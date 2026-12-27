/* ---------- headers */

#include "stdafx.h"
#include "guerilla/tag_remote_command_builder.h"
#include "guerilla/tag_information.h"
#include "toolbox/tag_helpers.h"

/* ---------- constants */

#define THIS_FILE ".\\tag_remote_command_builder.cpp"

/* ---------- code */

__int64 tag_remote_command_get_block_offset(block_information* block_info)
{
	__int64 offset = 0;

	if (block_info)
	{
		tag_block* current_block = block_info->get_block();
		long element_index = block_info->get_element();

		match_assert(THIS_FILE, 93, element_index!=NONE);

		offset = tag_block_get_max_element_size(current_block->definition) * element_index;

		block_information* parent_info = block_info->get_parent_field();
		tag_block* parent_block = block_info->get_parent_block();
		long parent_element_index = parent_info ? parent_info->get_element() : 0;

		offset += tag_remote_command_get_block_offset(parent_info) + parent_block->definition->current_field_set->element_size;

		c_tag_field_scanner block_scanner(parent_block->definition->current_field_set->field_ptr, tag_block_get_element(parent_block, parent_element_index));

		block_scanner.add_scan_type(_field_block);

		while (block_scanner.next() && block_scanner.address() != current_block)
		{
			tag_block_definition const* definition = static_cast<tag_block_definition const*>(block_scanner.definition());

			offset += tag_block_get_max_element_size(definition) * definition->maximum_element_count;
		}

		match_assert(THIS_FILE, 114, block_scanner.address()==current_block);
	}

	return offset;
}

__int64 tag_remote_command_get_field_offset(field_information* field_info)
{
	__int64 offset = NONE;

	if (field_info->address)
	{
		offset = tag_remote_command_get_block_offset(field_info->get_parent_field());
		offset += field_info->parent_element_offset();
	}

	return offset;
}
