#ifndef __RASTERIZER_XBOX_BINK_H__
#define __RASTERIZER_XBOX_BINK_H__
#pragma once

/* ---------- prototypes */

void const *rasterizer_bink_allocate_frame(long width, long height, long format, void *texture_header_memory, long texture_header_memory_size, void *(*allocator)(unsigned long size_in_bytes, unsigned long alignment_in_bytes), unsigned long *out_frame_memory_size, void const **out_frame_memory_address);
void *rasterizer_bink_lock_frame(void const *frame_texture, long *out_pitch_bytes);
void rasterizer_bink_unlock_frame(void const *frame_texture);
void rasterizer_bink_deallocate_frame(void const *frame_texture);

#endif // __RASTERIZER_XBOX_BINK_H__
