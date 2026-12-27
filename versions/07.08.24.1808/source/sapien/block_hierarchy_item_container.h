#ifndef __BLOCK_HIERARCHY_ITEM_CONTAINER_H__
#define __BLOCK_HIERARCHY_ITEM_CONTAINER_H__
#pragma once

/* ---------- headers */

#include "sapien/hierarchy_item_container.h"

/* ---------- types */

/* The node of one element of a block. */
class block_hierarchy_item_container : public hierarchy_item_container
{
public:
	block_hierarchy_item_container(WTL::CTreeItem const &tree_item, HTREEITEM insert_after, hierarchy_item_base *parent, node_information_facade *information, node_information_factory *factory, unsigned long flags);

	virtual void on_update(CTreelistviewView &view, bit_vector const &selected_items);
	virtual new_hierarchy_item *find_node(dword const *path, long path_length);
	virtual dword *save_node_path(dword *path, long path_length);

	virtual void on_delete_node();

	virtual void reset_data();

	virtual void get_node_name(wchar_t *name, long maximum_length);

	virtual void delete_child_nodes();

	/* The tree asks for the name again. */
	virtual void invalidate_name();

	virtual void set_index(long element_index);
};

#endif // __BLOCK_HIERARCHY_ITEM_CONTAINER_H__
