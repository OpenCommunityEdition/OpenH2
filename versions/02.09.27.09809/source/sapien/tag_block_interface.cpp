/* ---------- headers */

#include "stdafx.h"
#include "sapien/tag_block_interface.h"

#include "sapien/editor_can_edit.h"
#include "math/real_math.h"
#include "tag_files/tag_group_editing.h"
#include "toolbox/tag_helpers.h"

/* ---------- constants */

#define THIS_FILE ".\\tag_block_interface.cpp"

/* ---------- code */

long tag_block_interface::get_block_index(long index, tag_block_definition const *definition)
{
	void *element = get_element(index);
	tag_field const *fields = get_fields();
	c_tag_field_scanner scanner(fields, element);

	scanner.add_scan_type(_field_char_block_index);
	scanner.add_scan_type(_field_char_block_index_custom_search);
	scanner.add_scan_type(_field_short_block_index);
	scanner.add_scan_type(_field_short_block_index_custom_search);
	scanner.add_scan_type(_field_long_block_index);
	scanner.add_scan_type(_field_long_block_index_custom_search);

	long block_index = NONE;

	while (scanner.next())
	{
		if (tag_field_matches_block_definition(scanner.field(), definition))
		{
			block_index = tag_field_get_block_index(scanner.field(), scanner.address());
			break;
		}
	}

	return block_index;
}

bool tag_block_interface::set_block_index(long index, tag_block_definition const *definition, long block_index)
{
	void *element = get_element(index);
	tag_field const *fields = get_fields();
	c_tag_field_scanner scanner(fields, element);

	scanner.add_scan_type(_field_char_block_index);
	scanner.add_scan_type(_field_char_block_index_custom_search);
	scanner.add_scan_type(_field_short_block_index);
	scanner.add_scan_type(_field_short_block_index_custom_search);
	scanner.add_scan_type(_field_long_block_index);
	scanner.add_scan_type(_field_long_block_index_custom_search);

	bool found_index = false;

	while (scanner.next())
	{
		if (tag_field_matches_block_definition(scanner.field(), definition))
		{
			tag_field_set_block_index(scanner.field(), const_cast<void *>(scanner.address()), block_index);
			found_index = true;
			break;
		}
	}

	return found_index;
}

tag_block_interface *tag_block_interface::resolve_block_reference(tag_block_definition const *definition)
{
	tag_block_interface *block;

	for (block = get_child_block_interface(); block && block->get_definition() != definition; block = block->get_sibling_block_interface())
	{
	}

	if (!block)
	{
		block = resolve_block_reference_on_failure(definition);

		if (!block && get_parent())
		{
			block = get_parent()->resolve_block_reference(definition);
		}
	}

	return block;
}

tag_block_interface *tag_block_interface::resolve_element_reference(tag_block_definition const *definition)
{
	tag_block_interface *block;

	for (block = this; block && block->get_definition() != definition; block = block->get_sibling_block_interface())
	{
	}

	if (!block && get_parent())
	{
		block = get_parent()->resolve_element_reference(definition);
	}

	return block;
}

void tag_block_interface::remove_block_references(tag_block *block, bit_vector const &elements)
{
	get_root_block()->remove_block_references(block, elements);
}

bool tag_block_interface::reorder_block_references(tag_block *block, long const *old_index_to_new_index_map, long count)
{
	return get_root_block()->reorder_block_references(block, old_index_to_new_index_map, count);
}

tag_block_interface *tag_block_interface::get_root_block() const
{
	return get_parent()->get_root_block();
}

long tag_block_interface::get_tag_index() const
{
	return get_parent()->get_tag_index();
}

bool tag_block_interface::can_edit() const
{
	return editor_can_edit_block(get_tag_index(), this);
}

tag_block_interface *tag_block_interface::resolve_block_reference_on_failure(tag_block_definition const *definition)
{
	return NULL;
}

long tag_block_interface::resolve_element_index(tag_block_definition const *referenced_block_definition)
{
	long element_index = NONE;
	tag_block_interface *element_interface = resolve_element_reference(referenced_block_definition);

	if (element_interface)
	{
		tag_block_interface *block_interface = resolve_block_reference(referenced_block_definition);

		if (block_interface && element_interface->get_definition() == block_interface->get_definition())
		{
			char const *element = (char const *)element_interface->get_element(0);
			long element_offset = element - (char const *)block_interface->get_element(0);

			match_assert(THIS_FILE, 149, (element_offset % referenced_block_definition->current_field_set->element_size)== 0);

			element_index = element_offset / referenced_block_definition->current_field_set->element_size;
		}
	}

	return element_index;
}
