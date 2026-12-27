#ifndef __GENERIC_NODE_INFORMATION_H__
#define __GENERIC_NODE_INFORMATION_H__
#pragma once

/* ---------- headers */

#include "sapien/node_information_data.h"
#include "sapien/node_information_facade.h"
#include "sapien/utility_wrappers.h"

/* ---------- types */

class node_information_helper;

/* A node that passes everything on to its extractor, its user interface and its helpers. */
class generic_node_information_facade : public node_information_facade, private node_information_instance_data, private node_information_constant_data
{
public:
	generic_node_information_facade(node_information_instance_data const &instance_data, node_information_constant_data const &constant_data);
	virtual ~generic_node_information_facade();

	virtual void reset();
	virtual void activate();
	virtual void deactivate();
	virtual field_information_extractor *get_field_extractor();
	virtual selection_user_interface *get_user_interface();
	virtual visual_node_info *get_visual_info();
	virtual char const *get_node_name();
	virtual long get_node_visual_type();
	virtual unsigned long get_node_tag();
	virtual void initialize_for_new_map();
	virtual void dispose_from_old_map();
	virtual void update_data(tag_field const *field, void const *address, c_selection_updater const &updater, bit_vector const &items);
	virtual long add_item();
	virtual void set_selection(select_item_transaction const &transaction);
	virtual void delete_selected_items(delete_item_transaction const &transaction);
	virtual long get_count();
	virtual bool can_edit();
	virtual bool can_display();
	virtual bool should_enumerate_blocks();
	virtual bool is_block();
	virtual void add_helper(node_information_helper *helper);

private:
	dynamic_array_wrapper<node_information_helper *> helpers;
	dynamic_array_wrapper<node_information_facade *> children;
};

#endif // __GENERIC_NODE_INFORMATION_H__
