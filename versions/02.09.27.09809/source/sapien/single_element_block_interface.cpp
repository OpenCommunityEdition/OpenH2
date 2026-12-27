/* ---------- headers */

#include "stdafx.h"
#include "sapien/single_element_block_interface.h"

/* ---------- constants */

#undef THIS_FILE
#define THIS_FILE ".\\single_element_block_interface.cpp"

/* ---------- code */

single_element_block_interface::single_element_block_interface(tag_block_interface *in_parent_block_interface) :
	parent_block_interface(in_parent_block_interface),
	element_index(NONE)
{
	match_assert(THIS_FILE, 9, in_parent_block_interface);
}

void single_element_block_interface::reset_index(long index)
{
	element_index = index;
	reset_default_blocks();
}

tag_block_definition const *single_element_block_interface::get_definition() const
{
	match_assert(THIS_FILE, 24, parent_block_interface);

	return parent_block_interface->get_definition();
}

tag_field const *single_element_block_interface::get_fields() const
{
	match_assert(THIS_FILE, 31, parent_block_interface);

	return parent_block_interface->get_fields();
}

void *single_element_block_interface::get_element_address_internal()
{
	match_assert(THIS_FILE, 38, parent_block_interface);

	return parent_block_interface->get_element(element_index);
}

long single_element_block_interface::get_element_index() const
{
	match_assert(THIS_FILE, 45, parent_block_interface);

	return element_index;
}

tag_block_interface *single_element_block_interface::get_parent() const
{
	match_assert(THIS_FILE, 52, parent_block_interface);

	return parent_block_interface;
}

void single_element_block_interface::get_element_name_internal(char *buffer, long buffer_size)
{
	match_assert(THIS_FILE, 60, parent_block_interface);

	parent_block_interface->get_element_name(element_index, buffer, buffer_size);
}

void single_element_block_interface::get_field_value_name_internal(tag_field const *field, long field_offset, char *buffer, long buffer_size)
{
	match_assert(THIS_FILE, 72, parent_block_interface);

	parent_block_interface->get_field_value_name(element_index, field, field_offset, buffer, buffer_size);
}
