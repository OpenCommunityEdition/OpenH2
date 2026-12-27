#ifndef __BLOCK_NODE_INFORMATION_FACTORY_H__
#define __BLOCK_NODE_INFORMATION_FACTORY_H__
#pragma once

/* ---------- headers */

#include "sapien/filtered_block_field_extractor.h"
#include "sapien/generic_node_information_factory.h"
#include "sapien/node_information_data.h"
#include "sapien/node_information_factory_data.h"

/* ---------- types */

class block_element_field_extractor_factory;
class block_field_extractor_base_factory;
class block_hierarchy_item_container;
class block_tree_view_node;
class c_block_hierarchy_filter_container;
class hierarchy_item_base;

namespace WTL
{
	class CTreeItem;
}

/* Makes the node of a tag block and, when the tree asks for them, the nodes of its elements. */
class block_node_information_factory : public generic_node_information_factory
{
public:
	block_node_information_factory(block_field_extractor_base_factory *block_extractor_factory, node_factory_initialization_data const &initialization_data, node_information_constant_data const &constant_data);
	block_node_information_factory(block_field_extractor_base_factory *block_extractor_factory, node_information_constant_data const &block_constant_data, node_factory_initialization_data const &initialization_data, node_information_constant_data const &constant_data);

	virtual void create_instance_and_populate_hierarchy(hierarchy_item_container *associated_node, node_information_facade *parent_facade, unsigned long view_types);
	virtual block_hierarchy_item_container *create_and_populate_block_hierarchy(WTL::CTreeItem const &parent_item, HTREEITEM insert_after, block_tree_view_node *parent_node, node_information_facade *node_info, long block_index);

	/* The same for a folder of the block. */
	virtual c_block_hierarchy_filter_container *create_and_populate_filter_hierarchy(WTL::CTreeItem const &parent_item, HTREEITEM insert_after, hierarchy_item_base *parent_node, node_information_facade *node_info, s_field_filter const &field_filter, long filter_value);

private:
	block_field_extractor_base_factory *block_extractor_factory;
	block_element_field_extractor_factory *block_element_extractor_factory;
	c_filtered_block_field_extractor_factory filtered_extractor_factory;
	node_information_constant_data block_constant_data;
	bool has_block_constant_data;
};

#endif // __BLOCK_NODE_INFORMATION_FACTORY_H__
