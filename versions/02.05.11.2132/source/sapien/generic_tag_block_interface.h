#ifndef __GENERIC_TAG_BLOCK_INTERFACE_H__
#define __GENERIC_TAG_BLOCK_INTERFACE_H__
#pragma once

/* ---------- headers */

#include "sapien/tag_block_interface.h"

/* ---------- constants */

enum dont_add_generic_block_to_parent
{
	_dont_add_generic_block_to_parent
};

/* ---------- types */

/* A block inside an element of another block. */
class generic_tag_block_interface : public tag_block_interface
{
public:
	generic_tag_block_interface(tag_block_interface *in_parent_block_interface);
	generic_tag_block_interface(tag_block_interface *in_parent_block_interface, dont_add_generic_block_to_parent);

	virtual tag_block_definition const *get_definition() const;
	virtual tag_field const *get_fields() const;
	virtual bool is_physical_block() const;
	virtual long count() const;
	virtual bool full() const;
	virtual void *get_element(long index);
	virtual void delete_elements(bit_vector const &elements);
	virtual long insert_element(long index);
	virtual long duplicate_element(long index);
	virtual long add_element();
	virtual bool swap_elements(long first_index, long second_index);
	virtual bool resize(long new_count);
	virtual void remove_block_references(tag_block *block, bit_vector const &elements);
	virtual void get_element_name(long index, char *name, long maximum_length) const;
	virtual bool matches_real_block(tag_block const *real_block) const;
	virtual long get_real_block_index(long index, tag_block const *real_block) const;

	virtual tag_block_interface *get_parent() const;
	virtual tag_block_interface *resolve_block_reference(tag_block_definition const *definition);
	virtual tag_block_interface *resolve_element_reference(tag_block_definition const *definition);
	virtual void add_child_block_interface(tag_block_interface *child);
	virtual void set_sibling_block_interface(tag_block_interface *sibling);
	virtual tag_block_interface *get_child_block_interface();
	virtual tag_block_interface *get_sibling_block_interface();

	virtual void reset_block(tag_block *block);
	virtual void set_element_name(long index, void (*set_name)(tag_block *block, void *element));

private:
	tag_block_interface *parent_block_interface;
	tag_block_interface *sibling_block_interface;
	tag_block *wrapped_block;
};

#endif // __GENERIC_TAG_BLOCK_INTERFACE_H__
