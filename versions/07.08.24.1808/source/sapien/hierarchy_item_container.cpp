/* ---------- headers */

#include "stdafx.h"
#include "sapien/hierarchy_item_container.h"

#include "sapien/node_information_facade.h"
#include "sapien/node_information_factory.h"

#include "architect/h2alang/h2alang.h"

#include <algorithm>

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\hierarchy_item_container.cpp"

/* ---------- code */

hierarchy_item_container::hierarchy_item_container(WTL::CTreeItem const &parent_item, hierarchy_item_base *parent, node_information_facade *parent_facade, node_information_factory *factory, unsigned long flags, bool use_callbacks, HTREEITEM insert_after) :
	uses_parent_tree_item(factory->uses_parent_tree_item()),
	parent(parent),
	child_count(0)
{
	if (!uses_parent_tree_item)
	{
		tree_item = parent_item.m_pTreeView->InsertItem(0, NULL, 0, 0, 0, 0, 0, parent_item.m_hTreeItem, insert_after);
	}
	else
	{
		tree_item = parent_item;
	}

	factory->create_instance_and_populate_hierarchy(this, parent_facade, flags);

	if (!uses_parent_tree_item)
	{
		tree_item.SetData((DWORD_PTR)this);

		if (use_callbacks)
		{
			tree_item.SetImage(I_IMAGECALLBACK, I_IMAGECALLBACK);
			tree_item.SetText(LPSTR_TEXTCALLBACK);
		}
	}
}

hierarchy_item_container::~hierarchy_item_container()
{
	match_line_base(55);

	long item_count = items.size();

	for (long item_index = 0; item_index < item_count; item_index++)
	{
		delete items[item_index];
		items[item_index] = NULL;
	}

	items.resize(0);

	if (!uses_parent_tree_item)
	{
		match_assert(THIS_FILE, __LINE__Var + 12, tree_item.GetData()==(DWORD_PTR)this);

		tree_item.Delete();
	}
	else
	{
		tree_item = NULL;
	}
}

void hierarchy_item_container::on_update(CTreelistviewView &view, bit_vector const &selected_items)
{
	for (dynamic_array_wrapper<hierarchy_item_base *>::iterator iter = items.begin(), end = items.end(); iter != end; ++iter)
	{
		(*iter)->on_update(view, selected_items);
	}

	return;
}

new_hierarchy_item *hierarchy_item_container::find_node(dword const *path, long path_length)
{
	new_hierarchy_item *result = NULL;

	if (path_length > 0 && *path == node_info->get_node_tag())
	{
		result = this;

		if (path_length > 1)
		{
			long item_index;
			long item_count = items.size();
			new_hierarchy_item *item = NULL;

			for (item_index = 0; item_index < item_count && !item; item_index++)
			{
				item = items[item_index]->find_node(path + 1, path_length - 1);
			}

			result = item;
		}
	}

	return result;
}

dword *hierarchy_item_container::save_node_path(dword *path, long path_length)
{
	dword *result = save_node_path_internal(path, path_length, parent);

	path_length = result ? path_length - (result - path) : 0;

	if (path_length > 0 && result)
	{
		*result = node_info->get_node_tag();
		result++;
	}

	return result;
}

void hierarchy_item_container::on_node_get_disp_info(TVITEM &item, WTL::CTreeItem &tree_item)
{
	for (dynamic_array_wrapper<hierarchy_item_base *>::iterator iter = items.begin(), end = items.end(); iter != end; ++iter)
	{
		(*iter)->on_node_get_disp_info(item, tree_item);
	}

	return;
}

void hierarchy_item_container::on_node_set_focus(CTreelistviewView &view)
{
	for (dynamic_array_wrapper<hierarchy_item_base *>::iterator iter = items.begin(), end = items.end(); iter != end; ++iter)
	{
		(*iter)->on_node_set_focus(view);
	}

	return;
}

void hierarchy_item_container::on_node_lose_focus(CTreelistviewView &view)
{
	for (dynamic_array_wrapper<hierarchy_item_base *>::iterator iter = items.begin(), end = items.end(); iter != end; ++iter)
	{
		(*iter)->on_node_lose_focus(view);
	}

	return;
}

void hierarchy_item_container::on_delete_node()
{
	match_line_base(185);

	match_assert(THIS_FILE, __LINE__Var + 2, FALSE);

	return;
}

void hierarchy_item_container::on_item_get_disp_info(CTreelistviewView &view, LVITEM &item)
{
	for (dynamic_array_wrapper<hierarchy_item_base *>::iterator iter = items.begin(), end = items.end(); iter != end; ++iter)
	{
		(*iter)->on_item_get_disp_info(view, item);
	}

	return;
}

