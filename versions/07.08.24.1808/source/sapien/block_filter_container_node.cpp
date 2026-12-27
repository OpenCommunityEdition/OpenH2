/* ---------- headers */

#include "stdafx.h"
#include "sapien/block_filter_container_node.h"
#include "sapien/block_hierarchy_filter_container.h"
#include "sapien/block_node_information_factory.h"
#include "sapien/editor_folders.h"
#include "sapien/tag_block_interface.h"
#include "tag_files/editor_block_filter.h"
#include "tag_files/tag_group_editing.h"
#include "tag_files/tag_groups.h"
#include "toolbox/tag_helpers.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\block_filter_container_node.cpp"

enum
{
	FOLDER_NODE_PATH_TAG= 'filt',

	/* the field holds the index of a folder of the editor */
	EDITOR_FOLDER_TAG= 'ugly'
};

/* ---------- globals */

extern tag_block_definition g_scenario_editor_folder_block;

/* ---------- code */

dword *c_block_filter_container_node::save_node_path(dword *path, long path_length)
{
	dword *path_end = save_node_path_internal(path, path_length, container);

	path_length = path_end ? path_length - (path_end - path) : 0;
	if (path_length > 0 && path_end)
	{
		*path_end = FOLDER_NODE_PATH_TAG;
		path_end++;
	}

	return path_end;
}

static long get_filter_folder_count(block_field_extractor_base *block_extractor, s_field_filter const &block_filter)
{
	match_line_base(109);

	long folder_count = 0;

	if (block_filter.field->id == EDITOR_BLOCK_FILTER_ID)
	{
		c_editor_block_filter *folder_filter = (c_editor_block_filter *)block_filter.field->definition;

		match_assert(THIS_FILE, __LINE__Var + 5, folder_filter);

		folder_count = folder_filter->get_value_count();
	}
	else if (block_filter.field->definition == &g_scenario_editor_folder_block)
	{
		if (FALSE)
		{
			s_tag_block_offset_result result;
			bool found_block = tag_find_block_from_offset(block_extractor->get_tag_index(), block_extractor->get_tag_offset(), &result);

			match_assert(THIS_FILE, __LINE__Var + 14, found_block);
			match_assert(THIS_FILE, __LINE__Var + 15, block_extractor->get_tag_block()->matches_real_block(result.block));
		}

		editor_folders_update((long)block_extractor->get_tag_offset(), block_extractor->get_tag_block());
		folder_count = editor_folders_get_count((long)block_extractor->get_tag_offset());
	}
	else
	{
		switch (tag_field_get_base_type(block_filter.field))
		{
		case _tag_field_type_enum:
			{
				short const *value_count = (short const *)block_filter.field->definition;

				folder_count = *value_count;
			}
			break;
		case _tag_field_type_flags:
			{
				short const *flag_count = (short const *)block_filter.field->definition;

				folder_count = *flag_count;
			}
			break;
		case _tag_field_type_block_index:
			{
				tag_block_definition const *definition = (tag_block_definition const *)block_filter.field->definition;
				tag_block_interface *block = block_extractor->resolve_block_reference(definition);

				if (block)
				{
					folder_count = block->count();
				}
			}
			break;
		}
	}

	return folder_count;
}

static long get_filter_folder(block_field_extractor_base *block_extractor, s_field_filter const &block_filter, long folder_index)
{
	match_line_base(166);

	long filter_value = NONE;

	match_assert(THIS_FILE, __LINE__Var + 2, folder_index<get_filter_folder_count(block_extractor, block_filter));
	match_assert(THIS_FILE, __LINE__Var + 3, folder_index>=0);

	if (block_filter.field->id == EDITOR_BLOCK_FILTER_ID)
	{
		c_editor_block_filter *folder_filter = (c_editor_block_filter *)block_filter.field->definition;

		match_assert(THIS_FILE, __LINE__Var + 8, folder_filter);

		filter_value = folder_filter->get_value(folder_index);
	}
	else if (block_filter.field->definition == &g_scenario_editor_folder_block)
	{
		filter_value = editor_folders_get_folder((long)block_extractor->get_tag_offset(), folder_index);
	}
	else
	{
		filter_value = folder_index;
	}

	return filter_value;
}

new_hierarchy_item *c_block_filter_container_node::find_node(dword const *path, long path_length)
{
	new_hierarchy_item *node = NULL;

	if (path_length > 1 && path[0] == FOLDER_NODE_PATH_TAG)
	{
		long folder_index;
		long folder_count = m_folders.size();

		for (folder_index = 0; folder_index < folder_count && !node; folder_index++)
		{
			node = m_folders.element(folder_index).container->find_node(path + 1, path_length - 1);
		}
	}

	return node;
}

