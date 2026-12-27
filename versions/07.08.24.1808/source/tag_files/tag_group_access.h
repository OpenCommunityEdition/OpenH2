#ifndef __TAG_GROUP_ACCESS_H__
#define __TAG_GROUP_ACCESS_H__
#pragma once

/* ---------- prototypes */

void tag_address_set_base(void *address, long size);
long tag_address_to_offset(void const *address);

/* ---------- globals */

extern unsigned int g_tag_base_address;

/* ---------- inlines */

/* The address of a tag block or of tag data is an offset from a base address, NONE for no address. tag_block_get_address and
   tag_data_get_address are named by assertions, the other names are ours. */
inline void *tag_address_from_offset(long offset_from_base_address)
{
	unsigned int address = 0;

	if (offset_from_base_address != NONE)
	{
		address = g_tag_base_address + offset_from_base_address;
	}

	return pointer_from_address(address);
}

inline void *tag_block_get_address(tag_block const *block)
{
	match_header_line_base(231);
	void *address;

	match_assert("e:\\h2v\\main\\source\\tag_files\\tag_group_access.h", __LINE__Var + 1, block);
	address = tag_address_from_offset(block->offset_from_base_address);

	return address;
}

inline void *tag_data_get_address(tag_data const *data)
{
	match_header_line_base(240);
	match_assert("e:\\h2v\\main\\source\\tag_files\\tag_group_access.h", __LINE__Var + 1, data);

	return tag_address_from_offset(data->offset_from_base_address);
}

#endif // __TAG_GROUP_ACCESS_H__
