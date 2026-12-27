/* ---------- headers */

#include "stdafx.h"
#include "sapien/tag_field_extractor.h"

#include "math/real_math.h"
#include "sapien/bit_vector.h"
#include "sapien/editor_can_edit.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\tag_field_extractor.cpp"

/* ---------- code */

tag_field_extractor::tag_field_extractor(field_information_extractor *parent, get_tag_index_proc tag_index_thunk, unsigned long group_tag) :
	field_extractor_base(parent),
	root_block(group_tag)
{
	match_line_base(11);

	get_tag_index_thunk = tag_index_thunk;
	match_assert(THIS_FILE, __LINE__Var + 5, get_tag_index_thunk);

	root_block.reset_tag_index(get_tag_index_thunk());
}

long tag_field_extractor::get_tag_index()
{
	return get_tag_index_thunk();
}

void tag_field_extractor::initialize_for_new_map()
{
	root_block.reset_tag_index(get_tag_index());
	field_extractor_base::initialize_for_new_map();
}

void tag_field_extractor::reset()
{
	long tag_index = get_tag_index();

	root_block.reset_tag_index(tag_index);

	if (tag_index == NONE)
	{
		return;
	}

	field_extractor_base::reset();
}

tag_field const *tag_field_extractor::get_fields()
{
	return root_block.get_fields();
}

void *tag_field_extractor::get_address()
{
	return root_block.get_element(0);
}

tag_block_interface *tag_field_extractor::resolve_block_reference(tag_block_definition const *definition)
{
	return root_block.resolve_block_reference(definition);
}

tag_block_interface *tag_field_extractor::get_tag_block()
{
	return &root_block;
}

__int64 tag_field_extractor::get_tag_offset()
{
	return 0;
}

void tag_field_extractor::set_selection(long index, bit_vector const &selected_items)
{
	match_line_base(86);
	match_assert(THIS_FILE, __LINE__Var + 1, selected_items.size()==1);
}

void tag_field_extractor::update(tag_field const *field, void const *address, c_selection_updater const &updater, bit_vector const &selected_items)
{
	match_line_base(95);

	field_extractor_base::update(field, address, updater, selected_items);

	match_assert(THIS_FILE, __LINE__Var + 4, selected_items.size()==1);
	match_assert(THIS_FILE, __LINE__Var + 5, 
selected_items.get_flag(0));
}

bool tag_field_extractor::can_edit()
{
	return editor_can_edit_block(get_tag_index_thunk(), get_tag_block());
}

tag_field_extractor_factory::tag_field_extractor_factory(get_tag_index_proc tag_index_thunk, unsigned long group_tag) :
	get_tag_index_thunk(tag_index_thunk),
	group_tag(group_tag)
{
}

field_information_extractor *tag_field_extractor_factory::create(field_information_extractor *parent)
{
	tag_field_extractor *extractor = new tag_field_extractor(parent, get_tag_index_thunk, group_tag);

	if (parent)
	{
		parent->add_child_info(extractor);
	}

	return extractor;
}
