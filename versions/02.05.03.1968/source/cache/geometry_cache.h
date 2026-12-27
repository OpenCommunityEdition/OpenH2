#ifndef __GEOMETRY_CACHE_H__
#define __GEOMETRY_CACHE_H__
#pragma once

/* ---------- headers */

#include "cache/physical_memory_map.h"
#include "geometry/geometry_block.h"
#include "memory/static_arrays.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum e_geometry_block_info_bit
{
	_geometry_block_cached_bit = 0,
	_geometry_block_uses_dynamic_cache_bit,
	k_number_of_geometry_block_info_bits
};

/* The flags of _geometry_cache_block_query. */
enum
{
	_geometry_cache_query_block_bit = 0,
	_geometry_cache_query_load_bit
};

/* ---------- types */

struct geometry_block_info
{
	long geometry_block_offset;
	long geometry_block_size;
	long section_data_size;
	long resource_data_size;
	tag_block resources;
	long owner_tag_index;
	short owner_tag_section_offset;
	bool runtime_section_data_valid;
	c_flags<e_geometry_block_info_bit, unsigned char, k_number_of_geometry_block_info_bits> flags;
	long runtime_cache_block_index;
};

struct geometry_cache_debug_options_definition
{
	bool display_cache_graph;
	bool display_cache_list;
	bool hog_memory;
};

/* ---------- prototypes */

void geometry_cache_new(void);
void geometry_cache_delete(void);
void geometry_cache_open(void);
void geometry_cache_close(void);
bool geometry_cache_in_use(void);
void geometry_cache_predict(geometry_block_info *block_info);
void geometry_cache_idle(void);
void geometry_cache_block_new(geometry_block_info *block_info);
void geometry_cache_block_delete(geometry_block_info *block_info);
bool _geometry_cache_block_query(geometry_block_info *block_info, long flags);
void geometry_cache_flush(void);
void geometry_cache_debug_render(void);

/* ---------- globals */

extern geometry_cache_debug_options_definition geometry_cache_debug_options;
extern bool debug_geometry_cache;

/* ---------- inline code */

inline bool geometry_cache_block_loaded(geometry_block_info const *block_info)
{
	return _geometry_cache_block_query((geometry_block_info *)block_info, 0);
}

inline bool geometry_cache_block_precache(geometry_block_info *block_info)
{
	return _geometry_cache_block_query(block_info, FLAG(_geometry_cache_query_load_bit));
}

inline bool geometry_cache_block_load(geometry_block_info *block_info)
{
	return _geometry_cache_block_query(block_info, FLAG(_geometry_cache_query_block_bit) | FLAG(_geometry_cache_query_load_bit));
}

#endif // __GEOMETRY_CACHE_H__
