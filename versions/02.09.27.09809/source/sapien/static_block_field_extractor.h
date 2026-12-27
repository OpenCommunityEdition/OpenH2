#ifndef __STATIC_BLOCK_FIELD_EXTRACTOR_H__
#define __STATIC_BLOCK_FIELD_EXTRACTOR_H__
#pragma once

/* ---------- headers */

#include "sapien/block_field_extractor.h"

/* ---------- types */

/* Shows and edits a block of the program that belongs to no tag. */
class static_block_field_extractor : public c_generic_block_field_extractor
{
public:
	static_block_field_extractor(field_information_extractor *parent, unsigned long active_commands, tag_block *block);

	virtual __int64 get_tag_offset()
	{
		return NONE;
	}

	virtual void initialize_new_element(long index, void *element)
	{
	}

	virtual tag_block_definition const *get_block_definition()
	{
		return m_block_interface.get_definition();
	}
};

class static_block_field_extractor_factory : public block_field_extractor_base_factory
{
public:
	static_block_field_extractor_factory(unsigned long active_commands, tag_block *block);

	virtual block_field_extractor_base *create(field_information_extractor *parent);

private:
	unsigned long active_commands;
	tag_block *block;
};

#endif // __STATIC_BLOCK_FIELD_EXTRACTOR_H__
