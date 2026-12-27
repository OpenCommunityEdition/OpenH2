/* ---------- headers */

#include "stdafx.h"
#include "sapien/block_list_view_node.h"

#include "guerilla/tag_information.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/hierarchy_view.h"
#include "sapien/item_transactions.h"

#include <algorithm>
#include <functional>

/* ---------- constants */

#define THIS_FILE ".\\block_list_view_node.cpp"

enum
{
	k_default_column_width = 75,
	k_maximum_column_name_length = 64,
	k_maximum_field_value_name_length = 256
};

/* ---------- types */

typedef std::map<tag_block_interface *, block_list_view_node *> block_list_view_node_map;

/* Compares two elements of a block by what a column shows of them. */
class c_field_value_name_compare
{
public:
	c_field_value_name_compare(block_field_extractor_base *block, tag_field const *field, long field_offset, bool ascending) :
		m_ascending(ascending)
	{
		for (long index = 0, count = block->get_count(); index < count; index++)
		{
			CString field_name;

			block->get_field_value_name(index, field, field_offset, field_name.GetBuffer(k_maximum_field_value_name_length), k_maximum_field_value_name_length);
			field_name.ReleaseBuffer();
			m_field_names.push_back(field_name);
		}
	}

	bool operator()(long a, long b) const
	{
		return m_ascending ? m_field_names.at(a) < m_field_names.at(b) : m_field_names.at(a) > m_field_names.at(b);
	}

private:
	std::vector<CString> m_field_names;
	bool m_ascending;
};

/* Finds the order in which the elements of a block are shown. */
template<typename t_compare>
class c_block_sorter
{
public:
	c_block_sorter(block_field_extractor_base *extractor, tag_field const *field, long field_offset, bool ascending) :
		m_extractor(extractor),
		m_compare(extractor, field, field_offset, ascending)
	{
	}

	void sort(array_template<long> &out_forward_map, array_template<long> &row_items)
	{
		row_items.resize(0);

		for (long item_index = 0, count = m_extractor->get_count(); item_index < count; item_index++)
		{
			if (m_extractor->can_display_element(item_index))
			{
				row_items.add_element(&item_index);
			}
		}

		std::stable_sort(row_items.begin(), row_items.end(), m_compare);

		out_forward_map.resize(m_extractor->get_count());
		std::fill(out_forward_map.begin(), out_forward_map.end(), NONE);

		for (long row_index = 0, row_count = row_items.size(); row_index < row_count; row_index++)
		{
			long forward_map_index = row_items.element(row_index);

			if (forward_map_index != NONE)
			{
				out_forward_map.element(forward_map_index) = row_index;
			}
		}
	}

private:
	block_field_extractor_base *m_extractor;
	t_compare m_compare;
};

/* ---------- globals */

static block_list_view_node_map global_block_list_view_nodes;

/* ---------- code */

block_list_view_node::block_list_view_node(hierarchy_item_container *container, block_field_extractor_base *field_extractor) :
	hierarchy_contained_item(container),
	m_queued_selection(0),
	m_field_extractor(field_extractor),
	m_selected_items(0),
	m_sort_column(NONE),
	m_has_focus(false)
{
	global_block_list_view_nodes[m_field_extractor->get_tag_block()] = this;

	m_field_extractor->get_filters(&m_columns);
	m_column_widths.resize_fill(m_columns.size(), 0);
	std::fill(m_column_widths.begin(), m_column_widths.end(), k_default_column_width);

	m_saved_row = NONE;
}

block_list_view_node::~block_list_view_node()
{
	if (global_block_list_view_nodes[m_field_extractor->get_tag_block()] == this)
	{
		global_block_list_view_nodes.erase(m_field_extractor->get_tag_block());
	}
}

hierarchy_item_container *find_block_hierarchy_container(tag_block_interface *block)
{
	hierarchy_item_container *container = NULL;
	block_list_view_node *node = global_block_list_view_nodes[block];

	if (node)
	{
		container = node->get_container();
	}

	return container;
}

void block_list_view_node::update_queued_selection()
{
	m_queued_selection.resize(m_queued_item_count);

	if (m_items_deleted)
	{
		m_queued_selection.clear();
		m_items_deleted = false;
	}
}

