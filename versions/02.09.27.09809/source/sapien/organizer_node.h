#ifndef __ORGANIZER_NODE_H__
#define __ORGANIZER_NODE_H__
#pragma once

/* ---------- headers */

#include "sapien/hierarchy_item_base.h"
#include "sapien/utility_wrappers.h"

/* ---------- types */

class node_information_factory;

/* A node whose children are containers, one for each factory that can create one. */
class organizer_node : public hierarchy_contained_item
{
public:
	organizer_node(hierarchy_item_container *in_container, dynamic_array_wrapper<node_information_factory *> const &factories);
	virtual ~organizer_node();

	virtual new_hierarchy_item *find_node(dword const *path, long path_length);
	virtual void reset_data();
	virtual void dispose_data(CTreelistviewView &view);

private:
	dynamic_array_wrapper<hierarchy_item_container *> child_containers;
};

/* An organizer_node whose containers exist only while the block of its container has an element. */
class c_try_and_get_organizer_node : public hierarchy_contained_item
{
public:
	c_try_and_get_organizer_node(hierarchy_item_container *in_container, dynamic_array_wrapper<node_information_factory *> const &factories);
	virtual ~c_try_and_get_organizer_node();

	virtual new_hierarchy_item *find_node(dword const *path, long path_length);
	virtual void reset_data();
	virtual void dispose_data(CTreelistviewView &view);

private:
	void create_child_containers();
	void delete_child_containers();

	dynamic_array_wrapper<node_information_factory *> factories;
	dynamic_array_wrapper<hierarchy_item_container *> child_containers;
};

#endif // __ORGANIZER_NODE_H__
