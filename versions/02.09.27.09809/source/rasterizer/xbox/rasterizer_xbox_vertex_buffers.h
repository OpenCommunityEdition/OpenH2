#ifndef __RASTERIZER_XBOX_VERTEX_BUFFERS_H__
#define __RASTERIZER_XBOX_VERTEX_BUFFERS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct rasterizer_vertex_buffer;

/* ---------- prototypes */

bool rasterizer_vertex_buffer_offsets_available(void);
bool rasterizer_vertex_buffer_allocate_cpu_access(rasterizer_vertex_buffer *vertex_buffer, long vertex_count, long stride, long extra_size);
void rasterizer_vertex_buffer_apply_offset(rasterizer_vertex_buffer *vertex_buffer, long actual_vertex_offset_bytes, bool block_until_not_busy);
bool rasterizer_vertex_buffer_lock(rasterizer_vertex_buffer *vertex_buffer, long first_vertex_index, long vertex_count, void **data, long *out_buffer_size);
bool rasterizer_vertex_buffer_unlock(rasterizer_vertex_buffer *vertex_buffer);
#ifdef _XBOX
long rasterizer_get_hardware_vertex_format(long type);
#else
long rasterizer_vertex_element_type_to_d3d(long element_type);
#endif

#endif // __RASTERIZER_XBOX_VERTEX_BUFFERS_H__
