#ifndef __RASTERIZER_SWIZZLE_H__
#define __RASTERIZER_SWIZZLE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"

/* ---------- forward declarations */

struct bitmap_data;

/* ---------- prototypes */

#ifdef OPENH2_NATIVE
/* port: check the same layout before acquiring the texture lock. */
bool rasterizer_xbox_bitmap_valid(bitmap_data const *bitmap);
#endif

short rasterizer_xbox_bitmap_get_low_detail_max_mipmap_count(bitmap_data const *bitmap);
short rasterizer_xbox_bitmap_size_get_max_mipmap_count(short width, short height, short depth, short bitmap_format, bool linear, short mipmap_count);
long rasterizer_xbox_bitmap_get_pixel_data_size(bitmap_data const *bitmap);
bool rasterizer_xbox_bitmap_rebuild_hardware_format(bitmap_data *hardware_bitmap, e_texture_size texture_size, bool *swizzled);
void bitmap_swizzle_vector2d(short dim_x, short dim_y, short x, short y, long *const result);
short rasterizer_xbox_bitmap_get_max_mipmap_count(bitmap_data const *bitmap);
long rasterizer_xbox_bitmap_size_get_pixel_data_size(short width, short height, short depth, short type, short bitmap_format, bool linear, short mipmap_count);
void rasterizer_xbox_bitmap_swizzle2d_byte(void *dst, void const *src, short width, short height);
void rasterizer_xbox_bitmap_swizzle2d_word(void *dst, void const *src, short width, short height);
void rasterizer_xbox_bitmap_swizzle2d_long(void *dst, void const *src, short width, short height);
void rasterizer_xbox_bitmap_swizzle3d_byte(void *dst, void const *src, short width, short height, short depth);
void rasterizer_xbox_bitmap_swizzle3d_word(void *dst, void const *src, short width, short height, short depth);
void rasterizer_xbox_bitmap_swizzle3d_long(void *dst, void const *src, short width, short height, short depth);

#endif // __RASTERIZER_SWIZZLE_H__
