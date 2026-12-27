#ifndef __CACHE_FILE_BUILDER_H__
#define __CACHE_FILE_BUILDER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

#ifdef TAG_BUILD
enum
{
	_cache_file_builder_stream_attribute_memory_bit = 0,

	/* only the elements of the block itself, not the blocks and data in them */
	_cache_file_builder_stream_without_children_bit,
	_cache_file_builder_stream_for_non_fixed_address_bit
};
#endif

/* ---------- forward declarations */

struct tag_block;

/* ---------- prototypes */

#ifdef TAG_BUILD
void build_cache_file_for_scenario(char **arguments);
byte *cache_file_builder_stream_tag_block(long tag_index, tag_block *block, unsigned long flags, byte *stream, byte *stream_base_address, unsigned long *in_out_virtual_base_address);
#endif

#endif // __CACHE_FILE_BUILDER_H__
