#ifndef __RASTERIZER_VERTEX_BUFFERS_H__
#define __RASTERIZER_VERTEX_BUFFERS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_platform.h"

/* ---------- forward declarations */

struct rasterizer_vertex_declaration;

/* ---------- types */

struct rasterizer_vertex_buffer
{
	byte declaration_index;
	byte stride;
	word count;
	long actual_vertex_offset_bytes;
	long default_vertex_offset_bytes;
	void *base_address;
	void *hardware_format;
#ifdef _XBOX
	D3DVertexBuffer local_d3d_vertex_buffer;
#else
	unsigned long local_d3d_vertex_buffer[3]; // only the Xbox has it here, but the size is part of the tags
#endif
};

/* ---------- prototypes */

void rasterizer_vertex_buffer_register(rasterizer_vertex_buffer *vertex_buffer, void *actual_vertex_data, bool block_until_not_busy);
bool rasterizer_vertex_buffer_valid_range(rasterizer_vertex_buffer const *vertex_buffer, long first_vertex_index, long vertex_count);
long rasterizer_vertex_buffer_get_stride(rasterizer_vertex_buffer const *vertex_buffer);
long rasterizer_vertex_buffer_get_size(rasterizer_vertex_buffer const *vertex_buffer);
bool rasterizer_vertex_buffer_new(rasterizer_vertex_buffer *vertex_buffer, rasterizer_vertex_declaration const *declaration, long count, long actual_vertex_offset_bytes, long default_vertex_offset_bytes, bool cpu_access, void const *vertex_data, long vertex_data_size, long flags);
bool rasterizer_vertex_buffer_write_vertices(rasterizer_vertex_buffer *vertex_buffer, long first_vertex_index, long vertex_count, void const *vertex_data, long vertex_data_size);
bool rasterizer_vertex_buffer_lock(rasterizer_vertex_buffer *vertex_buffer, long first_vertex_index, long vertex_count, void **data, long *out_buffer_size);
bool rasterizer_vertex_buffer_unlock(rasterizer_vertex_buffer *vertex_buffer);
void rasterizer_vertex_buffer_delete(rasterizer_vertex_buffer *vertex_buffer);

#endif // __RASTERIZER_VERTEX_BUFFERS_H__
