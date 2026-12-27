#ifndef __SINGLE_ELEMENT_BLOCK_BASE_H__
#define __SINGLE_ELEMENT_BLOCK_BASE_H__
#pragma once

/* ---------- headers */

#include "tag_block_interface.h"

/* ---------- types */

/* A block interface that shows one element as if it were a block of its own. */
class single_element_block_base : public tag_block_interface
{
public:
	single_element_block_base();
	virtual ~single_element_block_base();

	virtual bool is_physical_block() const
	{
		return false;
	}

	virtual long count() const;
	virtual bool full() const;
	virtual void *get_element(long index);
	virtual void delete_elements(bit_vector const &elements);
	virtual long insert_element(long index);
	virtual long duplicate_element(long index);
	virtual long add_element();
	virtual bool swap_elements(long index0, long index1);
	virtual bool reorder_elements(long const *old_index_to_new_index_map, long count);
	virtual void get_element_name(long index, char *buffer, long buffer_size);
	virtual void get_field_value_name(long index, tag_field const *field, long field_offset, char *buffer, long buffer_size);

	virtual bool matches_real_block(tag_block const *block) const
	{
		return false;
	}

	virtual long get_real_block_index(long index, tag_block const *block) const;
	virtual void get_block_element_references(dynamic_array_wrapper<long> *out_block_element_references);
	virtual void add_child_block_interface(tag_block_interface *child);
	virtual void set_sibling_block_interface(tag_block_interface *sibling);

	virtual void remove_child_block_interface(tag_block_interface *child);
	virtual tag_block_interface *get_child_block_interface()
	{
		return m_child_block_interface;
	}

	virtual tag_block_interface *get_sibling_block_interface()
	{
		return NULL;
	}

	virtual long get_element_index() const = 0;

private:
	virtual tag_block_interface *resolve_block_reference_on_failure(tag_block_definition const *definition);

protected:
	virtual void reset_default_blocks();
	virtual void *get_element_address_internal() = 0;
	virtual void get_element_name_internal(char *buffer, long buffer_size) = 0;
	virtual void get_field_value_name_internal(tag_field const *field, long field_offset, char *buffer, long buffer_size) = 0;

private:
	tag_block_interface *m_child_block_interface;
	tag_block_interface *m_default_block_interface;
};

#endif // __SINGLE_ELEMENT_BLOCK_BASE_H__