void block_list_view_node::get_rows_from_items(bit_vector const &items, bit_vector &out_filtered_selection) const
{
	out_filtered_selection.resize(m_list_to_block_map.size());
	out_filtered_selection.clear();

	for (long item_index = items.first_set_flag(); item_index != NONE; item_index = items.next_set_flag(item_index))
	{
		long row_index = m_block_to_list_map.element(item_index);

		if (row_index != NONE)
		{
			out_filtered_selection.set_flag(row_index, true);
		}
	}
}

void block_list_view_node::get_items_from_rows(bit_vector const &rows, bit_vector &out_global_selection) const
{
	out_global_selection.resize(m_field_extractor->get_count());
	out_global_selection.clear();

	for (long row_index = rows.first_set_flag(); row_index != NONE; row_index = rows.next_set_flag(row_index))
	{
		out_global_selection.set_flag(get_item_from_row(row_index), true);
	}
}

void block_list_view_node::remove_items(bit_vector const &deleted_block_items)
{
	bit_vector deleted_list_items(m_list_to_block_map.size());

	deleted_list_items.clear();

	long item_count = m_block_to_list_map.size();
	long deleted_count = 0;
	long index;

	for (index = 0; index < item_count; index++)
	{
		long list_index = m_block_to_list_map.element(index);

		if (deleted_block_items.get_flag(index))
		{
			deleted_count++;

			if (list_index != NONE)
			{
				deleted_list_items.set_flag(list_index, true);
			}
		}
		else if (list_index != NONE)
		{
			m_list_to_block_map.element(list_index) -= deleted_count;
		}
	}

	for (index = deleted_block_items.last_set_flag(); index != NONE; index = deleted_block_items.prev_set_flag(index))
	{
		m_block_to_list_map.delete_element(index);
	}

	for (index = deleted_list_items.last_set_flag(); index != NONE; index = deleted_list_items.prev_set_flag(index))
	{
		m_list_to_block_map.delete_element(index);
	}

	long row_count = m_list_to_block_map.size();

	for (index = 0; index < row_count; index++)
	{
		m_block_to_list_map.element(m_list_to_block_map.element(index)) = index;
	}
}

long block_list_view_node::add_item(long new_block_index)
{
	long new_list_index = m_list_to_block_map.size();

	m_block_to_list_map.add_element(&new_list_index);
	m_list_to_block_map.add_element(&new_block_index);

	return new_list_index;
}

void block_list_view_node::set_selection(CTreelistviewView &view, long focus_index, bit_vector const &items)
{
	c_reentrancy_guard selection_lock(&m_updating);

	if (!selection_lock.already_entered())
	{
		get_rows_from_items(items, m_queued_selection);
		m_queued_item_count = m_queued_selection.size();
		m_selection_queued = false;

		int focused_row = view.m_list_view.GetNextItem(NONE, LVNI_FOCUSED);

		if (focused_row != NONE)
		{
			view.m_list_view.SetItemState(focused_row, 0, LVIS_FOCUSED);
		}

		if (focus_index != NONE)
		{
			long row_index = m_block_to_list_map.element(focus_index);

			if (row_index != NONE)
			{
				view.m_list_view.SetItemState(row_index, LVIS_FOCUSED, LVIS_FOCUSED);
			}
		}

		bit_vector selection_state(m_queued_selection);

		for (int row_index = view.m_list_view.GetNextItem(NONE, LVNI_SELECTED); row_index != NONE; row_index = view.m_list_view.GetNextItem(NONE, LVNI_SELECTED))
		{
			if (!selection_state.get_flag(row_index))
			{
				view.m_list_view.SetItemState(row_index, 0, LVIS_SELECTED);
			}
			else
			{
				selection_state.set_flag(row_index, false);
			}
		}

		for (long selected_row = m_queued_selection.first_set_flag(); selected_row != NONE; selected_row = m_queued_selection.next_set_flag(selected_row))
		{
			view.m_list_view.SetItemState(selected_row, LVIS_SELECTED, LVIS_SELECTED);
		}
	}

	{
		bit_vector filtered_selection;

		get_rows_from_items(items, filtered_selection);
		validate_list_selection_state(view.m_list_view, filtered_selection);
	}
}

