/* ---------- headers */

#include "stdafx.h"
#include "sapien/single_element_block_interface.h"

/* ---------- constants */

#undef THIS_FILE
#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\single_element_block_interface.cpp"

/* ---------- code */

single_element_block_interface::single_element_block_interface(tag_block_interface *in_parent_block_interface) :
	parent_block_interface(in_parent_block_interface),
	element_index(NONE)
{
	match_line_base(5);
	match_assert(THIS_FILE, __LINE__Var + 4, in_parent_block_interface);
}

void single_element_block_interface::reset_index(long index)
{
	element_index = index;
	reset_default_blocks();
}

tag_block_definition const *single_element_block_interface::get_definition() const
{
	match_line_base(23);
	match_assert(THIS_FILE, __LINE__Var + 1, parent_block_interface);

	return parent_block_interface->get_definition();
}

tag_field const *single_element_block_interface::get_fields() const
{
	match_line_base(30);
	match_assert(THIS_FILE, __LINE__Var + 1, parent_block_interface);

	return parent_block_interface->get_fields();
}

void *single_element_block_interface::get_element_address_internal()
{
	match_line_base(37);
	match_assert(THIS_FILE, __LINE__Var + 1, parent_block_interface);

	return parent_block_interface->get_element(element_index);
}

long single_element_block_interface::get_element_index() const
{
	match_line_base(44);
	match_assert(THIS_FILE, __LINE__Var + 1, parent_block_interface);

	return element_index;
}

tag_block_interface *single_element_block_interface::get_parent() const
{
	match_line_base(51);
	match_assert(THIS_FILE, __LINE__Var + 1, parent_block_interface);

	return parent_block_interface;
}

void single_element_block_interface::get_element_name_internal(wchar_t *buffer, long buffer_size)
{
	match_line_base(59);
	match_assert(THIS_FILE, __LINE__Var + 1, parent_block_interface);

	parent_block_interface->get_element_name(element_index, buffer, buffer_size);
}

void single_element_block_interface::get_field_value_name_internal(tag_field const *field, long field_offset, wchar_t *buffer, long buffer_size)
{
	match_line_base(71);
	match_assert(THIS_FILE, __LINE__Var + 1, parent_block_interface);

	parent_block_interface->get_field_value_name(element_index, field, field_offset, buffer, buffer_size);
}
