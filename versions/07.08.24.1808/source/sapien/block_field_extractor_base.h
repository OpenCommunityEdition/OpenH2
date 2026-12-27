#ifndef __BLOCK_FIELD_EXTRACTOR_BASE_H__
#define __BLOCK_FIELD_EXTRACTOR_BASE_H__
#pragma once

/* ---------- headers */

#include "memory/array.h"
#include "sapien/field_extractor_base.h"
#include "sapien/generic_tag_block_interface.h"

/* ---------- types */

struct delete_item_transaction;

/* A field by whose value the elements of a block are sorted into folders. */
struct s_field_filter
{
	tag_field const *field;
	long offset;
	long priority;
};

/* What all extractors that show a block have in common, wherever the block comes from. */
class block_field_extractor_base : public field_extractor_base
{
public:
	block_field_extractor_base(field_information_extractor *parent);

	virtual tag_field const *get_fields();
	virtual void *get_address();
	virtual bool can_display_field_data(tag_field const *field, void const *data, bit_vector const &selection);
	virtual tag_block_interface *resolve_block_reference(tag_block_definition const *definition);
	virtual void set_selection(select_item_transaction const &transaction);
	virtual void update(tag_field const *field, void const *address, c_selection_updater const &updater, bit_vector const &selection);
	virtual void dispose_from_old_map();
	virtual void add_child_info(field_information_extractor *child);
	virtual bool can_edit();
	virtual void activate();
	virtual void deactivate();

	/* the fields that a view may filter by, and those by which the hierarchy makes folders of its own */
	virtual void get_filters(array_template<s_field_filter> *filters);
	virtual void get_folder_filters(array_template<s_field_filter> *filters);

	virtual long get_count();
	virtual bool can_display_element(long index);
	virtual void *get_element_address(long index);
	virtual void get_name(long index, wchar_t *name, long maximum_length);
	virtual void get_field_value_name(long index, tag_field const *field, long field_offset, wchar_t *name, long maximum_length);
	virtual long add_item();
	virtual void delete_selection(delete_item_transaction const &transaction);
	virtual void verify();
	virtual void initialize_new_element(long index, void *element) = 0;
	virtual tag_block_definition const *get_block_definition() = 0;
	virtual unsigned long get_active_commands() = 0;
};

/* A block_field_extractor_base with a block interface of its own. */
class c_generic_block_field_extractor : public block_field_extractor_base
{
public:
	c_generic_block_field_extractor(field_information_extractor *parent, unsigned long active_commands);

	virtual tag_block_interface *get_tag_block()
	{
		return &m_block_interface;
	}

	virtual unsigned long get_active_commands()
	{
		return m_active_commands;
	}

protected:
	generic_tag_block_interface m_block_interface;
	unsigned long m_active_commands;
};

#endif // __BLOCK_FIELD_EXTRACTOR_BASE_H__