void block_list_view_node::sort_items()
{
	m_list_to_block_map.clear();
	m_block_to_list_map.clear();

	if (m_sort_column == NONE)
	{
		for (long item_index = 0, count = m_field_extractor->get_count(); item_index < count; item_index++)
		{
			if (m_field_extractor->can_display_element(item_index))
			{
				m_list_to_block_map.add_element(&item_index);
			}
		}

		m_block_to_list_map.resize(m_field_extractor->get_count());
		std::fill(m_block_to_list_map.begin(), m_block_to_list_map.end(), NONE);

		for (long row_index = 0, row_count = m_list_to_block_map.size(); row_index < row_count; row_index++)
		{
			m_block_to_list_map.element(m_list_to_block_map.element(row_index)) = row_index;
		}
	}
	else
	{
		s_field_filter const &column = m_columns.element(m_sort_column);
		c_block_sorter<c_field_value_name_compare> filter(m_field_extractor, column.field, column.offset, true);

		filter.sort(m_block_to_list_map, m_list_to_block_map);
	}
}

void block_list_view_node::rebuild_list(CTreelistviewView &view, bool restore_selection)
{
	{
		c_reentrancy_guard update_lock(&m_updating);

		sort_items();

		long row_count = m_list_to_block_map.size();
		long old_row_count = view.m_list_view.GetItemCount();
		long common_row_count = MIN(old_row_count, row_count);
		long column_count = view.m_list_view.GetHeader().GetItemCount();

		view.m_list_view.SetItemCount(row_count);

		for (long row_index = old_row_count; row_index > row_count; row_index--)
		{
			view.m_list_view.DeleteItem(row_index - 1);
		}

		for (long row_index = 0; row_index < common_row_count; row_index++)
		{
			for (long column_index = 0; column_index < column_count; column_index++)
			{
				view.m_list_view.SetItem(row_index, column_index, LVIF_TEXT, LPSTR_TEXTCALLBACK, 0, 0, 0, 0);
			}
		}

		for (long row_index = old_row_count; row_index < row_count; row_index++)
		{
			view.m_list_view.InsertItem(row_index, LPSTR_TEXTCALLBACK, I_IMAGECALLBACK);
		}
	}

	if (restore_selection)
	{
		set_selection(view, global_editor_facade->get_current_focus_index(), global_editor_facade->get_current_selection());
	}

	/* the rows can be moved only if they are the elements of the block in their order */
	view.m_list_view.allow_drag(m_sort_column == NONE && m_can_reorder && m_list_to_block_map.size() == m_block_to_list_map.size());
}

void block_list_view_node::on_node_set_focus(CTreelistviewView &view)
{
	m_has_focus = true;
	m_field_extractor->reset();
	m_field_extractor->verify();

	long fixed_column_count = 0;
	long column_count = m_columns.size();

	for (long column_index = 0; column_index < column_count; column_index++)
	{
		s_field_filter const &column = m_columns.element(column_index);
		char field_name[k_maximum_column_name_length];
		int new_index;

		field_information::unpack_name_field(field_name, column.field->name, sizeof(field_name), NONE);

		if (column.priority < 0)
		{
			new_index = fixed_column_count++;
		}
		else
		{
			new_index = view.m_list_view.GetHeader().GetItemCount();
		}

		new_index = view.m_list_view.InsertColumn(new_index, field_name, LVCFMT_LEFT, m_column_widths.element(column_index), column_index);

		HDITEM hdi;

		hdi.mask = HDI_LPARAM;
		hdi.lParam = column_index + 1;
		view.m_list_view.GetHeader().SetItem(new_index, &hdi);
	}

	if (m_selected_items.size() != m_field_extractor->get_count())
	{
		m_selected_items.resize(m_field_extractor->get_count());
		m_selected_items.clear();
	}

	m_updating = false;
	m_selection_queued = false;
	m_items_deleted = false;
	m_queued_item_count = 0;
	m_queued_selection.resize(0);
	m_can_reorder = true;

	rebuild_list(view, false);

	long row_index = m_saved_row < 0 ? 0 : MIN(m_saved_row, view.m_list_view.GetItemCount() - 1);

	if (row_index == m_saved_row)
	{
		view.m_list_view.SetItemState(m_saved_row, LVIS_FOCUSED | LVIS_SELECTED, LVIS_FOCUSED | LVIS_SELECTED);
		m_saved_row = NONE;
	}
}

