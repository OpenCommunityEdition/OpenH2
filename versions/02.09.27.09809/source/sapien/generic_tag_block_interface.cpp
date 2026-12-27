/* ---------- headers */

#include "stdafx.h"
#include "sapien/generic_tag_block_interface.h"

#include "sapien/bit_vector.h"
#include "sapien/editor_scenario_palette.h"
#include "tag_files/tag_group_editing.h"
#include "tag_files/tag_groups.h"
#include "tool/tag_block_format_element.h"
#include "toolbox/tag_helpers.h"

/* ---------- constants */

#define THIS_FILE ".\\generic_tag_block_interface.cpp"

/* ---------- prototypes/TAG_GROUPS.CPP */

long tag_block_duplicate_element(tag_block *block, long index);

/* ---------- code */

generic_tag_block_interface::generic_tag_block_interface(tag_block_interface *in_parent_block_interface) :
	parent_block_interface(in_parent_block_interface),
	sibling_block_interface(NULL),
	wrapped_block(NULL),
	added_to_parent(true),
	name_field(NULL),
	name_field_offset(0)
{
	match_assert(THIS_FILE, 20, in_parent_block_interface);

	in_parent_block_interface->add_child_block_interface(this);
}

generic_tag_block_interface::generic_tag_block_interface(tag_block_interface *in_parent_block_interface, dont_add_generic_block_to_parent) :
	parent_block_interface(in_parent_block_interface),
	sibling_block_interface(NULL),
	wrapped_block(NULL),
	added_to_parent(false),
	name_field(NULL),
	name_field_offset(0)
{
	match_assert(THIS_FILE, 34, in_parent_block_interface);
}

generic_tag_block_interface::~generic_tag_block_interface()
{
	if (added_to_parent && parent_block_interface)
	{
		parent_block_interface->remove_child_block_interface(this);
	}
}

void generic_tag_block_interface::find_name_field()
{
	if (!name_field)
	{
		c_tag_field_scanner name_field_scanner(get_definition()->current_field_set->field_ptr, pointer_from_address(1));

		name_field_scanner.add_all_scan_types();

		while (!name_field && name_field_scanner.next())
		{
			if (name_field_scanner.name() && strchr(name_field_scanner.name(), '^'))
			{
				name_field = name_field_scanner.field();
				name_field_offset = address_from_pointer(name_field_scanner.address()) - 1;
			}
		}
	}
}

void generic_tag_block_interface::reset_block(tag_block *block)
{
	wrapped_block = block;
	find_name_field();
}

tag_block_definition const *generic_tag_block_interface::get_definition() const
{
	match_assert(THIS_FILE, 59, wrapped_block);

	return wrapped_block->definition;
}

tag_field const *generic_tag_block_interface::get_fields() const
{
	return get_definition()->current_field_set->field_ptr;
}

bool generic_tag_block_interface::is_physical_block() const
{
	match_assert(THIS_FILE, 73, wrapped_block);

	return true;
}

long generic_tag_block_interface::count() const
{
	match_assert(THIS_FILE, 80, wrapped_block);

	return wrapped_block->count;
}

bool generic_tag_block_interface::full() const
{
	match_assert(THIS_FILE, 88, wrapped_block);

	return wrapped_block->count == wrapped_block->definition->maximum_element_count;
}

void generic_tag_block_interface::set_element_name(long index, void (*set_name)(tag_block *block, void *element))
{
	set_name(wrapped_block, get_element(index));
}

void *generic_tag_block_interface::get_element(long index)
{
	match_assert(THIS_FILE, 105, wrapped_block);

	return tag_block_get_element(wrapped_block, index);
}

void generic_tag_block_interface::delete_elements(bit_vector const &elements)
{
	if (can_edit())
	{
		get_root_block()->remove_block_references(wrapped_block, elements);
	}
}

long generic_tag_block_interface::insert_element(long index)
{
	match_assert(THIS_FILE, 137, wrapped_block);

	return can_edit() ? tag_block_insert_element(wrapped_block, index) : NONE;
}

long generic_tag_block_interface::duplicate_element(long index)
{
	match_assert(THIS_FILE, 145, wrapped_block);

	return can_edit() ? tag_block_duplicate_element(wrapped_block, index) : NONE;
}

long generic_tag_block_interface::add_element()
{
	match_assert(THIS_FILE, 153, wrapped_block);

	return can_edit() ? tag_block_add_element(wrapped_block) : NONE;
}

bool generic_tag_block_interface::swap_elements(long first_index, long second_index)
{
	match_assert(THIS_FILE, 162, wrapped_block);

	return can_edit() && tag_block_swap_elements(wrapped_block, first_index, second_index);
}

