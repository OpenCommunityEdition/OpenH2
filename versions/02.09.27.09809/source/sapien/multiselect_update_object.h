#ifndef __MULTISELECT_UPDATE_OBJECT_H__
#define __MULTISELECT_UPDATE_OBJECT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "sapien/bit_vector.h"
#include "tag_files/tag_groups.h"

#include <vector>

/* ---------- forward declarations */

class c_selection_updater;
class tag_block_interface;

/* ---------- classes */

/* A block with one element that stands for all selected elements of another block: it holds the values that a view shows and edits,
   and knows which fields have the same value in all of them. */
class multiselect_update_object
{
public:
	multiselect_update_object();
	~multiselect_update_object();

	void reset(tag_block_interface *new_block);
	void set_selection(long focus_index, bit_vector const &selected_items, bool update_field_flags);
	void update_selection(tag_field const *field, void const *old_data, c_selection_updater const &updater, bit_vector const &selected_items);
	bool can_display_field_data(tag_field const *field, void const *address) const;
	void initialize_new_element(void *element);
	void *get_address();

private:
	struct multiselect_field_datum
	{
		tag_field const *field;
		long offset;
	};

	void create_multiselect_object();
	void destroy_multiselect_object();
	void set_selection_internal(long focus_index, bit_vector const &selected_items, bool update_field_flags);

	std::vector<multiselect_field_datum> field_list;
	bit_vector displayable_fields;
	tag_block_interface *block;
	long field_count;
	long element_size;
	tag_block multiselect_block;
};

#endif // __MULTISELECT_UPDATE_OBJECT_H__
