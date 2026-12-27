/* ---------- headers */

#include "stdafx.h"
#include "sapien/root_tag_block_interface.h"
#include "sapien/editor_scenario_palette.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* ---------- globals */

static std::map<long, tag_block_interface *> root_block_interfaces;

/* ---------- code */

root_tag_block_interface::root_tag_block_interface() :
	tag_index(NONE)
{
}

void root_tag_block_interface::reset_tag_index(long in_tag_index)
{
	root_block_interfaces.erase(tag_index);
	match_assert("root_tag_block_interface.cpp", 40, in_tag_index!=NONE);
	tag_index = in_tag_index;
	root_block_interfaces[tag_index] = this;
	reset_default_blocks();
}

tag_block_definition const *root_tag_block_interface::get_definition() const
{
	match_assert("root_tag_block_interface.cpp", 50, tag_index!=NONE);

	return tag_get_root_block(tag_index)->definition;
}

tag_field const *root_tag_block_interface::get_fields() const
{
	return get_definition()->current_field_set->field_ptr;
}

void *root_tag_block_interface::get_element_address_internal()
{
	match_assert("root_tag_block_interface.cpp", 64, tag_index!=NONE);

	return tag_get_root_block(tag_index)->address;
}

tag_block_interface *root_tag_block_interface::get_parent() const
{
	return NULL;
}

void root_tag_block_interface::remove_block_references(tag_block *block, bit_vector const &elements)
{
	editor_delete_block_elements(tag_index, block, elements);
}

void root_tag_block_interface::get_element_name_internal(char *buffer, long buffer_size) const
{
	match_vwarn("root_tag_block_interface.cpp", 93, false, NULL);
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
