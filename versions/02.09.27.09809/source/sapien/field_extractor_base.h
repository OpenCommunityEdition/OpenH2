#ifndef __FIELD_EXTRACTOR_BASE_H__
#define __FIELD_EXTRACTOR_BASE_H__
#pragma once

/* ---------- headers */

#include "sapien/field_information_extractor.h"
#include "sapien/utility_wrappers.h"

/* ---------- types */

class field_extractor_base : public field_information_extractor
{
public:
	field_extractor_base(field_information_extractor *parent);
	virtual ~field_extractor_base();

	virtual long get_tag_index();
	virtual tag_field const *get_fields();
	virtual void *get_address();
	virtual bool can_display_field(tag_field const *field);
	virtual bool can_display_field_data(tag_field const *field, void const *address, bit_vector const &selection);
	virtual bool can_edit_field_data(tag_field const *field, void const *address, bit_vector const &selection);
	virtual tag_block_interface *resolve_block_reference(tag_block_definition const *definition);
	virtual tag_block_interface *get_tag_block();
	virtual __int64 get_tag_offset();
	virtual void set_selection(select_item_transaction const &transaction);
	virtual void update(tag_field const *field, void const *address, c_selection_updater const &updater, bit_vector const &selection);
	virtual void initialize_for_new_map();
	virtual void reset();
	virtual void dispose_from_old_map();
	virtual field_information_extractor *get_parent();
	virtual void add_child_info(field_information_extractor *child);
	virtual void remove_child_info(field_information_extractor *child);
	virtual bool can_edit();
	virtual bool can_display();
	virtual void activate();
	virtual void deactivate();

protected:
	field_information_extractor *parent;
	dynamic_array_wrapper<field_information_extractor *> child_extractors;
};

#endif // __FIELD_EXTRACTOR_BASE_H__
