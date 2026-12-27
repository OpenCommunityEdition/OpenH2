#ifndef __FIRING_POSITION_FIELD_EXTRACTOR_H__
#define __FIRING_POSITION_FIELD_EXTRACTOR_H__
#pragma once

/* ---------- headers */

#include "sapien/block_field_extractor.h"

/* ---------- types */

/* The firing positions of a zone, which can be edited only while the structure bsp of the zone is active. */
class c_firing_position_field_extractor : public block_field_extractor
{
public:
	c_firing_position_field_extractor(field_information_extractor *parent, unsigned long active_commands, long block_offset, block_constant_data const &block_data) :
		block_field_extractor(parent, active_commands, block_offset, block_data)
	{
	}

	virtual bool can_edit();
};

class c_firing_position_field_extractor_factory : public block_field_extractor_factory
{
public:
	c_firing_position_field_extractor_factory(unsigned long active_commands, long block_offset, block_element_initialize_function initialize_function, block_element_name_function name_function);

	virtual block_field_extractor *create(field_information_extractor *parent);
};

#endif // __FIRING_POSITION_FIELD_EXTRACTOR_H__
