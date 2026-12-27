#ifndef __SINGLE_ELEMENT_BLOCK_INTERFACE_H__
#define __SINGLE_ELEMENT_BLOCK_INTERFACE_H__
#pragma once

/* ---------- headers */

#include "sapien/single_element_block_base.h"

/* ---------- types */

/* One element of another block, shown as if it were a block of its own. */
class single_element_block_interface : public single_element_block_base
{
public:
	single_element_block_interface(tag_block_interface *in_parent_block_interface);

	void reset_index(long index);

	virtual tag_block_definition const *get_definition() const;
	virtual tag_field const *get_fields() const;
	virtual tag_block_interface *get_parent() const;
	virtual long get_element_index() const;

protected:
	virtual void *get_element_address_internal();
	virtual void get_element_name_internal(wchar_t *buffer, long buffer_size);
	virtual void get_field_value_name_internal(tag_field const *field, long field_offset, wchar_t *buffer, long buffer_size);

private:
	tag_block_interface *parent_block_interface;
	long element_index;
};

#endif // __SINGLE_ELEMENT_BLOCK_INTERFACE_H__
