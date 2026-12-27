/* ---------- headers */

#include "stdafx.h"
#include "sapien/hierarchy_item_container.h"

#include "sapien/node_information_facade.h"
#include "sapien/node_information_factory.h"

/* ---------- constants */

#define THIS_FILE "hierarchy_item_container.cpp"

/* ---------- code */

hierarchy_item_container::hierarchy_item_container(WTL::CTreeItem const &parent_item, hierarchy_item_base *parent, node_information_facade *parent_facade, node_information_factory *factory, unsigned long flags, bool use_callbacks) :
	parent(parent)
{
	tree_item = parent_item.GetTreeView()->InsertItem(0, NULL, 0, 0, 0, 0, 0, parent_item.m_hTreeItem, TVI_LAST);
	factory->create_instance_and_populate_hierarchy(this, parent_facade, flags);
	tree_item.SetData((DWORD_PTR)this);

	if (use_callbacks)
	{
		tree_item.SetImage(I_IMAGECALLBACK, I_IMAGECALLBACK);
		tree_item.SetText(LPSTR_TEXTCALLBACK);
	}
}

hierarchy_item_container::~hierarchy_item_container()
{
	long item_count = items.size();

	for (long item_index = 0; item_index < item_count; item_index++)
	{
		delete items[item_index];
		items[item_index] = NULL;
	}

	items.resize(0);

	match_assert(THIS_FILE, 49, tree_item.GetData()==(DWORD_PTR)this);

	tree_item.Delete();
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
		if (path_length > 1)
		{
			new_hierarchy_item *item = NULL;
			long item_count = items.size();

			for (long item_index = 0; item_index < item_count && !item; item_index++)
			{
				item = items[item_index]->find_node(path + 1, path_length - 1);
			}

			result = item;
		}
		else
		{
			result = this;
		}
	}

	return result;
}

dword *hierarchy_item_container::save_node_path(dword *path, long path_length)
{
	dword *result = save_node_path_internal(path, path_length, parent);

	if (result)
	{
		path_length -= result - path;

		if (path_length > 0)
		{
			*result++ = node_info->get_node_tag();
		}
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

void hierarchy_item_container::on_delete_node(CTreelistviewView &view)
{
	match_assert(THIS_FILE, 156, FALSE);

	return;
}

void hierarchy_item_container::on_item_get_disp_info(LVITEM &item)
{
	for (dynamic_array_wrapper<hierarchy_item_base *>::iterator iter = items.begin(), end = items.end(); iter != end; ++iter)
	{
		(*iter)->on_item_get_disp_info(item);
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

long hierarchy_item_container::on_list_view_cache_hint(CTreelistviewView &view, NMLVODSTATECHANGE *state_change)
{
	for (dynamic_array_wrapper<hierarchy_item_base *>::iterator iter = items.begin(), end = items.end(); iter != end; ++iter)
	{
		(*iter)->on_list_view_cache_hint(view, state_change);
	}

	return 0;
}

void hierarchy_item_container::get_node_name(char *name, long maximum_length)
{
	strncpy(name, node_info->get_node_name(), maximum_length - 1);
	name[maximum_length - 1] = '\0';

	return;
}

void hierarchy_item_container::reset_data(CTreelistviewView &view)
{
	dynamic_array_wrapper<hierarchy_item_base *>::iterator iter = items.begin();
	dynamic_array_wrapper<hierarchy_item_base *>::iterator end = items.end();

	node_info->reset();

	for (; iter != end; ++iter)
	{
		(*iter)->reset_data(view);
	}

	return;
}