void c_block_filter_container_node::dispose_data(CTreelistviewView &view)
{
	reset_data();

	for (long folder_index = 0, folder_count = m_folders.size(); folder_index < folder_count; folder_index++)
	{
		m_folders.element(folder_index).container->dispose_data(view);
	}
}

/* Selects the node of one of the editor's folders. */
void c_block_filter_container_node::navigate_to_folder(long folder_index)
{
	for (long index = 0, folder_count = m_folders.size(); index < folder_count; index++)
	{
		s_folder *folder = m_folders.get_element(index);

		if (folder->field->id == EDITOR_FOLDER_TAG && folder->filter_value == folder_index)
		{
			HTREEITEM tree_item = folder->container->tree_item;

			folder->container->tree_item.GetTreeView()->PostMessage(TVM_SELECTITEM, TVGN_CARET, (LPARAM)tree_item);
			break;
		}
	}
}

HTREEITEM c_block_filter_container_node::get_last_tree_item()
{
	HTREEITEM last_tree_item = NULL;

	if (m_folders.size() > 0)
	{
		last_tree_item = m_folders.end()[-1].container->tree_item;
	}

	return last_tree_item;
}

c_block_filter_container_node::c_block_filter_container_node(hierarchy_item_container *container, block_field_extractor_base *extractor, block_node_information_factory *factory) :
	hierarchy_contained_item(container),
	m_factory(factory),
	m_extractor(extractor)
{
	m_extractor->get_folder_filters(&m_filters);
	m_first_folder_indices.resize_fill(m_filters.size(), NONE);
	m_folder_counts.resize_fill(m_filters.size(), 0);
}

c_block_filter_container_node::~c_block_filter_container_node()
{
	for (long folder_index = 0, folder_count = m_folders.size(); folder_index < folder_count; folder_index++)
	{
		delete m_folders.element(folder_index).container;
		m_folders.element(folder_index).container = NULL;
	}

	m_folders.resize(0);
}

/* Makes and removes folders until each filter has as many as it needs. */
void c_block_filter_container_node::update_folders()
{
	HTREEITEM insert_after = container->get_insert_after(this);
	long index_change = 0;
	long old_folder_count = m_folders.size();

	for (long filter_index = 0, filter_count = m_filters.size(); filter_index < filter_count; filter_index++)
	{
		s_field_filter const &filter = m_filters.element(filter_index);

		if (m_first_folder_indices.element(filter_index) != NONE)
		{
			m_first_folder_indices.element(filter_index) += index_change;
		}

		long first_folder_index = m_first_folder_indices.element(filter_index);
		long old_count = m_folder_counts.element(filter_index);
		long new_count = get_filter_folder_count(m_extractor, filter);

		if (first_folder_index != NONE)
		{
			for (long index = 0, common_count = MIN(old_count, new_count); index < common_count; index++)
			{
				set_folder_filter_value(m_folders.get_element(first_folder_index + index), get_filter_folder(m_extractor, filter, index));
				insert_after = m_folders.element(first_folder_index + index).container->tree_item;
			}
		}

		if (old_count < new_count)
		{
			for (long index = old_count; index < new_count; index++)
			{
				if (first_folder_index == NONE)
				{
					first_folder_index = m_folders.size();
				}

				insert_folder(insert_after, first_folder_index + index, filter, get_filter_folder(m_extractor, filter, index));
				insert_after = m_folders.element(first_folder_index + index).container->tree_item;
				index_change++;
			}
		}
		else
		{
			for (long index = old_count - 1; index >= new_count; index--)
			{
				set_folder_filter_value(m_folders.get_element(first_folder_index + index), NONE);
				delete m_folders.element(first_folder_index + index).container;
				m_folders.delete_element(first_folder_index + index);
				index_change--;
			}
		}

		if (!new_count)
		{
			first_folder_index = NONE;
		}

		m_first_folder_indices.element(filter_index) = first_folder_index;
		m_folder_counts.element(filter_index) = new_count;
	}

	container->add_child_count(m_folders.size() - old_folder_count);
}

void c_block_filter_container_node::insert_folder(HTREEITEM insert_after, long folder_index, s_field_filter const &filter, long filter_value)
{
	s_folder &folder = m_folders.insert_element(folder_index);

	folder.field = filter.field;
	folder.filter_value = NONE;
	folder.container = m_factory->create_and_populate_filter_hierarchy(container->tree_item, insert_after, this, container->node_info.get(), filter, filter_value);
	set_folder_filter_value(&folder, filter_value);
}

void c_block_filter_container_node::set_folder_filter_value(s_folder *folder, long filter_value)
{
	folder->filter_value = filter_value;
}

void c_block_filter_container_node::reset_data()
{
	update_folders();

	for (long folder_index = 0, folder_count = m_folders.size(); folder_index < folder_count; folder_index++)
	{
		m_folders.element(folder_index).container->set_filter_value(m_folders.element(folder_index).filter_value);
	}
}
