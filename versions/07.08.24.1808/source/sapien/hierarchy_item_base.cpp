/* ---------- headers */

#include "stdafx.h"

#include "sapien/hierarchy_item_base.h"
#include "sapien/hierarchy_item_container.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\hierarchy_item_base.cpp"

/* ---------- code */

void hierarchy_item_base::on_update(CTreelistviewView &view, bit_vector const &selected_items)
{
}

new_hierarchy_item *hierarchy_item_base::find_node(dword const *path, long path_length)
{
	return NULL;
}

dword *hierarchy_item_base::save_node_path(dword *path, long path_length)
{
	return path;
}

void hierarchy_item_base::on_node_get_disp_info(TVITEM &item, WTL::CTreeItem &tree_item)
{
}

void hierarchy_item_base::on_node_set_focus(CTreelistviewView &view)
{
}

void hierarchy_item_base::on_node_lose_focus(CTreelistviewView &view)
{
}

void hierarchy_item_base::on_delete_node()
{
}

void hierarchy_item_base::remove_child_node(new_hierarchy_item *child)
{
	match_line_base(52);

	match_assert(THIS_FILE, __LINE__Var + 1, FALSE);
}

void hierarchy_item_base::on_item_get_disp_info(CTreelistviewView &view, LVITEM &item)
{
}

void hierarchy_item_base::on_new_item(CTreelistviewView &view, new_item_transaction const &transaction)
{
}

void hierarchy_item_base::on_delete_item(CTreelistviewView &view, delete_item_transaction const &transaction)
{
}

void hierarchy_item_base::on_select_item(CTreelistviewView &view, select_item_transaction const &transaction)
{
}

void hierarchy_item_base::on_invalidate_items(CTreelistviewView &view, invalidate_item_transaction const &transaction)
{
}

void hierarchy_item_base::on_refresh_manually(CTreelistviewView &view)
{
}

void hierarchy_item_base::on_list_view_notify(CTreelistviewView &view, NMHDR *notification, LRESULT &result, BOOL &handled)
{
}

void hierarchy_item_base::reset_data()
{
}

void hierarchy_item_base::dispose_data(CTreelistviewView &view)
{
}

HTREEITEM hierarchy_item_base::get_last_tree_item()
{
	return NULL;
}

dword *hierarchy_item_base::save_node_path_internal(dword *path, long path_length, hierarchy_item_base *parent)
{
	dword *result = path;

	if (parent)
	{
		result = parent->save_node_path(result, path_length);
		path_length = result ? path_length - (result - path) : 0;
	}

	return result;
}

hierarchy_contained_item::hierarchy_contained_item(hierarchy_item_container *container) :
	container(container)
{
}

dword *hierarchy_contained_item::save_node_path(dword *path, long path_length)
{
	return save_node_path_internal(path, path_length, container);
}
