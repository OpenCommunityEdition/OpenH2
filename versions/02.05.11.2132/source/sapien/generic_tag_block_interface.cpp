/* ---------- headers */

#include "stdafx.h"
#include "sapien/generic_tag_block_interface.h"

#include "sapien/bit_vector.h"
#include "tag_files/tag_groups.h"
#include "tool/tag_block_format_element.h"

/* ---------- constants */

#define THIS_FILE "generic_tag_block_interface.cpp"

/* ---------- prototypes/TAG_GROUPS.CPP */

long tag_block_duplicate_element(tag_block *block, long index);

/* ---------- code */

generic_tag_block_interface::generic_tag_block_interface(tag_block_interface *in_parent_block_interface) :
	parent_block_interface(in_parent_block_interface),
	sibling_block_interface(NULL),
	wrapped_block(NULL)
{
	match_assert(THIS_FILE, 14, in_parent_block_interface);

	in_parent_block_interface->add_child_block_interface(this);
}

generic_tag_block_interface::generic_tag_block_interface(tag_block_interface *in_parent_block_interface, dont_add_generic_block_to_parent) :
	parent_block_interface(in_parent_block_interface),
	sibling_block_interface(NULL),
	wrapped_block(NULL)
{
	match_assert(THIS_FILE, 25, in_parent_block_interface);
}

void generic_tag_block_interface::reset_block(tag_block *block)
{
	wrapped_block = block;
}

tag_block_definition const *generic_tag_block_interface::get_definition() const
{
	match_assert(THIS_FILE, 37, wrapped_block);

	return wrapped_block->definition;
}

tag_field const *generic_tag_block_interface::get_fields() const
{
	return get_definition()->current_field_set->field_ptr;
}

bool generic_tag_block_interface::is_physical_block() const
{
	match_assert(THIS_FILE, 51, wrapped_block);

	return true;
}

long generic_tag_block_interface::count() const
{
	match_assert(THIS_FILE, 58, wrapped_block);

	return wrapped_block->count;
}

bool generic_tag_block_interface::full() const
{
	match_assert(THIS_FILE, 66, wrapped_block);

	return wrapped_block->count == wrapped_block->definition->maximum_element_count;
}

void generic_tag_block_interface::set_element_name(long index, void (*set_name)(tag_block *block, void *element))
{
	set_name(wrapped_block, get_element(index));
}

void *generic_tag_block_interface::get_element(long index)
{
	match_assert(THIS_FILE, 83, wrapped_block);

	return tag_block_get_element(wrapped_block, index);
}

void generic_tag_block_interface::delete_elements(bit_vector const &elements)
{
	if (can_edit())
	{
		get_root_block()->remove_block_references(wrapped_block, elements);
	}
}

long generic_tag_block_interface::insert_element(long index)
{
	match_assert(THIS_FILE, 102, wrapped_block);

	return can_edit() ? tag_block_insert_element(wrapped_block, index) : NONE;
}

long generic_tag_block_interface::duplicate_element(long index)
{
	match_assert(THIS_FILE, 110, wrapped_block);

	return can_edit() ? tag_block_duplicate_element(wrapped_block, index) : NONE;
}

long generic_tag_block_interface::add_element()
{
	match_assert(THIS_FILE, 118, wrapped_block);

	return can_edit() ? tag_block_add_element(wrapped_block) : NONE;
}

bool generic_tag_block_interface::swap_elements(long first_index, long second_index)
{
	match_assert(THIS_FILE, 127, wrapped_block);

	return can_edit() && tag_block_swap_elements(wrapped_block, first_index, second_index);
}

bool generic_tag_block_interface::resize(long new_count)
{
	match_assert(THIS_FILE, 134, wrapped_block);

	return can_edit() && tag_block_resize(wrapped_block, new_count);
}

void generic_tag_block_interface::remove_block_references(tag_block *block, bit_vector const &elements)
{
	match_assert(THIS_FILE, 143, parent_block_interface);

	get_root_block()->remove_block_references(block, elements);
}

void generic_tag_block_interface::get_element_name(long index, char *name, long maximum_length) const
{
	format_block_element_name(get_tag_index(), wrapped_block, index, name, maximum_length);
}

bool generic_tag_block_interface::matches_real_block(tag_block const *real_block) const
{
	return !IsBadReadPtr(wrapped_block, sizeof(tag_block)) &&
		(real_block == wrapped_block ||
		(wrapped_block && real_block && real_block->definition == wrapped_block->definition && real_block->address == wrapped_block->address));
}

long generic_tag_block_interface::get_real_block_index(long index, tag_block const *real_block) const
{
	match_assert(THIS_FILE, 173, wrapped_block);
	match_warn(THIS_FILE, 175, matches_real_block(real_block));

	return matches_real_block(real_block) ? index : NONE;
}

tag_block_interface *generic_tag_block_interface::get_parent() const
{
	return parent_block_interface;
}

tag_block_interface *generic_tag_block_interface::resolve_block_reference(tag_block_definition const *definition)
{
	tag_block_interface *block = NULL;

	if (parent_block_interface)
	{
		block = parent_block_interface->resolve_block_reference(definition);
	}

	return block;
}

tag_block_interface *generic_tag_block_interface::resolve_element_reference(tag_block_definition const *definition)
{
	tag_block_interface *block = NULL;

	if (parent_block_interface)
	{
		block = parent_block_interface->resolve_element_reference(definition);
	}

	return block;
}

void generic_tag_block_interface::add_child_block_interface(tag_block_interface *child)
{
	match_vwarn(THIS_FILE, 217, false, NULL);
}

void generic_tag_block_interface::set_sibling_block_interface(tag_block_interface *sibling)
{
	match_warn(THIS_FILE, 225, !sibling_block_interface);

	sibling_block_interface = sibling;
}

tag_block_interface *generic_tag_block_interface::get_child_block_interface()
{
	return NULL;
}

tag_block_interface *generic_tag_block_interface::get_sibling_block_interface()
{
	return sibling_block_interface;
}
