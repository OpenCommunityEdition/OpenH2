#ifndef __FILTERED_BLOCK_FIELD_EXTRACTOR_H__
#define __FILTERED_BLOCK_FIELD_EXTRACTOR_H__
#pragma once

/* ---------- headers */

#include "sapien/block_field_extractor_base.h"

/* ---------- types */

/* The elements of the block of another extractor whose filter field has one value: a folder of the hierarchy. */
class c_filtered_block_field_extractor : public block_field_extractor_base
{
public:
	c_filtered_block_field_extractor(block_field_extractor_base *block_parent, s_field_filter const &field_filter, long filter_value);

	virtual bool can_display_field_data(tag_field const *field, void const *data, bit_vector const &selection);
	virtual tag_block_interface *get_tag_block();
	virtual void set_selection(select_item_transaction const &transaction);
	virtual void update(tag_field const *field, void const *address, c_selection_updater const &updater, bit_vector const &selection);
	virtual void activate();
	virtual void deactivate();

	virtual void get_folder_filters(array_template<s_field_filter> *filters)
	{
	}

	virtual bool can_display_element(long index);
	virtual long add_item();
	virtual void delete_selection(delete_item_transaction const &transaction);
	virtual void initialize_new_element(long index, void *element);
	virtual tag_block_definition const *get_block_definition();
	virtual unsigned long get_active_commands();

	virtual unsigned long get_folder_id();
	virtual unsigned long get_filter_tag();
	virtual long get_filter_value()
	{
		return m_filter_value;
	}
	virtual void get_folder_name(wchar_t *name, long maximum_length);
	virtual void set_filter_value(long filter_value);

private:
	block_field_extractor_base *m_block_parent;
	s_field_filter m_field_filter;
	long m_filter_value;
};

/* Makes the extractor of the folder that was set before. */
class c_filtered_block_field_extractor_factory : public field_extractor_factory
{
public:
	c_filtered_block_field_extractor_factory();

	virtual field_information_extractor *create(field_information_extractor *parent);
	virtual void set_next_filter(s_field_filter const &field_filter, long filter_value);

private:
	long m_next_filter_value;
	s_field_filter m_next_field_filter;
};

#endif // __FILTERED_BLOCK_FIELD_EXTRACTOR_H__
