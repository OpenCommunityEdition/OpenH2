#ifndef __BLOCK_FIELD_EXTRACTOR_H__
#define __BLOCK_FIELD_EXTRACTOR_H__
#pragma once

/* ---------- headers */

#include "sapien/field_extractor_base.h"
#include "sapien/generic_tag_block_interface.h"

/* ---------- types */

struct delete_item_transaction;
struct tag_block;

typedef void (*block_element_initialize_function)(void *element);
typedef void (*block_element_name_function)(tag_block *block, void *element);

/* What all extractors of a block have in common. */
struct block_constant_data
{
	tag_block_definition const *definition;
	long name_offset;
	char const *name;
	tag_field const *name_field;
	block_element_initialize_function initialize_function;
	block_element_name_function name_function;
};

/* Shows and edits a block that is a field of the element of its parent. */
class block_field_extractor : public field_extractor_base
{
public:
	block_field_extractor(field_information_extractor *parent, unsigned long active_commands, long block_offset, block_constant_data const &block_data);

	virtual tag_field const *get_fields();
	virtual void *get_address();
	virtual bool can_display_field_data(tag_field const *field, void const *data, bit_vector const &selection);
	virtual tag_block_interface *resolve_block_reference(tag_block_definition const *definition);
	virtual tag_block_interface *get_tag_block();
	virtual void set_selection(select_item_transaction const &transaction);
	virtual void update(tag_field const *field, void const *address, void *data, bit_vector const &selection);
	virtual void initialize_for_new_map();
	virtual void reset();
	virtual void dispose_from_old_map();
	virtual void add_child_info(field_information_extractor *child);
	virtual bool can_edit();
	virtual void activate();
	virtual void deactivate();

	virtual long get_count();
	virtual void *get_element_address(long index);
	virtual void verify();
	virtual void get_name(long index, char *name, long maximum_length);
	virtual long add_item();
	virtual void delete_selection(delete_item_transaction const &transaction);

protected:
	unsigned long active_commands;
	long block_offset;
	block_constant_data const &block_data;
	generic_tag_block_interface block_interface;
};

class block_field_extractor_factory
{
public:
	block_field_extractor_factory(unsigned long active_commands, long block_offset, block_element_initialize_function initialize_function, block_element_name_function name_function);

	virtual block_field_extractor *create(field_information_extractor *parent);

protected:
	unsigned long active_commands;
	long block_offset;
	block_constant_data block_data;
};

#endif // __BLOCK_FIELD_EXTRACTOR_H__
