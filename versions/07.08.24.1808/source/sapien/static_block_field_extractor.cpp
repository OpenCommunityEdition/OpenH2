/* ---------- headers */

#include "stdafx.h"
#include "sapien/static_block_field_extractor.h"

#include "math/real_math.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\static_block_field_extractor.cpp"

/* ---------- code */

static_block_field_extractor::static_block_field_extractor(field_information_extractor *parent, unsigned long active_commands, tag_block *block) :
	c_generic_block_field_extractor(parent, active_commands)
{
	match_line_base(7);
	match_assert(THIS_FILE, __LINE__Var + 3, block);

	m_block_interface.reset_block(block);
}

void static_block_field_extractor::initialize_new_element(long index, void *element)
{
}

tag_block_definition const *static_block_field_extractor::get_block_definition()
{
	return m_block_interface.get_definition();
}

__int64 static_block_field_extractor::get_tag_offset()
{
	return NONE;
}

static_block_field_extractor_factory::static_block_field_extractor_factory(unsigned long active_commands, tag_block *block) :
	active_commands(active_commands),
	block(block)
{
}

block_field_extractor_base *static_block_field_extractor_factory::create(field_information_extractor *parent)
{
	static_block_field_extractor *extractor = new static_block_field_extractor(parent, active_commands, block);

	if (parent)
	{
		parent->add_child_info(extractor);
	}

	return extractor;
}
