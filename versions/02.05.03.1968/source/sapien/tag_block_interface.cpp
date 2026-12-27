/* ---------- headers */

#include "stdafx.h"
#include "sapien/tag_block_interface.h"

#include "sapien/editor_can_edit.h"
#include "math/real_math.h"

/* ---------- code */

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
	return editor_can_edit_block(get_tag_index(), get_definition());
}

tag_block_interface *tag_block_interface::resolve_block_reference_on_failure(tag_block_definition const *definition)
{
	return NULL;
}
