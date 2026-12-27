#ifndef __TAG_BLOCK_INTERFACE_H__
#define __TAG_BLOCK_INTERFACE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "sapien/utility_wrappers.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define TAG_BLOCK_INTERFACE_H "e:\\h2v\\main\\source\\h2sapien\\tag_block_interface.h"

/* ---------- types */

class bit_vector;

/* What the views of the editor know about a block of the scenario. */
class tag_block_interface
{
public:
	virtual ~tag_block_interface()
	{
	}

	virtual tag_block_definition const *get_definition() const = 0;
	virtual tag_field const *get_fields() const = 0;
	virtual bool is_physical_block() const = 0;
	virtual long count() const = 0;
	virtual bool full() const = 0;
	virtual void *get_element(long index) = 0;
	virtual void delete_elements(bit_vector const &elements) = 0;
	virtual long insert_element(long index) = 0;
	virtual long duplicate_element(long index) = 0;
	virtual long add_element() = 0;
	virtual bool swap_elements(long first_index, long second_index) = 0;
	virtual bool reorder_elements(long const *old_index_to_new_index_map, long new_count) = 0;
	virtual void get_element_name(long index, wchar_t *name, long maximum_length) = 0;
	virtual void get_field_value_name(long index, tag_field const *field, long field_offset, wchar_t *name, long maximum_length) = 0;
	virtual bool matches_real_block(tag_block const *real_block) const = 0;
	virtual long get_real_block_index(long index, tag_block const *real_block) const = 0;

	virtual tag_block_interface *get_parent() const = 0;
	/* The value of the first field of an element that is an index into the block with the definition. */
	virtual long get_block_index(long index, tag_block_definition const *definition);
	virtual bool set_block_index(long index, tag_block_definition const *definition, long block_index);
	virtual tag_block_interface *resolve_block_reference(tag_block_definition const *definition);
	virtual tag_block_interface *resolve_element_reference(tag_block_definition const *definition);
	/* The index of the element of the block with the definition that this block belongs to, or NONE. */
	virtual long resolve_element_index(tag_block_definition const *referenced_block_definition);
	/* How many block indices in the tag refer to each of the elements. */
	virtual void get_block_element_references(dynamic_array_wrapper<long> *out_block_element_references) = 0;
	virtual tag_block_interface *get_root_block() const;
	virtual long get_tag_index() const;
	virtual void add_child_block_interface(tag_block_interface *child) = 0;
	virtual void set_sibling_block_interface(tag_block_interface *sibling) = 0;
	virtual void remove_child_block_interface(tag_block_interface *child) = 0;
	virtual tag_block_interface *get_child_block_interface() = 0;
	virtual tag_block_interface *get_sibling_block_interface() = 0;
	virtual bool can_edit() const;

	virtual void remove_block_references(tag_block *block, bit_vector const &elements);
	virtual bool reorder_block_references(tag_block *block, long const *old_index_to_new_index_map, long count);

private:
	/* Called when neither the children nor their siblings have the definition. */
	virtual tag_block_interface *resolve_block_reference_on_failure(tag_block_definition const *definition);
};

/* ---------- prototypes */

tag_block_interface *find_block_interface(long tag_index, tag_block_definition const *definition);

/* ---------- templates */

/* A tag_block_interface whose elements have a type. */
template<typename t_type>
class block_interface_wrapper
{
public:
	block_interface_wrapper(tag_block_interface *in_block_interface)
	{
		block_interface = in_block_interface;
		match_assert(TAG_BLOCK_INTERFACE_H, 84, block_interface);
		can_access_pointer_data = block_interface->get_definition()->current_field_set->element_size == sizeof(t_type);
	}

	block_interface_wrapper(long tag_index, tag_block const *in_block)
	{
		block_interface = find_block_interface(tag_index, in_block->definition);
		match_assert(TAG_BLOCK_INTERFACE_H, 91, block_interface);
		match_assert(TAG_BLOCK_INTERFACE_H, 92, block_interface->matches_real_block(in_block));
		can_access_pointer_data = in_block->definition->current_field_set->element_size == sizeof(t_type);
	}

	t_type &operator[](int index)
	{
		t_type *item = (t_type *)block_interface->get_element(index);

		match_assert(TAG_BLOCK_INTERFACE_H, 104, item);

		return *item;
	}

	t_type const *get_element(int index) const
	{
		t_type const *item = (t_type const *)block_interface->get_element(index);

		match_assert(TAG_BLOCK_INTERFACE_H, 120, item);

		return item;
	}

	t_type *get_element(int index)
	{
		t_type *item = (t_type *)block_interface->get_element(index);

		match_assert(TAG_BLOCK_INTERFACE_H, 128, item);

		return item;
	}

	bool full() const
	{
		return block_interface->full();
	}

	bool can_edit() const
	{
		return block_interface->can_edit();
	}

	tag_block_interface *resolve_block_reference(tag_block_definition const *definition)
	{
		return block_interface->resolve_block_reference(definition);
	}

	long append()
	{
		return block_interface->add_element();
	}

	long size() const
	{
		return block_interface->count();
	}

	t_type *begin()
	{
		match_assert(TAG_BLOCK_INTERFACE_H, 181, can_access_pointer_data);

		return block_interface->count() ? get_element(0) : NULL;
	}

	t_type *end()
	{
		match_assert(TAG_BLOCK_INTERFACE_H, 193, can_access_pointer_data);

		return begin() + size();
	}

private:
	bool can_access_pointer_data;
	tag_block_interface *block_interface;
};

/* A block of the scenario that is open in the editor. */
template<typename t_type>
class scenario_block_interface : public block_interface_wrapper<t_type>
{
public:
	scenario_block_interface(tag_block const &in_block) :
		block_interface_wrapper<t_type>(global_scenario_index, &in_block)
	{
	}
};

#endif // __TAG_BLOCK_INTERFACE_H__
