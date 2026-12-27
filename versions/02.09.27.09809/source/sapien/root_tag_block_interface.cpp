/* ---------- headers */

#include "stdafx.h"
#include "sapien/root_tag_block_interface.h"
#include "sapien/editor_scenario_palette.h"
#include "math/real_math.h"
#include "tag_files/tag_group_editing.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE ".\\root_tag_block_interface.cpp"

/* ---------- globals */

static std::map<long, tag_block_interface *> root_block_interfaces;

/* ---------- code */

root_tag_block_interface::root_tag_block_interface(unsigned long group_tag) :
	m_group_tag(group_tag),
	tag_index(NONE)
{
}

void root_tag_block_interface::reset_tag_index(long in_tag_index)
{
	if (tag_index != NONE)
	{
		root_block_interfaces.erase(tag_index);
	}

	tag_index = in_tag_index;

	if (tag_index != NONE)
	{
		match_assert(THIS_FILE, 48, tag_get_group_tag(in_tag_index)==m_group_tag);
		root_block_interfaces[tag_index] = this;
	}

	reset_default_blocks();
}

tag_block_definition const *root_tag_block_interface::get_definition() const
{
	match_assert(THIS_FILE, 57, m_group_tag!=NONE);
	match_assert(THIS_FILE, 58, tag_group_get(m_group_tag));

	return tag_group_get(m_group_tag)->header_block_definition;
}

tag_field const *root_tag_block_interface::get_fields() const
{
	return get_definition()->current_field_set->field_ptr;
}

void *root_tag_block_interface::get_element_address_internal()
{
	return tag_index != NONE ? tag_block_get_element(tag_get_root_block(tag_index), 0) : NULL;
}

tag_block_interface *root_tag_block_interface::get_parent() const
{
	return NULL;
}

void root_tag_block_interface::remove_block_references(tag_block *block, bit_vector const &elements)
{
	editor_delete_block_elements(tag_index, block, elements);
}

bool root_tag_block_interface::reorder_block_references(tag_block *block, long const *old_index_to_new_index_map, long count)
{
	bool success = tag_block_reorder_elements(block, old_index_to_new_index_map, count);

	if (success)
	{
		editor_reorder_block_elements(tag_index, block, old_index_to_new_index_map, count);
	}

	return success;
}

void root_tag_block_interface::get_element_name_internal(char *buffer, long buffer_size)
{
	match_vwarn(THIS_FILE, 122, false, NULL);
}

void root_tag_block_interface::get_field_value_name_internal(tag_field const *field, long field_offset, char *buffer, long buffer_size)
{
	match_vwarn(THIS_FILE, 133, false, NULL);
}

tag_block_interface *find_block_interface(long tag_index, tag_block_definition const *definition)
{
	tag_block_interface *result = NULL;
	std::map<long, tag_block_interface *>::const_iterator iterator = root_block_interfaces.find(tag_index);

	if (iterator != root_block_interfaces.end() && iterator->second)
	{
		result = iterator->second->resolve_block_reference(definition);
	}

	return result;
}