void block_list_view_node::on_node_lose_focus(CTreelistviewView &view)
{
	m_has_focus = false;
	m_saved_row = view.m_list_view.GetNextItem(NONE, LVNI_FOCUSED | LVNI_SELECTED);
	view.m_list_view.DeleteAllItems();

	for (long header_index = view.m_list_view.GetHeader().GetItemCount() - 1; header_index >= 0; header_index--)
	{
		HDITEM hdi;

		hdi.mask = HDI_WIDTH | HDI_LPARAM;
		view.m_list_view.GetHeader().GetItem(header_index, &hdi);

		long column_index = hdi.lParam - 1;

		if (m_column_widths.is_valid_index(column_index))
		{
			m_column_widths.element(column_index) = hdi.cxy;
			view.m_list_view.DeleteColumn(header_index);
		}
	}

	m_selected_items.resize(0);
	m_queued_selection.resize(0);
	m_queued_item_count = 0;
	m_block_to_list_map.clear();
	m_list_to_block_map.clear();
}

void block_list_view_node::on_item_get_disp_info(CTreelistviewView &view, LVITEM &item)
{
	if (item.iItem != NONE)
	{
		long item_index = m_list_to_block_map.element(item.iItem);

		if (IN_RANGE(item_index, 0, m_field_extractor->get_count() - 1))
		{
			if ((item.mask & LVIF_TEXT) != 0 && item.pszText != LPSTR_TEXTCALLBACK)
			{
				HDITEM hdi;

				hdi.mask = HDI_LPARAM;

				if (view.m_list_view.GetHeader().GetItem(item.iSubItem, &hdi))
				{
					long column_index = hdi.lParam - 1;

					if (column_index == NONE)
					{
						m_field_extractor->get_name(item_index, item.pszText, item.cchTextMax);
					}
					else
					{
						s_field_filter const &column = m_columns.element(column_index);

						m_field_extractor->get_field_value_name(item_index, column.field, column.offset, item.pszText, item.cchTextMax);

						if (item.cchTextMax > 0 && item.pszText[0] == '~')
						{
							item.pszText[0] = ' ';
						}
					}

					item.mask |= LVIF_DI_SETITEM;
				}
			}

			if ((item.mask & LVIF_IMAGE) != 0 && item.iImage == I_IMAGECALLBACK)
			{
				item.iImage = m_selected_items.get_flag(item_index) ? 1 : 0;
			}
		}
	}
}

void block_list_view_node::on_update(CTreelistviewView &view, bit_vector const &selected_items)
{
	{
		bit_vector filtered_selection;

		get_rows_from_items(selected_items, filtered_selection);
		validate_list_selection_state(view.m_list_view, filtered_selection);
	}

	for (int row_index = view.m_list_view.GetNextItem(NONE, LVNI_SELECTED); row_index != NONE; row_index = view.m_list_view.GetNextItem(row_index, LVNI_SELECTED))
	{
		for (long column_index = 0, column_count = view.m_list_view.GetHeader().GetItemCount(); column_index < column_count; column_index++)
		{
			view.m_list_view.SetItem(row_index, column_index, LVIF_TEXT, LPSTR_TEXTCALLBACK, 0, 0, 0, 0);
		}
	}
}

void block_list_view_node::on_new_item(CTreelistviewView &view, new_item_transaction const &transaction)
{
	view.m_list_view.InsertItem(add_item(transaction.new_index), LPSTR_TEXTCALLBACK, I_IMAGECALLBACK);
	m_selected_items.insert(transaction.new_index, false);
}

