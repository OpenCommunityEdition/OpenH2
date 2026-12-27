#ifndef __BLOCK_LIST_VIEW_NODE_H__
#define __BLOCK_LIST_VIEW_NODE_H__
#pragma once

/* ---------- headers */

#include "sapien/bit_vector.h"
#include "sapien/block_field_extractor_base.h"
#include "sapien/hierarchy_item_base.h"
#include "memory/array.h"

/* ---------- types */

/* A node of the tree whose block's elements are the items of the list view. */
class block_list_view_node : public hierarchy_contained_item
{
public:
	block_list_view_node(hierarchy_item_container *container, block_field_extractor_base *field_extractor);
	virtual ~block_list_view_node();

	virtual void on_update(CTreelistviewView &view, bit_vector const &selected_items);

	virtual void on_node_set_focus(CTreelistviewView &view);
	virtual void on_node_lose_focus(CTreelistviewView &view);

	virtual void on_item_get_disp_info(CTreelistviewView &view, LVITEM &item);
	virtual void on_new_item(CTreelistviewView &view, new_item_transaction const &transaction);
	virtual void on_delete_item(CTreelistviewView &view, delete_item_transaction const &transaction);
	virtual void on_select_item(CTreelistviewView &view, select_item_transaction const &transaction);
	virtual void on_invalidate_items(CTreelistviewView &view, invalidate_item_transaction const &transaction);
	virtual void on_refresh_manually(CTreelistviewView &view);
	virtual void reset_data();
	virtual void on_list_view_notify(CTreelistviewView &view, NMHDR *notification, LRESULT &result, BOOL &handled);

private:
	friend hierarchy_item_container *find_block_hierarchy_container(tag_block_interface *block);

	void update_queued_selection();
	long get_row_from_item(long block_index) const;
	long get_item_from_row(long list_index) const;
	long get_row_count() const;
	void get_rows_from_items(bit_vector const &items, bit_vector *out_filtered_selection) const;
	void get_items_from_rows(bit_vector const &rows, bit_vector *out_global_selection) const;
	void clear_maps();
	void remove_items(bit_vector const &deleted_block_items);
	long add_item(long new_block_index);
	void set_selection(CTreelistviewView &view, long focus_index, bit_vector const &items);
	void sort_items();
	void rebuild_list(CTreelistviewView &view, bool restore_selection);

	/* the row of each element, NONE if it is not shown; the element of each row */
	array_template<long> m_block_to_list_map;
	array_template<long> m_list_to_block_map;

	/* what the list view said since the last refresh */
	bit_vector m_queued_selection;
	long m_queued_item_count;
	bool m_selection_queued;
	bool m_items_deleted;
	bool m_updating;

	block_field_extractor_base *m_field_extractor;
	bit_vector m_selected_items;

	/* one for each column after that of the names */
	array_template<long> m_column_widths;
	array_template<s_field_filter> m_columns;

	/* NONE while the elements stand in the order of the block */
	long m_sort_column;
	bool m_can_reorder;
	bool m_has_focus;
	long m_saved_row;
};

/* ---------- prototypes */

/* The node of the tree whose list shows this block, NULL if there is none. */
hierarchy_item_container *find_block_hierarchy_container(tag_block_interface *block);

#endif // __BLOCK_LIST_VIEW_NODE_H__
