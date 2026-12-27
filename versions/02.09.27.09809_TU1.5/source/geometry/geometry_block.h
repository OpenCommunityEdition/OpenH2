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

/* ---------- structures */

/* One piece of a block's resource data. The primary locator is the offset, in the section data, of the tag block, tag data
   or vertex buffer that refers to it. The secondary locator is the element size of a tag block, or the index of a vertex
   buffer in the tag block at the primary locator (NONE when the vertex buffer itself is there). */
struct geometry_block_resource
{
	c_enum<e_geometry_block_resource_type, unsigned char, _geometry_block_resource_tag_block, k_geometry_block_resource_count> type;
	char alignment_bits;
	word pad;
	word primary_locator;
	word secondary_locator;
	long resource_data_size;
	long resource_data_offset;
};

/* ---------- forward declarations */

struct geometry_block_info;

/* ---------- prototypes */

bool geometry_block_info_valid(geometry_block_info const *block_info);
void geometry_section_reconstruct_from_block(geometry_block_info const *block_info, long block_data_size, byte const *block_data);
bool geometry_section_block_in_use(geometry_block_info const *block_info, long block_data_size, byte const *block_data);
void geometry_section_block_until_idle(geometry_block_info const *block_info, long block_data_size, byte const *block_data);
void geometry_section_release_block(geometry_block_info const *block_info, long block_data_size, byte const *block_data);
bool geometry_section_verify_block(geometry_block_info const *block_info, long block_data_size, byte const *block_data);

#endif // __GEOMETRY_BLOCK_H__
