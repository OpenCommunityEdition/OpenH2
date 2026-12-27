/* ---------- headers */

#include "stdafx.h"
#include "sapien/block_tree_view_node.h"

#include "sapien/bit_vector.h"
#include "sapien/block_hierarchy_item_container.h"
#include "sapien/block_node_information_factory.h"
#include "sapien/field_editing_blackboard.h"
#include "sapien/filtered_block_field_extractor.h"
#include "sapien/generic_blackboard.h"
#include "sapien/item_transactions.h"

#include <algorithm>

/* ---------- constants */

#define THIS_FILE ".\\block_tree_view_node.cpp"

enum
{
	TREE_NODE_PATH_TAG = 'tree'
};

/* ---------- types */

/* Rebuilds the children when the block is changed while their node is not the selected one. */
class c_filtered_tree_node_edit_handler : public post_handler<field_editing_message, field_editing_descriptor>
{
public:
	c_filtered_tree_node_edit_handler(block_tree_view_node *node, block_field_extractor_base *extractor) :
		m_node(node),
		m_extractor(extractor)
	{
		global_field_editing_blackboard->add_handler(this);
	}

	~c_filtered_tree_node_edit_handler()
	{
		global_field_editing_blackboard->remove_handler(this);
	}

	virtual bool can_handle_type(field_editing_descriptor const &descriptor);
	virtual void process_post(field_editing_message const &message);

	virtual void cleanup_handler()
	{
	}

private:
	block_tree_view_node *m_node;
	block_field_extractor_base *m_extractor;
};

/* ---------- code */

bool c_filtered_tree_node_edit_handler::can_handle_type(field_editing_descriptor const &descriptor)
{
	return descriptor.block == m_extractor->get_tag_block() || descriptor.block->get_parent() == m_extractor->get_tag_block();
}

void c_filtered_tree_node_edit_handler::process_post(field_editing_message const &message)
{
	switch (message.type)
	{
		case _field_editing_message_item_added:
		case _field_editing_message_items_deleted:
		case _field_editing_message_views_updated:
			m_node->reset_data();
			break;
	}
}

dword *block_tree_view_node::save_node_path(dword *path, long path_length)
{
	dword *result = save_node_path_internal(path, path_length, container);

	if (result && path_length - (result - path) > 0)
	{
		*result++ = TREE_NODE_PATH_TAG;
	}

	return result;
}

void block_tree_view_node::on_delete_item(CTreelistviewView &view, delete_item_transaction const &transaction)
{
	reset_data();
}

void block_tree_view_node::on_node_set_focus(CTreelistviewView &view)
{
	if (m_edit_handler.get())
	{
		global_field_editing_blackboard->remove_handler(m_edit_handler.get());
	}

	reset_data();
}

void block_tree_view_node::on_node_lose_focus(CTreelistviewView &view)
{
	if (m_edit_handler.get())
	{
		global_field_editing_blackboard->add_handler(m_edit_handler.get());
	}
}

HTREEITEM block_tree_view_node::get_last_tree_item()
{
	return child_items.size() > 0 ? (*(child_items.end() - 1))->tree_item : CTreeItem();
}

new_hierarchy_item *block_tree_view_node::find_node(dword const *path, long path_length)
{
	new_hierarchy_item *result = NULL;

	if (path_length > 1 && *path == TREE_NODE_PATH_TAG)
	{
		long count = child_items.size();

		for (long index = 0; index < count && !result; index++)
		{
			result = child_items[index]->find_node(path + 1, path_length - 1);
		}
	}

	return result;
}

void block_tree_view_node::add_children(long count)
{
	HTREEITEM insert_after = get_last_tree_item();

	if (!insert_after)
	{
		insert_after = container->get_insert_after(this);
	}

	long child_index = child_items.size();

	child_items.resize(child_index + count);

	for (; count > 0; count--)
	{
		long item_index = m_filtered_extractor ? m_displayed_items.element(child_index) : child_index;

		child_items[child_index] = m_factory->create_and_populate_block_hierarchy(container->tree_item, insert_after, this, container->node_info.get(), item_index);
		child_items[child_index]->set_index(item_index);
		insert_after = child_items[child_index]->tree_item.m_hTreeItem;
		child_index++;
	}
}

