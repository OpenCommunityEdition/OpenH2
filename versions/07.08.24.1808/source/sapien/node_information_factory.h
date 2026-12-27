#ifndef __NODE_INFORMATION_FACTORY_H__
#define __NODE_INFORMATION_FACTORY_H__
#pragma once

/* ---------- forward declarations */

class hierarchy_item_container;
class node_information_facade;

/* ---------- types */

class node_information_factory
{
public:
	virtual void add_child_factory(node_information_factory *factory) = 0;
	virtual void create_instance_and_populate_hierarchy(hierarchy_item_container *container, node_information_facade *information, unsigned long flags) = 0;
	virtual bool can_create() const = 0;
	virtual bool uses_parent_tree_item() const = 0;
};

#endif // __NODE_INFORMATION_FACTORY_H__
