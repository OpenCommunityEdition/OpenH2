#ifndef __RASTERIZER_VERTEX_BUFFERS_H__
#define __RASTERIZER_VERTEX_BUFFERS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

#ifndef OPENH2_NATIVE
/* port: the host keeps the three guest words without the Xbox D3D type. */
#include "cseries/system_headers.h"
#endif
#ifdef TAG_BUILD

/* ---------- forward declarations */

#ifndef _XBOX
struct rasterizer_vertex_declaration;
struct tag_block;
#endif
#endif

/* ---------- types */

struct rasterizer_vertex_buffer
{
	byte type;
	byte stride;
	word count;
	long actual_vertex_offset_bytes;
	long default_vertex_offset_bytes;
	void *base_address;
	void *hardware_format;
#if defined(_XBOX) && !defined(OPENH2_NATIVE) // port: preserve the tag layout on desktop.
	D3DVertexBuffer local_d3d_vertex_buffer;
#else
	unsigned long local_d3d_vertex_buffer[3]; // only the Xbox has it here, but the size is part of the tags
#endif
};

#ifdef TAG_BUILD
struct triangle_buffer
{
	short type;
	long count;
	void const *triangles;
	void *hardware_format;
};

/* ---------- forward declarations */

struct rasterizer_vertex_declaration;
#endif

/* ---------- prototypes */

bool rasterizer_vertex_buffer_in_use(rasterizer_vertex_buffer *vertex_buffer);
void rasterizer_vertex_buffer_block_until_idle(rasterizer_vertex_buffer *vertex_buffer);
void rasterizer_vertex_buffer_register(rasterizer_vertex_buffer *vertex_buffer, void *actual_vertex_data, bool block_until_not_busy);
bool rasterizer_vertex_buffer_valid_range(rasterizer_vertex_buffer const *vertex_buffer, long first_vertex_index, long vertex_count);
#ifdef TAG_BUILD
bool rasterizer_triangle_buffer_new(triangle_buffer *triangle_buffer, short type, long count, void const *triangles);
void rasterizer_triangle_buffer_delete(triangle_buffer *triangle_buffer);
#endif
#ifndef _XBOX
bool rasterizer_vertex_buffer_write_vertices(rasterizer_vertex_buffer *vertex_buffer, long first_vertex_index, long vertex_count, void const *vertex_data, long vertex_data_size);
bool rasterizer_vertex_buffer_offsets_available(void);
bool rasterizer_vertex_buffer_allocate_cpu_access(rasterizer_vertex_buffer *vertex_buffer, long vertex_count, long stride, long extra_size);
void rasterizer_vertex_buffer_deallocate_cpu_access(rasterizer_vertex_buffer *vertex_buffer);
void rasterizer_vertex_buffer_apply_offset(rasterizer_vertex_buffer *vertex_buffer, long actual_vertex_offset_bytes, bool block_until_not_busy);
void rasterizer_vertex_buffer_remove_offset(rasterizer_vertex_buffer *vertex_buffer);
void rasterizer_deallocate_vertex_buffer(void *hardware_format);
#endif

#ifdef TAG_BUILD
#ifndef _XBOX
long rasterizer_vertex_buffer_get_size(rasterizer_vertex_buffer const *vertex_buffer);
bool rasterizer_vertex_buffer_new(rasterizer_vertex_buffer *vertex_buffer, rasterizer_vertex_declaration const *declaration, long count, long actual_vertex_offset_bytes, long default_vertex_offset_bytes, bool cpu_access, void const *vertex_data, long vertex_data_size, long flags);
bool rasterizer_vertex_buffer_lock(rasterizer_vertex_buffer *vertex_buffer, long first_vertex_index, long vertex_count, void **data, long *out_buffer_size);
bool rasterizer_vertex_buffer_unlock(rasterizer_vertex_buffer *vertex_buffer);
void rasterizer_vertex_buffer_delete(rasterizer_vertex_buffer *vertex_buffer);

/* a Direct3D index buffer with the word indices of the block */
void *rasterizer_index_buffer_new(tag_block const *indices);
void rasterizer_index_buffer_delete(void *index_buffer);
#endif

#endif
#endif // __RASTERIZER_VERTEX_BUFFERS_H__
