/* ---------- headers */

#include "stdafx.h"
#include "sapien/generic_tag_block_interface.h"

#include "sapien/bit_vector.h"
#include "sapien/editor_scenario_palette.h"
#include "tag_files/tag_group_editing.h"
#include "tag_files/tag_groups.h"
#include "tool/tag_block_format_element.h"
#include "toolbox/tag_helpers.h"

#include "architect/h2alang/h2alang.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\generic_tag_block_interface.cpp"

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
	match_line_base(15);

	match_assert(THIS_FILE, __LINE__Var + 8, in_parent_block_interface);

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
	match_line_base(29);

	match_assert(THIS_FILE, __LINE__Var + 8, in_parent_block_interface);
}

generic_tag_block_interface::~generic_tag_block_interface()
{
	if (added_to_parent && get_parent())
	{
		get_parent()->remove_child_block_interface(this);
	}
}

void generic_tag_block_interface::find_name_field()
{
	if (!name_field)
	{
		void *base_address = (void *)1;
		c_tag_field_scanner name_field_scanner(get_definition()->current_field_set->field_ptr, base_address);

		name_field_scanner.add_all_scan_types();

		while (!name_field && name_field_scanner.next())
		{
			if (name_field_scanner.name() && wcschr(c_string_resource(name_field_scanner.name()).c_str(), L'^'))
			{
				name_field = name_field_scanner.field();
				name_field_offset = pointer_difference(base_address, name_field_scanner.address());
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
	match_line_base(61);

	match_assert(THIS_FILE, __LINE__Var + 1, wrapped_block);

	return wrapped_block->definition;
}

tag_field const *generic_tag_block_interface::get_fields() const
{
	return get_definition()->current_field_set->field_ptr;
}

bool generic_tag_block_interface::is_physical_block() const
{
	match_line_base(75);

	match_assert(THIS_FILE, __LINE__Var + 1, wrapped_block);

	return true;
}

long generic_tag_block_interface::count() const
{
	match_line_base(82);

	match_assert(THIS_FILE, __LINE__Var + 1, wrapped_block);

	return wrapped_block->count;
}

bool generic_tag_block_interface::full() const
{
	match_line_base(90);

	match_assert(THIS_FILE, __LINE__Var + 1, wrapped_block);

	return wrapped_block->count == wrapped_block->definition->maximum_element_count;
}

void generic_tag_block_interface::set_element_name(long index, void (*set_name)(tag_block *block, void *element))
{
	set_name(wrapped_block, get_element(index));
}

void *generic_tag_block_interface::get_element(long index)
{
	match_line_base(107);

	match_assert(THIS_FILE, __LINE__Var + 1, wrapped_block);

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
	match_line_base(139);

	match_assert(THIS_FILE, __LINE__Var + 1, wrapped_block);

	return can_edit() ? tag_block_insert_element(wrapped_block, index) : NONE;
}

long generic_tag_block_interface::duplicate_element(long index)
{
	match_line_base(147);

	match_assert(THIS_FILE, __LINE__Var + 1, wrapped_block);

	return can_edit() ? tag_block_duplicate_element(wrapped_block, index) : NONE;
}

long generic_tag_block_interface::add_element()
{
	match_line_base(155);

	match_assert(THIS_FILE, __LINE__Var + 1, wrapped_block);

	return can_edit() ? tag_block_add_element(wrapped_block) : NONE;
}

bool generic_tag_block_interface::swap_elements(long first_index, long second_index)
{
	match_line_base(164);

	match_assert(THIS_FILE, __LINE__Var + 1, wrapped_block);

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
	match_line_base(172);

	match_assert(THIS_FILE, __LINE__Var + 1, parent_block_interface);

	get_root_block()->remove_block_references(block, elements);
}

void generic_tag_block_interface::get_element_name(long index, wchar_t *name, long maximum_length)
{
	bool name_formatted = false;

	if (name_field && tag_field_get_base_type(name_field) == _tag_field_type_block_index)
	{
		tag_block_interface *block_interface = resolve_block_reference((tag_block_definition const *)name_field->definition);

		if (block_interface)
		{
			void *element = offset_pointer(get_element(index), name_field_offset);
			long block_index = tag_field_get_block_index(name_field, element);

			if (IN_RANGE(block_index, 0, block_interface->count() - 1))
			{
				block_interface->get_element_name(block_index, name, maximum_length);
			}
			else if (block_index == NONE)
			{
				csstrnzcpy(name, c_string_resource(21).c_str(), maximum_length);
			}
			else
			{
				csstrnzcpy(name, c_string_resource(582).c_str(), maximum_length);
			}

			name_formatted = true;
		}
	}

	if (!name_formatted)
	{
		format_block_element_name(get_tag_index(), wrapped_block, index, name, maximum_length);
	}
}

void generic_tag_block_interface::get_field_value_name(long index, tag_field const *field, long field_offset, wchar_t *name, long maximum_length)
{
	void *element = get_element(index);
	bool name_formatted = false;

	if (tag_field_get_base_type(field) == _tag_field_type_block_index)
	{
		tag_block_interface *block_interface = resolve_block_reference((tag_block_definition const *)field->definition);

		if (block_interface)
		{
			void *address = offset_pointer(element, field_offset);
			long block_index = tag_field_get_block_index(field, address);

			if (IN_RANGE(block_index, 0, block_interface->count() - 1))
			{
				block_interface->get_element_name(block_index, name, maximum_length);
			}
			else if (block_index == NONE)
			{
				csstrnzcpy(name, c_string_resource(21).c_str(), maximum_length);
			}
			else
			{
				csstrnzcpy(name, c_string_resource(582).c_str(), maximum_length);
			}

			name_formatted = true;
		}
	}

	if (!name_formatted)
	{
		format_field_name_with_block_reference(get_tag_index(), field, offset_pointer(element, field_offset), element, wrapped_block, name, maximum_length, false, L',');
	}
}

bool generic_tag_block_interface::matches_real_block(tag_block const *real_block) const
{
	return !IsBadReadPtr(wrapped_block, sizeof(tag_block)) &&
		(real_block == wrapped_block ||
		(wrapped_block && real_block && !csmemcmp(wrapped_block, real_block, sizeof(tag_block))));
}

long generic_tag_block_interface::get_real_block_index(long index, tag_block const *real_block) const
{
	match_line_base(302);

	match_assert(THIS_FILE, __LINE__Var + 1, wrapped_block);
	match_warn(THIS_FILE, __LINE__Var + 3, matches_real_block(real_block));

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
	match_line_base(346);

	match_vwarn(THIS_FILE, __LINE__Var + 1, false, NULL);
}

void generic_tag_block_interface::set_sibling_block_interface(tag_block_interface *sibling)
{
	sibling_block_interface = sibling;
}

void generic_tag_block_interface::remove_child_block_interface(tag_block_interface *child)
{
	match_line_base(362);

	match_vwarn(THIS_FILE, __LINE__Var + 1, false, NULL);
}

tag_block_interface *generic_tag_block_interface::get_child_block_interface()
{
	return NULL;
}

tag_block_interface *generic_tag_block_interface::get_sibling_block_interface()
{
	return sibling_block_interface;
}