void block_list_view_node::on_delete_item(CTreelistviewView &view, delete_item_transaction const &transaction)
{
	bit_vector filtered_selection;

	get_rows_from_items(transaction.deleted_items, filtered_selection);
	validate_list_selection_state(view.m_list_view, filtered_selection);
	remove_items(transaction.deleted_items);

	for (int row_index = view.m_list_view.GetNextItem(NONE, LVNI_SELECTED); row_index != NONE; row_index = view.m_list_view.GetNextItem(NONE, LVNI_SELECTED))
	{
		view.m_list_view.DeleteItem(row_index);
	}

	dynamic_array_wrapper<long> invalid_item_indices;

	for (long next_item = m_selected_items.first_set_flag(); next_item != NONE; next_item = m_selected_items.next_set_flag(next_item))
	{
		invalid_item_indices.push_back(next_item);
	}

	m_selected_items.resize(transaction.deleted_items.size() - transaction.deleted_items.set_flag_count());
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
	set_selection(view, transaction.focus_index, transaction.current_selected_items);
}

void block_list_view_node::on_invalidate_items(CTreelistviewView &view, invalidate_item_transaction const &transaction)
{
	if (m_has_focus)
	{
		bit_vector changed_items(m_selected_items);

		changed_items.resize(transaction.items.size());
		changed_items ^= transaction.items;

		for (long item_index = changed_items.first_set_flag(); item_index != NONE; item_index = changed_items.next_set_flag(item_index))
		{
			long row_index = m_block_to_list_map.element(item_index);

			if (row_index != NONE)
			{
				view.m_list_view.SetItem(row_index, 0, LVIF_IMAGE, NULL, I_IMAGECALLBACK, 0, 0, 0);
			}
		}
	}

	m_selected_items = transaction.items;
}

void block_list_view_node::on_refresh_manually(CTreelistviewView &view)
{
	c_reentrancy_guard selection_lock(&m_updating);

	if (!selection_lock.already_entered() && m_selection_queued)
	{
		long focus_index = view.m_list_view.GetNextItem(NONE, LVNI_FOCUSED);

		update_queued_selection();
		validate_list_selection_state(view.m_list_view, m_queued_selection);

		{
			bit_vector new_global_selection;

			get_items_from_rows(m_queued_selection, new_global_selection);
			global_hierarchy_facade_interface->set_selection_direct(get_item_from_row(focus_index), new_global_selection);
		}

		m_selection_queued = false;
	}
}

void block_list_view_node::on_list_view_notify(CTreelistviewView &view, NMHDR *notification, LRESULT &result, BOOL &handled)
{
	handled = TRUE;

	switch (notification->code)
	{
		case LVN_ITEMCHANGED:
		{
			NMLISTVIEW const *change = (NMLISTVIEW const *)notification;
			c_reentrancy_guard selection_lock(&m_updating);

			if (!selection_lock.already_entered() && (change->uChanged & LVIF_STATE) != 0 && ((change->uNewState ^ change->uOldState) & LVIS_SELECTED) != 0)
			{
				update_queued_selection();

				if (change->iItem != NONE)
				{
					m_queued_selection.set_flag(change->iItem, (change->uNewState & LVIS_SELECTED) != 0);
				}
				else if ((change->uNewState & LVIS_SELECTED) != 0)
				{
					m_queued_selection.set();
				}
				else
				{
					m_queued_selection.clear();
				}

				if (!m_selection_queued)
				{
					view.request_refresh();
				}

				m_selection_queued = true;
			}
			break;
		}

		case LVN_INSERTITEM:
		{
			m_queued_item_count++;
			break;
		}

		case LVN_DELETEITEM:
		{
			m_queued_item_count--;
			m_items_deleted = true;
			break;
		}

		case LVN_DELETEALLITEMS:
		{
			m_queued_item_count = 0;
			m_queued_selection.resize(0);
			result = TRUE;
			break;
		}

		case LVN_COLUMNCLICK:
		{
			HDITEM hdi;

			hdi.mask = HDI_LPARAM;

			if (view.m_list_view.GetHeader().GetItem(((NMLISTVIEW *)notification)->iSubItem, &hdi))
			{
				m_sort_column = hdi.lParam - 1;
				rebuild_list(view, true);
			}
			break;
		}

		case LVN_KEYDOWN:
		{
			if (((NMLVKEYDOWN *)notification)->wVKey == VK_F5)
			{
				rebuild_list(view, true);
			}
			else
			{
				handled = FALSE;
			}
			break;
		}

		default:
		{
			handled = FALSE;
			break;
		}
	}
}
