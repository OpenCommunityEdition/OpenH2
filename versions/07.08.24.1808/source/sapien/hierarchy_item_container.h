#ifndef __HIERARCHY_ITEM_CONTAINER_H__
#define __HIERARCHY_ITEM_CONTAINER_H__
#pragma once

/* ---------- headers */

#include "sapien/hierarchy_item_base.h"
#include "sapien/utility_wrappers.h"

#include <boost/shared_ptr.hpp>

/* ---------- types */

class node_information_facade;
class node_information_factory;

/* A node of the tree, with the information of the node and the items that show it. */
class hierarchy_item_container : public hierarchy_item_base
{
public:
	hierarchy_item_container(WTL::CTreeItem const &parent_item, hierarchy_item_base *parent, node_information_facade *parent_facade, node_information_factory *factory, unsigned long flags, bool use_callbacks, HTREEITEM insert_after);
	virtual ~hierarchy_item_container();

	virtual void on_update(CTreelistviewView &view, bit_vector const &selected_items);
	virtual new_hierarchy_item *find_node(dword const *path, long path_length);
	virtual dword *save_node_path(dword *path, long path_length);

	virtual void on_node_get_disp_info(TVITEM &item, WTL::CTreeItem &tree_item);
	virtual void on_node_set_focus(CTreelistviewView &view);
	virtual void on_node_lose_focus(CTreelistviewView &view);
	virtual void on_delete_node();

	virtual void on_item_get_disp_info(CTreelistviewView &view, LVITEM &item);
	virtual void on_new_item(CTreelistviewView &view, new_item_transaction const &transaction);
	virtual void on_delete_item(CTreelistviewView &view, delete_item_transaction const &transaction);
	virtual void on_select_item(CTreelistviewView &view, select_item_transaction const &transaction);
	virtual void on_invalidate_items(CTreelistviewView &view, invalidate_item_transaction const &transaction);
	virtual void on_refresh_manually(CTreelistviewView &view);

	virtual void on_list_view_notify(CTreelistviewView &view, NMHDR *notification, LRESULT &result, BOOL &handled);

	virtual void reset_data();
	virtual void dispose_data(CTreelistviewView &view);

	virtual void for_each_item(void (*function)(new_hierarchy_item *item, long data), long data);
	virtual void get_node_name(wchar_t *name, long maximum_length);

	/* Where in the tree the first node of `item` goes. */
	virtual HTREEITEM get_insert_after(hierarchy_item_base *item);
	virtual void add_child_count(long count);

	WTL::CTreeItem tree_item;
	bool uses_parent_tree_item;
	hierarchy_item_base *parent;
	boost::shared_ptr<node_information_facade> node_info;
	dynamic_array_wrapper<hierarchy_item_base *> items;
	long child_count;
};

#endif // __HIERARCHY_ITEM_CONTAINER_H__
