/* ---------- headers */

#include "sapien/stdafx.h"
#include "sapien/block_list_view_node.h"
#include "sapien/block_field_extractor.h"
#include "sapien/hierarchy_view.h"
#include "sapien/item_transactions.h"

/* ---------- constants */

#define THIS_FILE "block_list_view_node.cpp"

/* ---------- code */

block_list_view_node::block_list_view_node(hierarchy_item_container *container, block_field_extractor *field_extractor) :
	hierarchy_contained_item(container),
	m_field_extractor(field_extractor),
	m_selected_items(0)
{
}

void block_list_view_node::on_node_set_focus(CTreelistviewView &view)
{
	m_field_extractor->reset();
	m_field_extractor->verify();

	long count = m_field_extractor->get_count();

	view.m_list_view.SetItemCount(count);
	m_selected_items.resize(count);
	m_selected_items.clear();

	for (long index = 0; index < count; index++)
	{
		long new_index = view.m_list_view.InsertItem(index, LPSTR_TEXTCALLBACK, I_IMAGECALLBACK);

		match_assert(THIS_FILE, 37, index==new_index);
	}
}

void block_list_view_node::on_node_lose_focus(CTreelistviewView &view)
{
	view.m_list_view.DeleteAllItems();
	m_selected_items.resize(0);
}

void block_list_view_node::on_item_get_disp_info(LVITEM &item)
{
	if (item.iItem != NONE && item.iItem < m_field_extractor->get_count())
	{
		if ((item.mask & LVIF_TEXT) != 0 && item.pszText != LPSTR_TEXTCALLBACK)
		{
			m_field_extractor->get_name(item.iItem, item.pszText, item.cchTextMax);
			item.mask |= LVIF_DI_SETITEM;
		}

		if ((item.mask & LVIF_IMAGE) != 0 && item.iImage == I_IMAGECALLBACK)
		{
			item.iImage = m_selected_items.get_flag(item.iItem) ? 1 : 0;
		}
	}
}

void block_list_view_node::on_update(CTreelistviewView &view, bit_vector const &selected_items)
{
	validate_list_selection_state(view.m_list_view, selected_items);

	for (int index = view.m_list_view.GetNextItem(NONE, LVNI_SELECTED); index != NONE; index = view.m_list_view.GetNextItem(index, LVNI_SELECTED))
	{
		view.m_list_view.SetItemText(index, 0, LPSTR_TEXTCALLBACK);
	}
}

void block_list_view_node::on_new_item(CTreelistviewView &view, new_item_transaction const &transaction)
{
	long new_index = view.m_list_view.InsertItem(transaction.new_index, LPSTR_TEXTCALLBACK, I_IMAGECALLBACK);

	match_assert(THIS_FILE, 117, new_index==transaction.new_index);

	m_selected_items.resize(view.m_list_view.GetItemCount());
}

void block_list_view_node::on_delete_item(CTreelistviewView &view, delete_item_transaction const &transaction)
{
	validate_list_selection_state(view.m_list_view, transaction.deleted_items);
	m_selected_items.resize(view.m_list_view.GetItemCount());

	for (int index = view.m_list_view.GetNextItem(NONE, LVNI_SELECTED); index != NONE; index = view.m_list_view.GetNextItem(NONE, LVNI_SELECTED))
	{
		view.m_list_view.DeleteItem(index);
	}

	dynamic_array_wrapper<long> invalid_item_indices;

	for (long next_item = m_selected_items.first_set_flag(); next_item != NONE; next_item = m_selected_items.next_set_flag(next_item))
	{
		invalid_item_indices.push_back(next_item);
	}

	m_selected_items.clear();

	if (invalid_item_indices.size())
	{
		long count = invalid_item_indices.size();
		long i;

		for (i = 0; i < count; i++)
		{
			long marked_item = invalid_item_indices[i];

			if (transaction.deleted_items.get_flag(marked_item))
			{
				invalid_item_indices[i] = NONE;
			}
			else
			{
				long deleted_count = transaction.deleted_items.set_flag_count_range(0, marked_item);

				invalid_item_indices[i] = marked_item - deleted_count;
			}
		}

		for (i = 0; i < count; i++)
		{
			long marked_item = invalid_item_indices[i];

			if (marked_item != NONE)
			{
				m_selected_items.set_flag(marked_item, true);
			}
		}
	}
}

void block_list_view_node::on_select_item(CTreelistviewView &view, select_item_transaction const &transaction)
{
}

void block_list_view_node::on_invalidate_items(CTreelistviewView &view, invalidate_item_transaction const &transaction)
{
	bit_vector changed_items(m_selected_items);

	changed_items ^= transaction.items;

	for (long index = changed_items.first_set_flag(); index != NONE; index = changed_items.next_set_flag(index))
	{
		view.m_list_view.SetItem(index, 0, LVIF_IMAGE, NULL, I_IMAGECALLBACK, 0, 0, 0);
	}

	m_selected_items = transaction.items;
}

long block_list_view_node::on_list_view_cache_hint(CTreelistviewView &view, NMLVODSTATECHANGE *state_change)
{
	return 0;
}

void block_list_view_node::reset_data(CTreelistviewView &view)
{
}
