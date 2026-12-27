#ifndef __RASTERIZER_XBOX_BITMAPS_H__
#define __RASTERIZER_XBOX_BITMAPS_H__
#pragma once

/* ---------- headers */

#include "math/integer_math.h"

/* ---------- forward declarations */

struct bitmap_data;

/* ---------- prototypes */

bool rasterizer_bitmap_new(bitmap_data *bitmap);
unsigned long rasterizer_bitmap_format_to_hardware_format(short format, word flags, bool linear);
void rasterizer_bitmap_changed(bitmap_data *bitmap);
void rasterizer_bitmap_delete(bitmap_data *bitmap);
bool rasterizer_default_bitmaps_initialize(void);
void rasterizer_default_bitmaps_dispose(void);
bool rasterizer_palette_new(long palette_type, unsigned long const *palette_data, void **hardware_palette);
void rasterizer_palette_delete(void *hardware_palette);
bool rasterizer_build_fake_bitmap_from_texture(void const *void_texture, bitmap_data *bitmap);

#endif // __RASTERIZER_XBOX_BITMAPS_H__
