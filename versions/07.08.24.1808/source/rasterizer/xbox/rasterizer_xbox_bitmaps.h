#ifndef __RASTERIZER_XBOX_BITMAPS_H__
#define __RASTERIZER_XBOX_BITMAPS_H__
#pragma once

/* ---------- headers */

#include "math/integer_math.h"

/* ---------- constants */

enum e_rasterizer_texture_lock
{
	_rasterizer_texture_lock_no_overwrite = 0,
	_rasterizer_texture_lock_wait,
	k_rasterizer_texture_lock_count
};

/* ---------- forward declarations */

struct bitmap_data;

/* ---------- prototypes */

bool rasterizer_bitmap_new(bitmap_data *bitmap);
void rasterizer_bitmap_2d_changed_rect(bitmap_data *bitmap, rectangle2d const *rect, bool wait_until_idle);
unsigned long rasterizer_bitmap_format_to_hardware_format(short format, word flags, bool linear);
void rasterizer_bitmap_changed(bitmap_data *bitmap);
void rasterizer_bitmap_delete(bitmap_data *bitmap);
void *rasterizer_texture_lock(bitmap_data *bitmap, e_rasterizer_texture_lock lock_type, long *pitch);
void rasterizer_texture_unlock(bitmap_data *bitmap);
bool rasterizer_build_fake_bitmap_from_texture(void const *void_texture, bitmap_data *bitmap);
bool rasterizer_release_fake_bitmap(void *void_texture, bitmap_data *bitmap);
bool rasterizer_default_bitmaps_initialize(void);
void rasterizer_default_bitmaps_dispose(void);
bool rasterizer_palette_new(long palette_type, unsigned long const *palette_data, void **hardware_palette);
void rasterizer_palette_delete(void *hardware_palette);

#endif // __RASTERIZER_XBOX_BITMAPS_H__
