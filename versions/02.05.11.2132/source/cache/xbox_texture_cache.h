#ifndef __XBOX_TEXTURE_CACHE_H__
#define __XBOX_TEXTURE_CACHE_H__
#pragma once

/* ---------- headers */

#include "bitmaps/bitmaps.h"

/* ---------- types */

struct bitmap_data;

/* ---------- prototypes */

bool bitmap_has_texture_size(bitmap_data *bitmap, e_texture_size texture_size);
void *texture_cache_steal_memory(long size);
void texture_cache_return_memory(void);

#endif // __XBOX_TEXTURE_CACHE_H__