void block_tree_view_node::on_new_item(CTreelistviewView &view, new_item_transaction const &transaction)
{
	reset_data();

	if (child_items.size())
	{
		container->tree_item.Expand(TVE_EXPAND);
	}
}

__forceinline void block_tree_view_node::delete_children()
{
	long count = child_items.size();

	for (long index = 0; index < count; index++)
	{
		delete child_items[index];
		child_items[index] = NULL;
	}

	child_items.resize(0);
}

void block_tree_view_node::dispose_data(CTreelistviewView &view)
{
	delete_children();
}

void block_tree_view_node::remove_child(long index)
{
	match_assert(THIS_FILE, 280, index>=0 && index<child_items.size());

	delete child_items[index];
	dynamic_array_delete_element(&child_items, index);
}

void block_tree_view_node::remove_child_node(new_hierarchy_item *child)
{
	match_assert(THIS_FILE, 194, dynamic_cast<block_hierarchy_item_container *>(child));

	remove_child(std::find(child_items.begin(), child_items.end(), child) - child_items.begin());
	reset_data();
}

block_tree_view_node::block_tree_view_node(hierarchy_item_container *container, block_field_extractor_base *extractor, block_node_information_factory *factory) :
	hierarchy_contained_item(container),
	m_factory(factory),
	m_extractor(extractor),
	m_filtered_extractor(dynamic_cast<c_filtered_block_field_extractor *>(extractor)),
	m_resetting(false)
{
	m_edit_handler.reset(new c_filtered_tree_node_edit_handler(this, extractor));
}

block_tree_view_node::~block_tree_view_node()
{
	delete_children();
}

void block_tree_view_node::update_displayed_items()
{
	if (m_filtered_extractor)
	{
		m_displayed_items.clear();

		for (long item_index = 0, count = m_filtered_extractor->get_count(); item_index < count; item_index++)
		{
			if (m_filtered_extractor->can_display_element(item_index))
			{
				m_displayed_items.add_element(&item_index);
			}
		}
	}
}

long block_tree_view_node::find_child_index(long item_index)
{
	long result = NONE;

	if (m_filtered_extractor)
	{
		long child_index = std::lower_bound(m_displayed_items.begin(), m_displayed_items.end(), item_index) - m_displayed_items.begin();

		if (m_displayed_items.is_valid_index(child_index) && m_displayed_items.element(child_index))
		{
			result = child_index;
		}
	}
	else
	{
		result = item_index;
	}

	return result;
}

void block_tree_view_node::reset_data()
{
	if (!m_resetting)
	{
		m_resetting = true;

		update_displayed_items();

		long old_count = child_items.size();
		long block_count = m_filtered_extractor ? m_displayed_items.size() : m_extractor->get_count();

		if (old_count > block_count)
		{
			for (long index = old_count - 1; index >= block_count; index--)
			{
				child_items[index]->on_delete_node();
			}
		}
		else if (old_count < block_count)
		{
			add_children(block_count - old_count);
		}

		match_assert(THIS_FILE, 251, child_items.size()==block_count);

		for (long child_index = 0; child_index < block_count; child_index++)
		{
			block_hierarchy_item_container *child_item = child_items[child_index];

			child_item->set_index(m_filtered_extractor ? m_displayed_items.element(child_index) : child_index);
		}

		container->add_child_count(block_count - old_count);
		m_resetting = false;
	}
}

void block_tree_view_node::on_update(CTreelistviewView &view, bit_vector const &selected_items)
{
	for (long item_index = selected_items.first_set_flag(); item_index != NONE; item_index = selected_items.next_set_flag(item_index))
	{
		long child_index = find_child_index(item_index);

		if (child_index != NONE)
		{
			child_items[child_index]->invalidate_name();
		}
	}
}
