#ifndef __BLOCK_TREE_VIEW_NODE_H__
#define __BLOCK_TREE_VIEW_NODE_H__
#pragma once

/* ---------- headers */

#include "sapien/hierarchy_item_base.h"
#include "sapien/utility_wrappers.h"
#include "memory/array.h"

#include "boost/scoped_ptr.hpp"

/* ---------- types */

class block_field_extractor_base;
class block_hierarchy_item_container;
class block_node_information_factory;
class c_filtered_block_field_extractor;
class c_filtered_tree_node_edit_handler;

/* The part of a node of the tree that shows each element of a tag block as a child node. */
class block_tree_view_node : public hierarchy_contained_item
{
public:
	block_tree_view_node(hierarchy_item_container *container, block_field_extractor_base *extractor, block_node_information_factory *factory);
	virtual ~block_tree_view_node();

	virtual void on_update(CTreelistviewView &view, bit_vector const &selected_items);
	virtual new_hierarchy_item *find_node(dword const *path, long path_length);
	virtual dword *save_node_path(dword *path, long path_length);
	virtual void on_node_set_focus(CTreelistviewView &view);
	virtual void on_node_lose_focus(CTreelistviewView &view);

	virtual void remove_child_node(new_hierarchy_item *child);

	virtual void on_new_item(CTreelistviewView &view, new_item_transaction const &transaction);
	virtual void on_delete_item(CTreelistviewView &view, delete_item_transaction const &transaction);

	virtual void reset_data();
	virtual void dispose_data(CTreelistviewView &view);
	virtual HTREEITEM get_last_tree_item();

private:
	void add_children(long count);
	void remove_child(long index);
	void update_displayed_items();
	long get_item_index(long child_index) const;
	long find_child_index(long item_index) const;
	long get_item_count() const;

	boost::scoped_ptr<c_filtered_tree_node_edit_handler> m_edit_handler;
	long unknown_0C; /* nothing in this file uses it */
	block_node_information_factory *m_factory;
	block_field_extractor_base *m_extractor;

	/* NULL if the node shows all elements; otherwise m_displayed_items has the index of the element of each child */
	c_filtered_block_field_extractor *m_filtered_extractor;
	dynamic_array_wrapper<block_hierarchy_item_container *> child_items;
	array_template<long> m_displayed_items;
	bool m_resetting;
};

#endif // __BLOCK_TREE_VIEW_NODE_H__
