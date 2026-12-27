/* ---------- headers */

#include "stdafx.h"
#include "sapien/firing_position_field_extractor.h"

#include "ai/zone.h"
#include "math/real_math.h"
#include "scenario/scenario.h"

/* ---------- constants */

/* zone_definition.flags */
enum
{
	_zone_flags_manual_bsp_index_bit = 0
};

/* ---------- globals */

extern tag_block_definition zone_block;

/* ---------- code */

bool c_firing_position_field_extractor::can_edit()
{
	zone_definition const *zone = (zone_definition const *)get_tag_block()->resolve_element_reference(&zone_block)->get_element(0);
	bool zone_is_active = !TEST_FLAG(zone->flags, _zone_flags_manual_bsp_index_bit) || zone->runtime_structure_bsp_reference_index == global_structure_bsp_index_get();

	return block_field_extractor::can_edit() && zone_is_active;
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
