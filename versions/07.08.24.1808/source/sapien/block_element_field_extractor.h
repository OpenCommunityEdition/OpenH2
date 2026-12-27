#ifndef __BLOCK_ELEMENT_FIELD_EXTRACTOR_H__
#define __BLOCK_ELEMENT_FIELD_EXTRACTOR_H__
#pragma once

/* ---------- headers */

#include "sapien/field_extractor_base.h"
#include "sapien/single_element_block_interface.h"

/* ---------- classes */

/* The fields of one element of a block. */
class block_element_field_extractor : public field_extractor_base
{
public:
	block_element_field_extractor(field_information_extractor *parent, long block_index);

	virtual tag_field const *get_fields();
	virtual void *get_address();
	virtual tag_block_interface *resolve_block_reference(tag_block_definition const *definition);
	virtual tag_block_interface *get_tag_block();
	virtual __int64 get_tag_offset();
	virtual void update(tag_field const *field, void const *address, c_selection_updater const &updater, bit_vector const &selected_items);
	virtual void initialize_for_new_map();
	virtual void reset();
	virtual void dispose_from_old_map();
	virtual bool can_edit();

	virtual void get_name(wchar_t *buffer, long buffer_size);
	virtual void set_index(long index);
	virtual long get_index() const;

private:
	long block_index;
	single_element_block_interface block_interface;
};

/* Makes the extractor of the element that was set before. */
class block_element_field_extractor_factory : public field_extractor_factory
{
public:
	block_element_field_extractor_factory();

	virtual field_information_extractor *create(field_information_extractor *parent);
	virtual void set_next_created_index(long block_index);

private:
	long next_block_index;
};

#endif // __BLOCK_ELEMENT_FIELD_EXTRACTOR_H__
