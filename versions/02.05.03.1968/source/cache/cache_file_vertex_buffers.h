#ifndef __CACHE_FILE_VERTEX_BUFFERS_H__
#define __CACHE_FILE_VERTEX_BUFFERS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct rasterizer_vertex_buffer;
struct rasterizer_vertex_declaration;

/* ---------- types */

/* Where the vertex buffers of a region and their vertices are after dump_cache_file_vertex_buffer_region_data. */
struct cache_file_vertex_data_definition
{
	void *vertex_buffers;
	long vertex_buffer_count;
	void *end;
};

typedef void (*cache_file_vertex_buffer_created_function)(rasterizer_vertex_buffer *vertex_buffer, long flags, bool created);

/* ---------- prototypes */

void cache_file_vertex_buffer_regions_initialize(void);
void cache_file_vertex_buffer_regions_dispose(void);
unsigned long create_cache_file_vertex_buffer_region(cache_file_vertex_buffer_created_function created_function);
unsigned long set_active_cache_file_vertex_buffer_region(unsigned long new_region_index);
void set_cache_file_vertex_buffer_region_key(unsigned long region_index, unsigned long key);
unsigned long get_cache_file_vertex_buffer_region_from_key(unsigned long key);
void dump_cache_file_vertex_buffer_region_data(unsigned long region_index, void *buffer, void *real_base, void *virtual_base, cache_file_vertex_data_definition *definition);
void free_cache_file_vertex_buffer_region(unsigned long region_index);

#endif // __CACHE_FILE_VERTEX_BUFFERS_H__
