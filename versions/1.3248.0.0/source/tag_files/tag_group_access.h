#pragma once

#include "tag_files/tag_groups.h"

#define TAG_GROUP_ACCESS_H "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\tag_files\\tag_group_access.h"

struct s_tags_working_set
{
	byte *base_address;
	long size;
	byte *geom_cache_address;
	long geom_cache_size;
};

extern s_tags_working_set g_tags_working_set;

void tag_address_set_base(void *address, long size);
long tag_address_to_offset(void const *address);

inline void *tag_address_from_offset(long offset_from_base_address)
{
	byte *absolute_address = NULL;

	if (offset_from_base_address != NONE)
	{
		if (offset_from_base_address < 0)
		{
			absolute_address = g_tags_working_set.geom_cache_address + (offset_from_base_address & 0x7FFFFFFFUL);
			match_assert(TAG_GROUP_ACCESS_H, 250, absolute_address <= g_tags_working_set.geom_cache_address + g_tags_working_set.geom_cache_size);
		}
		else
		{
			absolute_address = g_tags_working_set.base_address + offset_from_base_address;
			match_assert(TAG_GROUP_ACCESS_H, 255, absolute_address <= g_tags_working_set.base_address + g_tags_working_set.size);
		}
	}

	return absolute_address;
}

inline void *tag_block_get_address(tag_block const *block)
{
	match_assert(TAG_GROUP_ACCESS_H, 266, block);
	return tag_address_from_offset(block->offset_from_base_address);
}

inline void *tag_data_get_address(tag_data const *data)
{
	match_assert(TAG_GROUP_ACCESS_H, 275, data);
	return tag_address_from_offset(data->offset_from_base_address);
}
