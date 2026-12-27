#ifndef __ROOT_TAG_BLOCK_INTERFACE_H__
#define __ROOT_TAG_BLOCK_INTERFACE_H__
#pragma once

/* ---------- headers */

#include "sapien/single_element_block_base.h"

/* ---------- types */

/* The one element of a tag's root block. */
class root_tag_block_interface : public single_element_block_base
{
public:
	root_tag_block_interface(unsigned long group_tag);

	void reset_tag_index(long in_tag_index);

	virtual tag_block_definition const *get_definition() const;
	virtual tag_field const *get_fields() const;
	virtual tag_block_interface *get_parent() const;

	virtual tag_block_interface *get_root_block() const
	{
		return const_cast<root_tag_block_interface *>(this);
	}

	virtual long get_tag_index() const
	{
		return tag_index;
	}

	virtual void remove_block_references(tag_block *block, bit_vector const &elements);
	virtual bool reorder_block_references(tag_block *block, long const *old_index_to_new_index_map, long count);
	virtual long get_element_index() const
	{
		return 0;
	}

protected:
	virtual void *get_element_address_internal();
	virtual void get_element_name_internal(wchar_t *buffer, long buffer_size);
	virtual void get_field_value_name_internal(tag_field const *field, long field_offset, wchar_t *buffer, long buffer_size);

private:
	unsigned long m_group_tag;
	long tag_index;
};

/* ---------- prototypes */

tag_block_interface *find_block_interface(long tag_index, tag_block_definition const *definition);

#endif // __ROOT_TAG_BLOCK_INTERFACE_H__
