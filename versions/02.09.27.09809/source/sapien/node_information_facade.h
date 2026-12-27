#ifndef __NODE_INFORMATION_FACADE_H__
#define __NODE_INFORMATION_FACADE_H__
#pragma once

/* ---------- types */

class bit_vector;
class field_information_extractor;
class selection_user_interface;
class visual_node_info;

class c_selection_updater;
struct delete_item_transaction;
struct select_item_transaction;
struct tag_field;

/* What the editor can do with a node of the hierarchy, whatever kind of node it is. */
class node_information_facade
{
public:
	virtual ~node_information_facade()
	{
	}

	virtual void reset() = 0;
	virtual void activate() = 0;
	virtual void deactivate() = 0;
	virtual field_information_extractor *get_field_extractor() = 0;
	virtual selection_user_interface *get_user_interface() = 0;
	virtual visual_node_info *get_visual_info() = 0;
	virtual char const *get_node_name() = 0;
	virtual long get_node_visual_type() = 0;
	virtual unsigned long get_node_tag() = 0;
	virtual void initialize_for_new_map() = 0;
	virtual void dispose_from_old_map() = 0;
	virtual void update_data(tag_field const *field, void const *address, c_selection_updater const &updater, bit_vector const &items) = 0;
	virtual long add_item() = 0;
	virtual void set_selection(select_item_transaction const &transaction) = 0;
	virtual void delete_selected_items(delete_item_transaction const &transaction) = 0;
	virtual long get_count() = 0;
	virtual bool can_edit() = 0;
	virtual bool can_display() = 0;
	virtual bool should_enumerate_blocks() = 0;
	virtual bool is_block() = 0;
};

#endif // __NODE_INFORMATION_FACADE_H__
