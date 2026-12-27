#ifndef __GEOMETRY_BLOCK_H__
#define __GEOMETRY_BLOCK_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum e_geometry_block_resource_type
{
	_geometry_block_resource_tag_block = 0,
	_geometry_block_resource_tag_data,
	_geometry_block_resource_vertex_buffer,
	k_geometry_block_resource_count
};

enum
{
	MAXIMUM_RESOURCES_PER_GEOMETRY_BLOCK = 1024
};

/* ---------- structures */

/* One piece of a block's resource data. The primary locator is the offset, in the section data, of the tag block, tag data
   or vertex buffer that refers to it. The secondary locator is the element size of a tag block, or the index of a vertex
   buffer in the tag block at the primary locator (NONE when the vertex buffer itself is there). */
struct geometry_block_resource
{
	byte type;
	char alignment_bits;
	word pad;
	word primary_locator;
	word secondary_locator;
	long resource_data_size;
	long resource_data_offset;
};

/* ---------- forward declarations */

struct geometry_block_info;
struct tag_block;

/* ---------- prototypes */

#ifdef TAG_BUILD
bool geometry_section_build_block_info(long tag_index, tag_block *tag_section, geometry_block_info *block_info);
long geometry_section_stream_to_block(long tag_index, tag_block *tag_section, geometry_block_info const *block_info, byte *block_data);
void geometry_block_link(long tag_index, void *owner_structure, long owner_structure_size, tag_block *tag_section, geometry_block_info *block_info);
#endif

bool geometry_block_info_valid(geometry_block_info const *block_info);
void geometry_section_reconstruct_from_block(geometry_block_info const *block_info, long block_data_size, byte const *block_data);
void geometry_section_release_block(geometry_block_info const *block_info, long block_data_size, byte const *block_data);
bool geometry_section_verify_block(geometry_block_info const *block_info, long block_data_size, byte const *block_data);

#ifdef TAG_BUILD
bool geometry_section_build_block_info(long tag_index, tag_block *tag_section, geometry_block_info *block_info);
#endif

#endif // __GEOMETRY_BLOCK_H__
