#ifndef __GEOMETRY_BLOCK_H__
#define __GEOMETRY_BLOCK_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/static_arrays.h"

/* ---------- constants */

enum e_geometry_block_resource_type
{
	_geometry_block_resource_tag_block = 0,
	_geometry_block_resource_tag_data,
	_geometry_block_resource_vertex_buffer,
	k_geometry_block_resource_count
};

#ifdef TAG_BUILD
extern long const _tag_file_cache_invalid;
#endif

/* ---------- structures */

/* One piece of a block's resource data. The primary locator is the offset, in the section data, of the tag block, tag data
   or vertex buffer that refers to it. The secondary locator is the element size of a tag block, or the index of a vertex
   buffer in the tag block at the primary locator (NONE when the vertex buffer itself is there). The cache file locator is what
   the primary locator becomes in a cache file, where the structures are shorter. */
struct geometry_block_resource
{
	c_enum<e_geometry_block_resource_type, unsigned char, _geometry_block_resource_tag_block, k_geometry_block_resource_count> type;
	char alignment_bits;
#ifdef TAG_BUILD
	word cache_file_locator;
#else
	word pad;
#endif
	word primary_locator;
	word secondary_locator;
	long resource_data_size;
	long resource_data_offset;
};

/* ---------- forward declarations */

struct geometry_block_info;

#ifdef TAG_BUILD
struct tag_block;
struct tag_block_definition;
#endif

/* ---------- classes */

#ifdef TAG_BUILD

/* Tags write their resources with it. The file that is written is a cache file, the file of the tag cache or the
dynamic cache file. The class name is original, the names of the functions are guesses. */
class c_tag_file_cache_writer
{
public:
	virtual long round_up_read_size(long size) = 0;
	virtual void *get_scratch_space(long size, long *actual_size) = 0;
	virtual bool write(long cache_file_type, void const *data, long size, long *offset) = 0;
};

#endif

/* ---------- prototypes */

#ifdef TAG_BUILD
void geometry_block_info_initialize(geometry_block_info *block_info);
bool geometry_section_verify_block_info(long tag_index, tag_block *tag_section, geometry_block_info *block_info);
bool geometry_section_build_block_info(long tag_index, tag_block *tag_section, geometry_block_info *block_info);
long geometry_section_stream_to_block(long tag_index, tag_block *tag_section, geometry_block_info const *block_info, byte *block_data);
bool geometry_section_prepare_for_cache(long tag_index, void *owner_structure, long owner_structure_size, tag_block *tag_section, geometry_block_info *block_info, long cache_file_type, c_tag_file_cache_writer *cache_interface);
void geometry_block_link(long tag_index, void *owner_structure, long owner_structure_size, tag_block_definition const *owner_block_definition, tag_block *tag_section, geometry_block_info *block_info);
void geometry_block_unlink(geometry_block_info *block_info);
#endif

bool geometry_block_info_valid(geometry_block_info const *block_info);
#ifdef TAG_BUILD
void geometry_section_reconstruct_from_block(geometry_block_info const *block_info, long block_data_size, byte const *block_data);
#else
void geometry_section_reconstruct_from_block(geometry_block_info const *block_info, long block_data_size, byte const *block_data, bool without_index_buffer);
#endif
bool geometry_section_block_in_use(geometry_block_info const *block_info, long block_data_size, byte const *block_data);
void geometry_section_block_until_idle(geometry_block_info const *block_info, long block_data_size, byte const *block_data);
void geometry_section_release_block(geometry_block_info const *block_info, long block_data_size, byte const *block_data);
bool geometry_section_verify_block(geometry_block_info const *block_info, long block_data_size, byte const *block_data);

#endif // __GEOMETRY_BLOCK_H__
