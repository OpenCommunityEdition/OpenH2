/* ---------- headers */

#include "stdafx.h"
#include "sapien/generic_node_information_factory.h"
#include "sapien/editor.h"
#include "sapien/field_information_extractor.h"
#include "sapien/generic_node_information.h"
#include "sapien/hierarchy_item_container.h"
#include "sapien/organizer_node.h"
#include "sapien/visual_node_information.h"
#include "math/real_math.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\generic_node_information_factory.cpp"

/* the bits of edit_flags */
enum
{
	_node_edit_needs_render_bit= 1
};

/* the bits of view_types */
enum e_node_view_type
{
	_node_view_type_organizer= 0,
	_node_view_type_try_and_get_organizer,
	_node_view_type_visual,

	/* five more than there are nodes for */
	NUMBER_OF_NODE_VIEW_TYPES= 8
};

inline ENUM_PREFIX_INCREMENT(e_node_view_type)

/* ---------- code */

bool generic_node_information_factory::can_create() const
{
	return !(edit_flags & FLAG(_node_edit_needs_render_bit)) || !editor_globals.no_render;
}

bool generic_node_information_factory::uses_parent_tree_item() const
{
	return !(view_types & FLAG(_node_view_type_visual));
}

generic_node_information_factory::generic_node_information_factory(node_factory_initialization_data const &initialization_data, node_information_constant_data const &constant_data) :
	node_information_factory_base(initialization_data.parent_factory),
	node_factory_initialization_data(initialization_data),
	node_information_constant_data(constant_data)
{
}

void generic_node_information_factory::create_hierarchy_node_views(hierarchy_item_container *associated_node, unsigned long view_types)
{
	match_line_base(67);

	for (e_node_view_type type = _node_view_type_organizer; type < NUMBER_OF_NODE_VIEW_TYPES; ++type)
	{
		if ((this->view_types & view_types) & FLAG(type))
		{
			hierarchy_item_base *new_item = NULL;

			switch (type)
			{
			case _node_view_type_try_and_get_organizer:
				new_item = new c_try_and_get_organizer_node(associated_node, m_child_factories);
				break;
			case _node_view_type_organizer:
				new_item = new organizer_node(associated_node, m_child_factories);
				break;
			case _node_view_type_visual:
				new_item = new visual_node_information(associated_node);
				break;
			default:
				continue;
			}

			match_assert(THIS_FILE, __LINE__Var + 24, new_item);

			associated_node->items.push_back(new_item);
		}
	}
}

void generic_node_information_factory::create_instance_and_populate_hierarchy(hierarchy_item_container *associated_node, node_information_facade *parent_node_info, unsigned long view_types)
{
	match_line_base(36);

	match_assert(THIS_FILE, __LINE__Var + 1, extractor_factory.get());
	match_assert(THIS_FILE, __LINE__Var + 2, associated_node);

	generic_node_information_facade *node_info = new generic_node_information_facade(
		node_information_instance_data()
			.set_extractor(extractor_factory->create(parent_node_info ? parent_node_info->get_field_extractor() : NULL))
			.set_user_interface(user_interface)
			.set_visual_info(visual_info),
		*this);

	match_assert(THIS_FILE, __LINE__Var + 11, node_info);
	match_assert(THIS_FILE, __LINE__Var + 12, !associated_node->node_info.get());

	populate_new_node_info(node_info);
	associated_node->node_info.reset(node_info);
	create_hierarchy_node_views(associated_node, view_types);
}

void generic_node_information_factory::populate_new_node_info(generic_node_information_facade *node_info)
{
}
