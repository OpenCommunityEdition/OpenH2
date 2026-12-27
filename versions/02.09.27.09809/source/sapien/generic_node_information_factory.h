#ifndef __GENERIC_NODE_INFORMATION_FACTORY_H__
#define __GENERIC_NODE_INFORMATION_FACTORY_H__
#pragma once

/* ---------- headers */

#include "sapien/node_information_data.h"
#include "sapien/node_information_factory_base.h"
#include "sapien/node_information_factory_data.h"

/* ---------- types */

class generic_node_information_facade;

/* Makes the nodes that are described by data alone: what they are called, where their fields come from, and in which views they appear. */
class generic_node_information_factory :
	public node_information_factory_base,
	protected node_factory_initialization_data,
	protected node_information_constant_data
{
public:
	generic_node_information_factory(node_factory_initialization_data const &initialization_data, node_information_constant_data const &constant_data);

	virtual void create_instance_and_populate_hierarchy(hierarchy_item_container *associated_node, node_information_facade *parent_node_info, unsigned long view_types);
	virtual bool can_create() const;
	virtual bool uses_parent_tree_item() const;

protected:
	virtual void populate_new_node_info(generic_node_information_facade *node_info);
	virtual void create_hierarchy_node_views(hierarchy_item_container *associated_node, unsigned long view_types);
};

#endif // __GENERIC_NODE_INFORMATION_FACTORY_H__
