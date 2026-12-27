/* ---------- headers */

#include "stdafx.h"
#include "sapien/firing_position_field_extractor.h"

/* ---------- code */

bool c_firing_position_field_extractor::can_edit()
{
	return block_field_extractor::can_edit();
}

c_firing_position_field_extractor_factory::c_firing_position_field_extractor_factory(unsigned long active_commands, long block_offset, block_element_initialize_function initialize_function, block_element_name_function name_function) :
	block_field_extractor_factory(active_commands, block_offset, initialize_function, name_function)
{
}

block_field_extractor *c_firing_position_field_extractor_factory::create(field_information_extractor *parent)
{
	initialize_block_data(parent);

	c_firing_position_field_extractor *extractor = new c_firing_position_field_extractor(parent, active_commands, block_offset, block_data);

	if (parent)
	{
		parent->add_child_info(extractor);
	}

	return extractor;
}