bool generic_tag_block_interface::reorder_elements(long const *old_index_to_new_index_map, long new_count)
{
	bool success = false;

	if (can_edit())
	{
		success = get_root_block()->reorder_block_references(wrapped_block, old_index_to_new_index_map, new_count);
	}

	return success;
}

void generic_tag_block_interface::remove_block_references(tag_block *block, bit_vector const &elements)
{
	match_assert(THIS_FILE, 170, parent_block_interface);

	get_root_block()->remove_block_references(block, elements);
}

void generic_tag_block_interface::get_element_name(long index, char *name, long maximum_length)
{
	if (name_field && tag_field_get_base_type(name_field) == _tag_field_type_block_index)
	{
		tag_block_interface *block_interface = resolve_block_reference((tag_block_definition const *)name_field->definition);

		if (block_interface)
		{
			long offset = name_field_offset;
			long block_index = tag_field_get_block_index(name_field, offset_pointer(get_element(index), offset));

			if (IN_RANGE(block_index, 0, block_interface->count() - 1))
			{
				block_interface->get_element_name(block_index, name, maximum_length);
			}
			else if (block_index == NONE)
			{
				csstrnzcpy(name, "NONE", maximum_length);
			}
			else
			{
				csstrnzcpy(name, "BAD", maximum_length);
			}

			return;
		}
	}

	format_block_element_name(get_tag_index(), wrapped_block, index, name, maximum_length);
}

void generic_tag_block_interface::get_field_value_name(long index, tag_field const *field, long field_offset, char *name, long maximum_length)
{
	void *element = get_element(index);

	if (tag_field_get_base_type(field) == _tag_field_type_block_index)
	{
		tag_block_interface *block_interface = resolve_block_reference((tag_block_definition const *)field->definition);

		if (block_interface)
		{
			long block_index = tag_field_get_block_index(field, offset_pointer(element, field_offset));

			if (IN_RANGE(block_index, 0, block_interface->count() - 1))
			{
				block_interface->get_element_name(block_index, name, maximum_length);
			}
			else if (block_index == NONE)
			{
				csstrnzcpy(name, "NONE", maximum_length);
			}
			else
			{
				csstrnzcpy(name, "BAD", maximum_length);
			}

			return;
		}
	}

	format_field_name_with_block_reference(get_tag_index(), field, offset_pointer(element, field_offset), element, wrapped_block, name, maximum_length, false, ',');
}

bool generic_tag_block_interface::matches_real_block(tag_block const *real_block) const
{
	return !IsBadReadPtr(wrapped_block, sizeof(tag_block)) &&
		(real_block == wrapped_block ||
		(wrapped_block && real_block && !csmemcmp(wrapped_block, real_block, sizeof(tag_block))));
}

long generic_tag_block_interface::get_real_block_index(long index, tag_block const *real_block) const
{
	match_assert(THIS_FILE, 300, wrapped_block);
	match_warn(THIS_FILE, 302, matches_real_block(real_block));

	return matches_real_block(real_block) ? index : NONE;
}

tag_block_interface *generic_tag_block_interface::get_parent() const
{
	return parent_block_interface;
}

tag_block_interface *generic_tag_block_interface::resolve_block_reference(tag_block_definition const *definition)
{
	tag_block_interface *block = NULL;

	if (parent_block_interface)
	{
		block = parent_block_interface->resolve_block_reference(definition);
	}

	return block;
}

tag_block_interface *generic_tag_block_interface::resolve_element_reference(tag_block_definition const *definition)
{
	tag_block_interface *block = NULL;

	if (parent_block_interface)
	{
		block = parent_block_interface->resolve_element_reference(definition);
	}

	return block;
}

void generic_tag_block_interface::get_block_element_references(dynamic_array_wrapper<long> *out_block_element_references)
{
	editor_get_block_element_references(get_tag_index(), wrapped_block, out_block_element_references);
}

void generic_tag_block_interface::add_child_block_interface(tag_block_interface *child)
{
	match_vwarn(THIS_FILE, 344, false, NULL);
}

void generic_tag_block_interface::set_sibling_block_interface(tag_block_interface *sibling)
{
	sibling_block_interface = sibling;
}

void generic_tag_block_interface::remove_child_block_interface(tag_block_interface *child)
{
	match_vwarn(THIS_FILE, 360, false, NULL);
}

tag_block_interface *generic_tag_block_interface::get_child_block_interface()
{
	return NULL;
}

tag_block_interface *generic_tag_block_interface::get_sibling_block_interface()
{
	return sibling_block_interface;
}
