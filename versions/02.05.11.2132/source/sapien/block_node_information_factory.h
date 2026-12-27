#ifndef __BLOCK_NODE_INFORMATION_FACTORY_H__
#define __BLOCK_NODE_INFORMATION_FACTORY_H__
#pragma once

/* ---------- headers */

#include "sapien/generic_node_information_factory.h"
#include "sapien/node_information_data.h"
#include "sapien/node_information_factory_data.h"

/* ---------- types */

class block_element_field_extractor_factory;
class block_field_extractor_factory;
class block_hierarchy_item_container;
class block_tree_view_node;

namespace WTL
{
	class CTreeItem;
}

/* Makes the node of a tag block and, when the tree asks for them, the nodes of its elements. */
class block_node_information_factory : public generic_node_information_factory
{
public:
	block_node_information_factory(block_field_extractor_factory *block_extractor_factory, node_factory_initialization_data const &initialization_data, node_information_constant_data const &constant_data);
	block_node_information_factory(block_field_extractor_factory *block_extractor_factory, node_information_constant_data const &block_constant_data, node_factory_initialization_data const &initialization_data, node_information_constant_data const &constant_data);

	virtual void create_instance_and_populate_hierarchy(hierarchy_item_container *associated_node, node_information_facade *parent_facade, unsigned long view_types);
	virtual block_hierarchy_item_container *create_and_populate_block_hierarchy(WTL::CTreeItem const &parent_item, block_tree_view_node *parent_node, node_information_facade *node_info, long block_index);

private:
	block_field_extractor_factory *block_extractor_factory;
	block_element_field_extractor_factory *block_element_extractor_factory;
	node_information_constant_data block_constant_data;
	bool has_block_constant_data;
};

#endif // __BLOCK_NODE_INFORMATION_FACTORY_H__
