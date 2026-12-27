/* ---------- headers */

#include "stdafx.h"
#include "sapien/block_node_information_factory.h"
#include "sapien/assert_cast.h"
#include "sapien/block_element_field_extractor.h"
#include "sapien/block_field_extractor.h"
#include "sapien/block_hierarchy_item_container.h"
#include "sapien/block_list_view_node.h"
#include "sapien/block_tree_view_node.h"
#include "sapien/generic_node_information.h"

/* ---------- constants */

#define THIS_FILE "block_node_information_factory.cpp"

/* ---------- code */

block_hierarchy_item_container *block_node_information_factory::create_and_populate_block_hierarchy(WTL::CTreeItem const &parent_item, block_tree_view_node *parent_node, node_information_facade *node_info, long block_index)
{
	match_assert(THIS_FILE, 49, block_element_extractor_factory);
	block_element_extractor_factory->set_next_created_index(block_index);

	return new block_hierarchy_item_container(parent_item, parent_node, node_info, this, ~(FLAG(2) | FLAG(3)));
}

block_node_information_factory::block_node_information_factory(block_field_extractor_factory *block_extractor_factory, node_information_constant_data const &block_constant_data, node_factory_initialization_data const &initialization_data, node_information_constant_data const &constant_data) :
	generic_node_information_factory(initialization_data, constant_data),
	block_extractor_factory(block_extractor_factory),
	block_element_extractor_factory(assert_cast<block_element_field_extractor_factory *>(extractor_factory.get())),
	block_constant_data(block_constant_data),
	has_block_constant_data(true)
{
}

block_node_information_factory::block_node_information_factory(block_field_extractor_factory *block_extractor_factory, node_factory_initialization_data const &initialization_data, node_information_constant_data const &constant_data) :
	generic_node_information_factory(initialization_data, constant_data),
	block_extractor_factory(block_extractor_factory),
	block_element_extractor_factory(assert_cast<block_element_field_extractor_factory *>(extractor_factory.get())),
	has_block_constant_data(false)
{
}

void block_node_information_factory::create_instance_and_populate_hierarchy(hierarchy_item_container *associated_node, node_information_facade *parent_facade, unsigned long view_types)
{
	unsigned long block_view_types = this->view_types & view_types;

	if (block_view_types & (FLAG(2) | FLAG(3)))
	{
		match_assert(THIS_FILE, 69, block_extractor_factory);
		match_assert(THIS_FILE, 70, parent_facade);

		block_field_extractor *block_extractor = block_extractor_factory->create(parent_facade->get_field_extractor());
		generic_node_information_facade *node_info = new generic_node_information_facade(node_information_instance_data().set_extractor(block_extractor).set_user_interface(user_interface).set_visual_info(visual_info), has_block_constant_data ? block_constant_data : *this);

		match_assert(THIS_FILE, 82, node_info);
		match_assert(THIS_FILE, 83, !associated_node->node_info.get());
		populate_new_node_info(node_info);
		associated_node->node_info.reset(node_info);

		if (block_view_types & FLAG(2))
		{
			associated_node->items.push_back(new block_list_view_node(associated_node, block_extractor));
			view_types &= ~FLAG(2);
		}

		if (block_view_types & FLAG(3))
		{
			associated_node->items.push_back(new block_tree_view_node(associated_node, block_extractor, this));
			view_types &= ~(FLAG(0) | FLAG(3));
		}

		generic_node_information_factory::create_hierarchy_node_views(associated_node, view_types);
	}
	else
	{
		generic_node_information_factory::create_instance_and_populate_hierarchy(associated_node, parent_facade, view_types);
	}
}
