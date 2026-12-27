#ifndef __SCENARIO_BLOCK_FIELD_EXTRACTOR_H__
#define __SCENARIO_BLOCK_FIELD_EXTRACTOR_H__
#pragma once

/* ---------- headers */

#include "sapien/block_field_extractor.h"
#include "sapien/utility_wrappers.h"

/* ---------- types */

struct object_type_definition;

/* The fields of a block of the scenario whose elements are placed objects. It keeps the object of every element up to date. */
class scenario_block_field_extractor : public block_field_extractor
{
public:
	scenario_block_field_extractor(field_information_extractor *parent, long block_offset, block_constant_data const &block_data, long object_type, unsigned long group_tag);

	virtual bool can_edit_field_data(tag_field const *field, void const *data, bit_vector const &selection);
	virtual void set_selection(select_item_transaction const &transaction);
	virtual void update(tag_field const *field, void const *source, void *destination, bit_vector const &selection);
	virtual void initialize_for_new_map();
	virtual void reset();
	virtual void dispose_from_old_map();
	virtual void activate();
	virtual void deactivate();

	virtual long add_item();
	virtual void delete_selection(delete_item_transaction const &transaction);

	virtual long index_from_object_index(long object_index);

private:
	void synchronize_object(long index);

	long object_type;
	/* of the type list; NONE: the one of the object type */
	unsigned long group_tag;
	dynamic_array_wrapper<long> object_indices;
	object_type_definition *type_definition;
};

class scenario_block_field_extractor_factory : public block_field_extractor_factory
{
public:
	scenario_block_field_extractor_factory(long block_offset, long object_type, void (*initialize_element)(void *));
	scenario_block_field_extractor_factory(long block_offset, long unused, unsigned long group_tag, void (*initialize_element)(void *));

	virtual block_field_extractor *create(field_information_extractor *parent);

private:
	long object_type;
	unsigned long group_tag;
};

#endif // __SCENARIO_BLOCK_FIELD_EXTRACTOR_H__
