#ifndef __BLOCK_LIST_VIEW_NODE_H__
#define __BLOCK_LIST_VIEW_NODE_H__
#pragma once

/* ---------- headers */

#include "sapien/bit_vector.h"
#include "sapien/hierarchy_item_base.h"

/* ---------- types */

class block_field_extractor;

/* A node of the tree whose block's elements are the items of the list view. */
class block_list_view_node : public hierarchy_contained_item
{
public:
	block_list_view_node(hierarchy_item_container *container, block_field_extractor *field_extractor);

	virtual void on_update(CTreelistviewView &view, bit_vector const &selected_items);

	virtual void on_node_set_focus(CTreelistviewView &view);
	virtual void on_node_lose_focus(CTreelistviewView &view);

	virtual void on_item_get_disp_info(LVITEM &item);
	virtual void on_new_item(CTreelistviewView &view, new_item_transaction const &transaction);
	virtual void on_delete_item(CTreelistviewView &view, delete_item_transaction const &transaction);
	virtual void on_select_item(CTreelistviewView &view, select_item_transaction const &transaction);
	virtual void on_invalidate_items(CTreelistviewView &view, invalidate_item_transaction const &transaction);
	virtual long on_list_view_cache_hint(CTreelistviewView &view, NMLVODSTATECHANGE *state_change);

	virtual void reset_data(CTreelistviewView &view);

private:
	block_field_extractor *m_field_extractor;
	bit_vector m_selected_items;
};

#endif // __BLOCK_LIST_VIEW_NODE_H__
