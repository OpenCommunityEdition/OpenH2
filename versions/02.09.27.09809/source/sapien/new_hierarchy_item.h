#ifndef __NEW_HIERARCHY_ITEM_H__
#define __NEW_HIERARCHY_ITEM_H__
#pragma once

/* ---------- types */

class CTreelistviewView;
class bit_vector;

struct new_item_transaction;
struct delete_item_transaction;
struct select_item_transaction;
struct invalidate_item_transaction;

/* What the tree of the hierarchy view keeps for each of its nodes. */
class __declspec(novtable) new_hierarchy_item
{
public:
	virtual ~new_hierarchy_item()
	{
	}

	virtual void on_update(CTreelistviewView &view, bit_vector const &selected_items) = 0;
	virtual new_hierarchy_item *find_node(dword const *path, long path_length) = 0;
	virtual dword *save_node_path(dword *path, long path_length) = 0;

	virtual void on_node_get_disp_info(TVITEM &item, WTL::CTreeItem &tree_item) = 0;
	virtual void on_node_set_focus(CTreelistviewView &view) = 0;
	virtual void on_node_lose_focus(CTreelistviewView &view) = 0;
	virtual void on_delete_node() = 0;
	virtual void remove_child_node(new_hierarchy_item *child) = 0;

	virtual void on_item_get_disp_info(CTreelistviewView &view, LVITEM &item) = 0;
	virtual void on_new_item(CTreelistviewView &view, new_item_transaction const &transaction) = 0;
	virtual void on_delete_item(CTreelistviewView &view, delete_item_transaction const &transaction) = 0;
	virtual void on_select_item(CTreelistviewView &view, select_item_transaction const &transaction) = 0;
	virtual void on_invalidate_items(CTreelistviewView &view, invalidate_item_transaction const &transaction) = 0;
	virtual void on_refresh_manually(CTreelistviewView &view) = 0;

	virtual void on_list_view_notify(CTreelistviewView &view, NMHDR *notification, LRESULT &result, BOOL &handled) = 0;

	virtual void reset_data() = 0;
	virtual void dispose_data(CTreelistviewView &view) = 0;

	/* The last node of the tree that belongs to this item, NULL if it has none. */
	virtual HTREEITEM get_last_tree_item() = 0;
};

#endif // __NEW_HIERARCHY_ITEM_H__
