#ifndef __TEXTURE_CACHE_H__
#define __TEXTURE_CACHE_H__
#pragma once

/* ---------- headers */

#include "bitmaps/bitmaps.h"
#include "cseries/async.h"
#include "cseries/cseries.h"

/* ---------- constants */

/* The flags of _texture_cache_bitmap_get_hardware_format. */
enum
{
	_texture_cache_block_bit = 0,
	_texture_cache_load_bit,
	_texture_cache_high_resolution_only_bit,
	k_number_of_texture_cache_flags
};

/* ---------- forward declarations */

struct D3DBaseTexture;

/* ---------- types */

struct bitmap_data;

struct texture_cache_debug_options_definition
{
	bool display_cache_graph;
	bool display_cache_list;
	bool force_low_detail;
	bool force_medium_detail;
	long display_cache_list_page;
};

/* ---------- prototypes */

void texture_cache_new(void);
void texture_cache_delete(void);
void texture_cache_open(void);
void texture_cache_close(void);
void texture_cache_idle(void);
void texture_cache_bitmap_new(long tag_index, bitmap_data *bitmap);
void texture_cache_bitmap_delete(bitmap_data *bitmap);
D3DBaseTexture *get_specified_texture(bitmap_data *bitmap, e_texture_size texture_size, bool block, bool load, bool *stabbed);
void *_texture_cache_bitmap_get_hardware_format(bitmap_data *bitmap, long flags, real lod_bias);
void texture_cache_flush(void);
void texture_cache_debug_render(void);
void *texture_cache_malloc(long size);
void texture_cache_free(void *pointer);

/* ---------- globals */

extern texture_cache_debug_options_definition texture_cache_debug_options;
extern bool debug_texture_cache;

/* ---------- inline code */

inline void *texture_cache_bitmap_load(bitmap_data *bitmap, real lod_bias)
{
	return _texture_cache_bitmap_get_hardware_format(bitmap, FLAG(_texture_cache_block_bit) | FLAG(_texture_cache_load_bit), lod_bias);
}

inline void *texture_cache_bitmap_precache(bitmap_data *bitmap, real lod_bias)
{
	return _texture_cache_bitmap_get_hardware_format(bitmap, FLAG(_texture_cache_load_bit), lod_bias);
}

inline void *texture_cache_bitmap_high_resolution_load(bitmap_data *bitmap)
{
	return _texture_cache_bitmap_get_hardware_format(bitmap, FLAG(_texture_cache_block_bit) | FLAG(_texture_cache_load_bit) | FLAG(_texture_cache_high_resolution_only_bit), 0.0f);
}

inline void *texture_cache_bitmap_high_resolution_precache(bitmap_data *bitmap)
{
	return _texture_cache_bitmap_get_hardware_format(bitmap, FLAG(_texture_cache_load_bit) | FLAG(_texture_cache_high_resolution_only_bit), 0.0f);
}

inline void *texture_cache_bitmap_high_resolution_loaded(bitmap_data *bitmap)
{
	return _texture_cache_bitmap_get_hardware_format(bitmap, FLAG(_texture_cache_high_resolution_only_bit), 0.0f);
}

#endif // __TEXTURE_CACHE_H__
