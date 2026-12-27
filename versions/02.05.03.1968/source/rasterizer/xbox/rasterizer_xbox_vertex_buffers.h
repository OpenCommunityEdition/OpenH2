#ifndef __RASTERIZER_XBOX_VERTEX_BUFFERS_H__
#define __RASTERIZER_XBOX_VERTEX_BUFFERS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum e_triangle_buffer_type
{
	_triangle_buffer_type_triangles= 0,
	_triangle_buffer_type_precompiled_strip,

	k_number_of_triangle_buffer_types
};

/* ---------- forward declarations */

struct rasterizer_vertex_buffer;

/* ---------- types */

struct triangle_buffer
{
	short type;
	long count;
	void const *triangles;
	void *hardware_format;
};

/* ---------- prototypes */

bool rasterizer_vertex_buffer_offsets_available(void);
bool rasterizer_vertex_buffer_allocate_cpu_access(rasterizer_vertex_buffer *vertex_buffer, long vertex_count, long stride, long extra_size);
void rasterizer_vertex_buffer_apply_offset(rasterizer_vertex_buffer *vertex_buffer, long actual_vertex_offset_bytes, bool block_until_not_busy);
long rasterizer_get_hardware_vertex_format(long type);
void rasterizer_vertex_buffer_deallocate_cpu_access(rasterizer_vertex_buffer *vertex_buffer);
void rasterizer_vertex_buffer_remove_offset(rasterizer_vertex_buffer *vertex_buffer);
bool rasterizer_triangle_buffer_new(triangle_buffer *triangle_buffer, short type, long count, void const *triangles);
void rasterizer_triangle_buffer_delete(triangle_buffer *triangle_buffer);
void rasterizer_index_buffer_delete(void *index_buffer);

#endif // __RASTERIZER_XBOX_VERTEX_BUFFERS_H__
