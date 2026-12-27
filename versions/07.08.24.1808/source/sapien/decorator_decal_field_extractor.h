#ifndef __DECORATOR_DECAL_FIELD_EXTRACTOR_H__
#define __DECORATOR_DECAL_FIELD_EXTRACTOR_H__
#pragma once

/* ---------- headers */

#include "sapien/block_field_extractor.h"

/* ---------- types */

/* The projected decals of the decorators. What is shown and edited are the options for painting them, not the decals. */
class c_decorator_decal_field_extractor : public block_field_extractor
{
public:
	c_decorator_decal_field_extractor(field_information_extractor *parent, unsigned long active_commands, long block_offset, block_constant_data const &block_data) :
		block_field_extractor(parent, active_commands, block_offset, block_data)
	{
	}

	virtual tag_field const *get_fields();
	virtual void *get_address();
	virtual bool can_display_field(tag_field const *field);
	virtual bool can_display_field_data(tag_field const *field, void const *data, bit_vector const &selection)
	{
		return true;
	}
	virtual void set_selection(select_item_transaction const &transaction)
	{
	}
	virtual void update(tag_field const *field, void const *address, c_selection_updater const &updater, bit_vector const &selection);
	virtual void dispose_from_old_map()
	{
	}
	virtual void activate();
	virtual void deactivate();

	virtual long add_item();
	virtual void delete_selection(delete_item_transaction const &transaction);
};

class c_decorator_decal_field_extractor_factory : public block_field_extractor_factory
{
public:
	c_decorator_decal_field_extractor_factory(unsigned long active_commands, long block_offset, block_element_initialize_function initialize_function, block_element_name_function name_function);

	virtual block_field_extractor *create(field_information_extractor *parent);
};

#endif // __DECORATOR_DECAL_FIELD_EXTRACTOR_H__
