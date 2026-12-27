#ifndef __BLOCK_TREE_VIEW_NODE_H__
#define __BLOCK_TREE_VIEW_NODE_H__
#pragma once

/* ---------- headers */

#include "sapien/hierarchy_item_base.h"
#include "sapien/utility_wrappers.h"

/* ---------- types */

class block_field_extractor;
class block_hierarchy_item_container;
class block_node_information_factory;

/* The part of a node of the tree that shows each element of a tag block as a child node. */
class block_tree_view_node : public hierarchy_contained_item
{
public:
	block_tree_view_node(hierarchy_item_container *container, block_field_extractor *extractor, block_node_information_factory *factory);
	virtual ~block_tree_view_node();

	virtual void on_update(CTreelistviewView &view, bit_vector const &selected_items);
	virtual new_hierarchy_item *find_node(dword const *path, long path_length);
	virtual dword *save_node_path(dword *path, long path_length);

	virtual void remove_child_node(CTreelistviewView &view, new_hierarchy_item *child);

	virtual void on_new_item(CTreelistviewView &view, new_item_transaction const &transaction);
	virtual void on_delete_item(CTreelistviewView &view, delete_item_transaction const &transaction);

	virtual void reset_data(CTreelistviewView &view);

private:
	void add_children(CTreelistviewView &view, long start_index, long count);
	void remove_child(CTreelistviewView &view, long index);

	block_node_information_factory *m_factory;
	block_field_extractor *m_extractor;
	dynamic_array_wrapper<block_hierarchy_item_container *> child_items;
	bool m_resetting;
};

#endif // __BLOCK_TREE_VIEW_NODE_H__
