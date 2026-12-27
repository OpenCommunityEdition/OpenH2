/* ---------- headers */

#include "stdafx.h"
#include "sapien/block_node_information_factory.h"
#include "sapien/assert_cast.h"
#include "sapien/block_element_field_extractor.h"
#include "sapien/block_field_extractor.h"
#include "sapien/block_filter_container_node.h"
#include "sapien/block_hierarchy_filter_container.h"
#include "sapien/block_hierarchy_item_container.h"
#include "sapien/block_list_view_node.h"
#include "sapien/block_tree_view_node.h"
#include "sapien/generic_node_information.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\block_node_information_factory.cpp"

/* the bits of view_types that show a block; the lower ones are those of the generic nodes */
enum
{
	_block_node_view_type_list= 3,
	_block_node_view_type_tree,
	_block_node_view_type_folders,

	/* the block is a folder itself, or is to be made as one */
	_block_node_view_type_in_folder,
	_block_node_view_type_always_filtered,

	BLOCK_NODE_VIEW_TYPES_MASK= FLAG(_block_node_view_type_list) | FLAG(_block_node_view_type_tree) | FLAG(_block_node_view_type_folders) | FLAG(_block_node_view_type_in_folder) | FLAG(_block_node_view_type_always_filtered)
};

/* ---------- code */

block_node_information_factory::block_node_information_factory(block_field_extractor_base_factory *block_extractor_factory, node_information_constant_data const &block_constant_data, node_factory_initialization_data const &initialization_data, node_information_constant_data const &constant_data) :
	generic_node_information_factory(initialization_data, constant_data),
	block_extractor_factory(block_extractor_factory),
	block_element_extractor_factory(assert_cast<block_element_field_extractor_factory *>(extractor_factory.get())),
	block_constant_data(block_constant_data),
	has_block_constant_data(true)
{
	assert_cast<block_element_field_extractor_factory *>(extractor_factory.get());
}

block_node_information_factory::block_node_information_factory(block_field_extractor_base_factory *block_extractor_factory, node_factory_initialization_data const &initialization_data, node_information_constant_data const &constant_data) :
	generic_node_information_factory(initialization_data, constant_data),
	block_extractor_factory(block_extractor_factory),
	block_element_extractor_factory(assert_cast<block_element_field_extractor_factory *>(extractor_factory.get())),
	has_block_constant_data(false)
{
	assert_cast<block_element_field_extractor_factory *>(extractor_factory.get());
}

block_hierarchy_item_container *block_node_information_factory::create_and_populate_block_hierarchy(WTL::CTreeItem const &parent_item, HTREEITEM insert_after, block_tree_view_node *parent_node, node_information_facade *node_info, long block_index)
{
	match_line_base(71);

	match_assert(THIS_FILE, __LINE__Var + 1, block_element_extractor_factory);

	block_element_extractor_factory->set_next_created_index(block_index);

	return new block_hierarchy_item_container(parent_item, insert_after, parent_node, node_info, this, ~BLOCK_NODE_VIEW_TYPES_MASK);
}

c_block_hierarchy_filter_container *block_node_information_factory::create_and_populate_filter_hierarchy(WTL::CTreeItem const &parent_item, HTREEITEM insert_after, hierarchy_item_base *parent_node, node_information_facade *node_info, s_field_filter const &field_filter, long filter_value)
{
	filtered_extractor_factory.set_next_filter(field_filter, filter_value);

	unsigned long view_types = (this->view_types & ~FLAG(_block_node_view_type_folders)) | FLAG(_block_node_view_type_in_folder);

	if (field_filter.field->id == 'ugly')
	{
		view_types |= FLAG(_block_node_view_type_folders);
	}

	return new c_block_hierarchy_filter_container(parent_item, insert_after, parent_node, node_info, this, view_types);
}

void block_node_information_factory::create_instance_and_populate_hierarchy(hierarchy_item_container *associated_node, node_information_facade *parent_facade, unsigned long view_types)
{
	match_line_base(114);

	unsigned long block_view_types = this->view_types & view_types;

	if (block_view_types & BLOCK_NODE_VIEW_TYPES_MASK)
	{
		match_assert(THIS_FILE, __LINE__Var + 4, block_extractor_factory);
		match_assert(THIS_FILE, __LINE__Var + 5, parent_facade);

		bool filtered = ((view_types & FLAG(_block_node_view_type_in_folder)) && !(block_view_types & FLAG(_block_node_view_type_folders))) ||
			(block_view_types & FLAG(_block_node_view_type_always_filtered));

		SET_FLAG(view_types, _block_node_view_type_in_folder, false);
		SET_FLAG(view_types, _block_node_view_type_always_filtered, false);

		block_field_extractor_base *extractor = filtered ?
			static_cast<block_field_extractor_base *>(filtered_extractor_factory.create(parent_facade->get_field_extractor())) :
			block_extractor_factory->create(parent_facade->get_field_extractor());

		generic_node_information_facade *node_info = new generic_node_information_facade(
			node_information_instance_data()
				.set_extractor(extractor)
				.set_user_interface(user_interface)
				.set_visual_info(visual_info),
			has_block_constant_data ? block_constant_data : static_cast<node_information_constant_data const &>(*this));

		match_assert(THIS_FILE, __LINE__Var + 25, node_info);
		match_assert(THIS_FILE, __LINE__Var + 26, !associated_node->node_info.get());

		populate_new_node_info(node_info);
		associated_node->node_info.reset(node_info);

		if (block_view_types & FLAG(_block_node_view_type_list))
		{
			associated_node->items.push_back(new block_list_view_node(associated_node, extractor));
			SET_FLAG(view_types, _block_node_view_type_list, false);
			SET_FLAG(view_types, 0, false);
		}

		if (block_view_types & FLAG(_block_node_view_type_folders))
		{
			associated_node->items.push_back(new c_block_filter_container_node(associated_node, extractor, this));
			SET_FLAG(view_types, _block_node_view_type_in_folder, false);
			SET_FLAG(view_types, _block_node_view_type_folders, false);
			SET_FLAG(view_types, 0, false);
		}

		if (block_view_types & FLAG(_block_node_view_type_tree))
		{
			associated_node->items.push_back(new block_tree_view_node(associated_node, extractor, this));
			SET_FLAG(view_types, _block_node_view_type_tree, false);
			SET_FLAG(view_types, 0, false);
		}

		generic_node_information_factory::create_hierarchy_node_views(associated_node, view_types);
	}
	else
	{
		generic_node_information_factory::create_instance_and_populate_hierarchy(associated_node, parent_facade, view_types);
	}
}
