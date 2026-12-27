#ifndef __SINGLE_BLOCK_ELEMENT_FIELD_EXTRACTOR_H__
#define __SINGLE_BLOCK_ELEMENT_FIELD_EXTRACTOR_H__
#pragma once

/* ---------- headers */

#include "sapien/field_extractor_base.h"
#include "sapien/generic_tag_block_interface.h"
#include "sapien/single_element_block_interface.h"

/* ---------- types */

typedef long (*get_element_index_proc)(void);

/* The fields of the one element of a block that a function chooses, shown as if they belonged to the element that has the block. */
class c_single_block_element_field_extractor : public field_extractor_base
{
public:
	c_single_block_element_field_extractor(field_information_extractor *parent, long block_offset, get_element_index_proc element_index_proc);

	virtual tag_field const *get_fields();
	virtual void *get_address();
	virtual tag_block_interface *resolve_block_reference(tag_block_definition const *definition);
	virtual tag_block_interface *get_tag_block();
	virtual __int64 get_tag_offset();
	virtual void initialize_for_new_map();
	virtual void reset();
	virtual bool can_edit();

private:
	void reset_block_interfaces();

	long m_block_offset;
	get_element_index_proc m_element_index_proc;
	__int64 m_parent_tag_offset;
	tag_block_definition const *m_block_definition;
	generic_tag_block_interface m_block_interface;
	single_element_block_interface m_element_interface;
};

class c_single_block_element_field_extractor_factory : public field_extractor_factory
{
public:
	/* without a function it is the first element, which is made if the block has none */
	c_single_block_element_field_extractor_factory(long block_offset, get_element_index_proc element_index_proc);

	virtual field_information_extractor *create(field_information_extractor *parent);

private:
	get_element_index_proc m_element_index_proc;
	long m_block_offset;
};

#endif // __SINGLE_BLOCK_ELEMENT_FIELD_EXTRACTOR_H__
