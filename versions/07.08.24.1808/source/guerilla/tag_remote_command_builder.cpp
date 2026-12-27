/* ---------- headers */

#include "stdafx.h"
#include "guerilla/tag_remote_command_builder.h"
#include "guerilla/tag_information.h"
#include "toolbox/tag_helpers.h"

/* ---------- constants */

#undef THIS_FILE
#define THIS_FILE ".\\tag_remote_command_builder.cpp"

/* ---------- code */

/* Adds up where the element of a block is, from the block to the root of the tag. False if a block on the way has no current element. */
static bool tag_remote_command_add_block_offset(block_information* block_info, s_tag_remote_update_command* out_update_command)
{
	bool success = true;

	if (block_info)
	{
		block_information* parent_info = block_info->get_parent_field();
		long parent_element_index = parent_info ? parent_info->get_element() : 0;

		if (parent_element_index != NONE)
		{
			tag_block* parent_block = block_info->get_parent_block();
			tag_block* current_block = block_info->get_block();

			match_assert(THIS_FILE, 24, parent_block);
			match_assert(THIS_FILE, 26, parent_block->definition);
			match_assert(THIS_FILE, 27, parent_block->definition->current_field_set);
			match_assert(THIS_FILE, 28, parent_block->definition->current_field_set->field_ptr);
			match_assert(THIS_FILE, 29, current_block);

			void* parent_element = tag_block_get_element(parent_block, parent_element_index);
			c_tag_field_scanner block_scanner(parent_block->definition->current_field_set->field_ptr, parent_element);

			block_scanner.add_scan_type(_field_block);
			out_update_command->offset += tag_block_get_max_element_size(parent_block->definition) * parent_element_index;

			while (block_scanner.next() && block_scanner.address() != current_block)
			{
				tag_block_definition const* definition = static_cast<tag_block_definition const*>(block_scanner.definition());

				out_update_command->offset += tag_block_get_max_element_size(definition) * definition->maximum_element_count;
			}

			match_assert(THIS_FILE, 43, block_scanner.address()==current_block);
		}

		success = parent_element_index != NONE && tag_remote_command_add_block_offset(parent_info, out_update_command);
	}

	return success;
}

bool tag_remote_command_build_update(field_information* source_field, s_tag_remote_update_command* out_update_command)
{
	match_assert(THIS_FILE, 57, source_field);
	match_assert(THIS_FILE, 58, source_field->field);
	match_assert(THIS_FILE, 59, source_field->field->type!=_field_block);
	match_assert(THIS_FILE, 60, out_update_command);

	bool success = false;

	csmemset(out_update_command, 0, sizeof(*out_update_command));

	if (source_field->field->type != _field_data && source_field->field->type != _field_tag_reference)
	{
		block_information* parent_info = source_field->get_parent_field();

		success = tag_remote_command_add_block_offset(parent_info, out_update_command);

		if (success)
		{
			csstrnzcpy(out_update_command->tag_name, source_field->tag_info->get_name(), sizeof(out_update_command->tag_name));
			out_update_command->group_tag = source_field->tag_info->get_group_tag();
			out_update_command->element_index = parent_info ? parent_info->get_element() : 0;

			s_tag_remote_update_field* field = &out_update_command->field;

			field->offset = source_field->parent_element_offset();
			csstrnzcpy(field->name, source_field->field->name, sizeof(field->name));
			field->type = source_field->field->type;
		}
	}

	return success && out_update_command->element_index != NONE;
}

__int64 tag_remote_command_get_block_offset(block_information* block_info)
{
	__int64 offset = 0;

	if (block_info)
	{
		tag_block* current_block = block_info->get_block();
		long element_index = block_info->get_element();

		match_assert(THIS_FILE, 100, element_index!=NONE);

		offset = element_index * tag_block_get_max_element_size(current_block->definition);

		block_information* parent_info = block_info->get_parent_field();
		tag_block* parent_block = block_info->get_parent_block();
		long parent_element_index = parent_info ? parent_info->get_element() : 0;

		offset += parent_block->definition->current_field_set->element_size + tag_remote_command_get_block_offset(parent_info);

		void* parent_element = tag_block_get_element(parent_block, parent_element_index);
		c_tag_field_scanner block_scanner(parent_block->definition->current_field_set->field_ptr, parent_element);

		block_scanner.add_scan_type(_field_block);

		while (block_scanner.next() && block_scanner.address() != current_block)
		{
			tag_block_definition const* definition = static_cast<tag_block_definition const*>(block_scanner.definition());

			offset += tag_block_get_max_element_size(definition) * definition->maximum_element_count;
		}

		match_assert(THIS_FILE, 121, block_scanner.address()==current_block);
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