void hierarchy_item_container::on_new_item(CTreelistviewView &view, new_item_transaction const &transaction)
{
	for (dynamic_array_wrapper<hierarchy_item_base *>::iterator iter = items.begin(), end = items.end(); iter != end; ++iter)
	{
		(*iter)->on_new_item(view, transaction);
	}

	return;
}

void hierarchy_item_container::on_delete_item(CTreelistviewView &view, delete_item_transaction const &transaction)
{
	for (dynamic_array_wrapper<hierarchy_item_base *>::iterator iter = items.begin(), end = items.end(); iter != end; ++iter)
	{
		(*iter)->on_delete_item(view, transaction);
	}

	return;
}

void hierarchy_item_container::on_select_item(CTreelistviewView &view, select_item_transaction const &transaction)
{
	for (dynamic_array_wrapper<hierarchy_item_base *>::iterator iter = items.begin(), end = items.end(); iter != end; ++iter)
	{
		(*iter)->on_select_item(view, transaction);
	}

	return;
}

void hierarchy_item_container::on_invalidate_items(CTreelistviewView &view, invalidate_item_transaction const &transaction)
{
	for (dynamic_array_wrapper<hierarchy_item_base *>::iterator iter = items.begin(), end = items.end(); iter != end; ++iter)
	{
		(*iter)->on_invalidate_items(view, transaction);
	}

	return;
}

void hierarchy_item_container::on_refresh_manually(CTreelistviewView &view)
{
	for (dynamic_array_wrapper<hierarchy_item_base *>::iterator iter = items.begin(), end = items.end(); iter != end; ++iter)
	{
		(*iter)->on_refresh_manually(view);
	}

	return;
}

void hierarchy_item_container::on_list_view_notify(CTreelistviewView &view, NMHDR *notification, LRESULT &result, BOOL &handled)
{
	for (dynamic_array_wrapper<hierarchy_item_base *>::iterator iter = items.begin(), end = items.end(); iter != end; ++iter)
	{
		(*iter)->on_list_view_notify(view, notification, result, handled);
	}

	return;
}

void hierarchy_item_container::for_each_item(void (*function)(new_hierarchy_item *item, long data), long data)
{
	for (dynamic_array_wrapper<hierarchy_item_base *>::iterator iter = items.begin(), end = items.end(); iter != end; ++iter)
	{
		function(*iter, data);
	}

	return;
}

void hierarchy_item_container::get_node_name(wchar_t *name, long maximum_length)
{
	csstrnzcpy(name, c_string_resource(node_info->get_node_name()).c_str(), maximum_length);

	return;
}

void hierarchy_item_container::reset_data()
{
	dynamic_array_wrapper<hierarchy_item_base *>::iterator iter = items.begin();
	dynamic_array_wrapper<hierarchy_item_base *>::iterator end = items.end();

	node_info->reset();

	for (; iter != end; ++iter)
	{
		(*iter)->reset_data();
	}

	return;
}

void hierarchy_item_container::dispose_data(CTreelistviewView &view)
{
	for (dynamic_array_wrapper<hierarchy_item_base *>::iterator iter = items.begin(), end = items.end(); iter != end; ++iter)
	{
		(*iter)->dispose_data(view);
	}

	return;
}

HTREEITEM hierarchy_item_container::get_insert_after(hierarchy_item_base *item)
{
	HTREEITEM result = TVI_LAST;
	dynamic_array_wrapper<hierarchy_item_base *>::iterator begin = items.begin();
	dynamic_array_wrapper<hierarchy_item_base *>::iterator end = items.end();
	dynamic_array_wrapper<hierarchy_item_base *>::iterator iter = std::find(begin, end, item);

	if (iter != end)
	{
		result = TVI_FIRST;

		if (iter != begin)
		{
			HTREEITEM last_tree_item = (*(iter - 1))->get_last_tree_item();

			if (last_tree_item)
			{
				result = last_tree_item;
			}
		}
	}

	return result;
}

void hierarchy_item_container::add_child_count(long count)
{
	bool was_empty = child_count == 0;

	child_count += count;

	bool is_empty = child_count == 0;

	if (was_empty != is_empty)
	{
		TVITEM tvi;

		tvi.cChildren = child_count;
		tvi.hItem = tree_item;
		tvi.mask = TVIF_HANDLE | TVIF_CHILDREN;
		tree_item.GetTreeView()->SetItem(&tvi);
	}

	return;
}
