#ifndef __FIELD_INFORMATION_EXTRACTOR_H__
#define __FIELD_INFORMATION_EXTRACTOR_H__
#pragma once

/* ---------- structures */

class bit_vector;
class tag_block_interface;
struct tag_block_definition;
struct tag_field;
struct select_item_transaction;
class c_selection_updater;

/* ---------- types */

class __declspec(novtable) field_information_extractor
{
public:
	virtual ~field_information_extractor()
	{
	}

	virtual long get_tag_index() = 0;
	virtual tag_field const *get_fields() = 0;
	virtual void *get_address() = 0;
	virtual bool can_display_field(tag_field const *field) = 0;
	virtual bool can_display_field_data(tag_field const *field, void const *address, bit_vector const &selection) = 0;
	virtual bool can_edit_field_data(tag_field const *field, void const *address, bit_vector const &selection) = 0;
	virtual tag_block_interface *resolve_block_reference(tag_block_definition const *definition) = 0;
	virtual tag_block_interface *get_tag_block() = 0;
	/* where the element of the extractor begins in its tag, if every block had as many elements as its definition allows */
	virtual __int64 get_tag_offset() = 0;
	virtual void set_selection(select_item_transaction const &transaction) = 0;
	virtual void update(tag_field const *field, void const *address, c_selection_updater const &updater, bit_vector const &selection) = 0;
	virtual void initialize_for_new_map() = 0;
	virtual void reset() = 0;
	virtual void dispose_from_old_map() = 0;
	virtual field_information_extractor *get_parent() = 0;
	virtual void add_child_info(field_information_extractor *child) = 0;
	virtual void remove_child_info(field_information_extractor *child) = 0;
	virtual bool can_edit() = 0;
	virtual bool can_display() = 0;
	virtual void activate() = 0;
	virtual void deactivate() = 0;
};

class __declspec(novtable) field_extractor_factory
{
public:
	virtual field_information_extractor *create(field_information_extractor *parent) = 0;
};

#endif // __FIELD_INFORMATION_EXTRACTOR_H__
