#ifndef __HIERARCHY_ITEM_BASE_H__
#define __HIERARCHY_ITEM_BASE_H__
#pragma once

/* ---------- headers */

#include "sapien/new_hierarchy_item.h"

/* ---------- types */

class hierarchy_item_container;

/* A node that does nothing. */
class hierarchy_item_base : public new_hierarchy_item
{
public:
	virtual void on_update(CTreelistviewView &view, bit_vector const &selected_items);
	virtual new_hierarchy_item *find_node(dword const *path, long path_length);
	virtual dword *save_node_path(dword *path, long path_length);

	virtual void on_node_get_disp_info(TVITEM &item, WTL::CTreeItem &tree_item);
	virtual void on_node_set_focus(CTreelistviewView &view);
	virtual void on_node_lose_focus(CTreelistviewView &view);
	virtual void on_delete_node();
	virtual void remove_child_node(new_hierarchy_item *child);

	virtual void on_item_get_disp_info(CTreelistviewView &view, LVITEM &item);
	virtual void on_new_item(CTreelistviewView &view, new_item_transaction const &transaction);
	virtual void on_delete_item(CTreelistviewView &view, delete_item_transaction const &transaction);
	virtual void on_select_item(CTreelistviewView &view, select_item_transaction const &transaction);
	virtual void on_invalidate_items(CTreelistviewView &view, invalidate_item_transaction const &transaction);
	virtual void on_refresh_manually(CTreelistviewView &view);

	virtual void on_list_view_notify(CTreelistviewView &view, NMHDR *notification, LRESULT &result, BOOL &handled);

	virtual void reset_data();
	virtual void dispose_data(CTreelistviewView &view);
	virtual HTREEITEM get_last_tree_item();

protected:
	/* Saves the path to `parent`. */
	virtual dword *save_node_path_internal(dword *path, long path_length, hierarchy_item_base *parent);
};

/* A node that belongs to a container. */
class hierarchy_contained_item : public hierarchy_item_base
{
public:
	hierarchy_contained_item(hierarchy_item_container *container);

	virtual dword *save_node_path(dword *path, long path_length);

protected:
	hierarchy_item_container *container;
};

#endif // __HIERARCHY_ITEM_BASE_H__
