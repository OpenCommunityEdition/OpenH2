/* ---------- headers */

#include "stdafx.h"
#include "sapien/block_element_field_extractor.h"
#include "sapien/assert_cast.h"
#include "sapien/bit_vector.h"
#include "sapien/block_field_extractor.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\block_element_field_extractor.cpp"

/* ---------- prototypes */

/* in editor_save.cpp, which keeps the sizes it has calculated */
__int64 editor_get_max_element_size(tag_block_definition const *definition);

/* ---------- code */

tag_field const *block_element_field_extractor::get_fields()
{
	return block_interface.get_fields();
}

void *block_element_field_extractor::get_address()
{
	match_line_base(25);

	match_assert(THIS_FILE, __LINE__Var + 1, block_index!=NONE);

	return block_interface.get_element(0);
}

void block_element_field_extractor::get_name(wchar_t *buffer, long buffer_size)
{
	match_line_base(33);

	match_assert(THIS_FILE, __LINE__Var + 1, block_index!=NONE);

	block_interface.get_element_name(0, buffer, buffer_size);
}

tag_block_interface *block_element_field_extractor::resolve_block_reference(tag_block_definition const *definition)
{
	match_line_base(42);

	match_assert(THIS_FILE, __LINE__Var + 1, block_index!=NONE);

	return block_interface.resolve_block_reference(definition);
}

tag_block_interface *block_element_field_extractor::get_tag_block()
{
	match_line_base(48);

	match_assert(THIS_FILE, __LINE__Var + 1, block_index!=NONE);

	return &block_interface;
}

__int64 block_element_field_extractor::get_tag_offset()
{
	match_line_base(54);

	match_assert(THIS_FILE, __LINE__Var + 1, block_index!=NONE);

	return get_parent()->get_tag_offset() + block_index * editor_get_max_element_size(block_interface.get_definition());
}

void block_element_field_extractor::set_index(long index)
{
	block_index = index;
	block_interface.reset_index(block_index);
}

long block_element_field_extractor::get_index() const
{
	match_line_base(69);

	match_assert(THIS_FILE, __LINE__Var + 1, block_index!=NONE);

	return block_index;
}

void block_element_field_extractor::initialize_for_new_map()
{
}

void block_element_field_extractor::reset()
{
	if (block_index >= 0 && block_index < assert_cast<block_field_extractor_base *>(parent)->get_count())
	{
		field_extractor_base::reset();
	}
}

void block_element_field_extractor::dispose_from_old_map()
{
	block_index = NONE;
}

void block_element_field_extractor::update(tag_field const *field, void const *address, c_selection_updater const &updater, bit_vector const &selected_items)
{
	match_line_base(101);

	field_extractor_base::update(field, address, updater, selected_items);

	match_assert(THIS_FILE, __LINE__Var + 4, selected_items.size()==1);
	match_assert(THIS_FILE, __LINE__Var + 5, selected_items.get_flag(0));
}

bool block_element_field_extractor::can_edit()
{
	return get_parent()->can_edit();
}

block_element_field_extractor::block_element_field_extractor(field_information_extractor *parent, long block_index) :
	field_extractor_base(parent),
	block_index(block_index),
	block_interface(parent->get_tag_block())
{
	block_interface.reset_index(this->block_index);
}

block_element_field_extractor_factory::block_element_field_extractor_factory() :
	next_block_index(NONE)
{
}

field_information_extractor *block_element_field_extractor_factory::create(field_information_extractor *parent)
{
	match_line_base(129);

	match_assert(THIS_FILE, __LINE__Var + 1, next_block_index!=NONE);

	block_element_field_extractor *extractor = new block_element_field_extractor(parent, next_block_index);

	if (parent)
	{
		parent->add_child_info(extractor);
	}

	next_block_index = NONE;

	return extractor;
}

void block_element_field_extractor_factory::set_next_created_index(long block_index)
{
	next_block_index = block_index;
}
