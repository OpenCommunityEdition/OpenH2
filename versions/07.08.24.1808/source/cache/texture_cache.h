#ifndef __TEXTURE_CACHE_H__
#define __TEXTURE_CACHE_H__
#pragma once

/* ---------- headers */

#include "bitmaps/bitmaps.h"
#include "cseries/allocation.h"
#include "cseries/async.h"

/* ---------- constants */

enum e_texture_cache_allocation
{
	_texture_cache_allocation_fast = 0,
	_texture_cache_allocation_more_reliable,
	_texture_cache_allocation_most_reliable,
	k_texture_cache_allocation_count
};

enum e_texture_cache_block_type
{
	_texture_cache_block_type_all = 0,
	_texture_cache_block_type_lightmaps,
	_texture_cache_block_type_screenshot
};

/* The flags of _texture_cache_bitmap_get_hardware_format. */
enum
{
	_texture_cache_block_bit = 0,
	_texture_cache_load_bit,
	_texture_cache_high_resolution_only_bit,
	_texture_cache_important_bit,
	_texture_cache_predicted_bit
};

/* ---------- macros */

#ifndef DEBUG
// Release versions leave out where the allocation was made, in the calls as in the function itself.
#define texture_cache_malloc(size, allocation_speed, file, line, user_data, idle_proc, termination_proc) texture_cache_malloc(size, allocation_speed, user_data, idle_proc, termination_proc)
#define texture_cache_malloc_internal(size, alignment, file, line, user_data, idle_proc, termination_proc) texture_cache_malloc_internal(size, alignment, user_data, idle_proc, termination_proc)
#define texture_cache_free(pointer, file, line) texture_cache_free(pointer)
#endif

/* ---------- forward declarations */

struct D3DBaseTexture;

/* ---------- types */

struct texture_cache_debug_options_definition
{
	bool display_mipmap_bias;
	bool display_cache_graph;
	bool display_cache_list;
	bool force_low_detail;
	bool force_medium_detail;
	bool force_high_detail;
	bool status;
	bool usage;
	bool block_warning;
	bool lod_bias;
	bool dynamic_low_detail_texture;
};

class c_texture_cache_allocation : public c_allocation_base
{
public:
	c_texture_cache_allocation();
	c_texture_cache_allocation(void (*idle_proc)(void *, void *), void (*termination_proc)(void *, void *));

	virtual void *ALLOCATE(unsigned int size, char const *file, long line, char const *type, char const *subtype, char const *name);
	virtual void DEALLOCATE(void *pointer, char const *file, long line);

private:
	void (*m_idle_proc)(void *, void *);
	void (*m_termination_proc)(void *, void *);
};

/* ---------- prototypes */

void texture_cache_new(void);
void texture_cache_delete(void);
bool texture_cache_open_pregame(void);
void texture_cache_close_pregame(void);
bool texture_cache_open(void);
bool texture_cache_preload(long index, bool *error);
void texture_cache_close(void);
bool texture_cache_is_open(void);
void texture_cache_block_for_one_frame(e_texture_cache_block_type block_type);
bool texture_cache_is_blocking(void);
void texture_cache_update_for_render(void);
bool texture_cache_is_blocking(void);
void texture_cache_idle(void);
void texture_cache_enable_game_texture(bool enable);
bool texture_cache_bitmap_new(long tag_index, bitmap_data *bitmap);
void texture_cache_bitmap_delete(bitmap_data *bitmap);
void texture_cache_bitmap_reset(long tag_index, bitmap_data *bitmap);
void texture_cache_bitmap_downsample(long tag_index, bitmap_data *bitmap);
D3DBaseTexture *get_specified_texture(bitmap_data *bitmap, e_texture_size texture_size, bool block, bool load, bool request_only, e_async_priority priority, bool *blocked, bool *stabbed);
bool texture_cache_bitmap_permanently_lock(bitmap_data *bitmap);
bool texture_cache_predict(bitmap_data *bitmap);
void texture_cache_get_created_textures(bitmap_data ***textures, unsigned long *count);
#ifdef TAG_BUILD
/* Nobody uses the last parameter of these. */
void *_texture_cache_bitmap_get_hardware_format(bitmap_data *bitmap, long flags, real lod_bias, long unused);
void *texture_cache_bitmap_load(bitmap_data *bitmap, real lod_bias);
void *texture_cache_bitmap_precache(bitmap_data *bitmap, real lod_bias, long unused = 0);
void *texture_cache_bitmap_loaded(bitmap_data *bitmap, real lod_bias, long unused = 0);
#else
/* out_failed can be NULL. */
void *_texture_cache_bitmap_get_hardware_format(bitmap_data *bitmap, long flags, real lod_bias, bool *out_failed);
void *texture_cache_bitmap_load(bitmap_data *bitmap, real lod_bias);
void *texture_cache_bitmap_precache(bitmap_data *bitmap, real lod_bias, bool *out_failed = NULL);
void *texture_cache_bitmap_loaded(bitmap_data *bitmap, real lod_bias, bool *out_failed = NULL);
#endif
void *texture_cache_bitmap_high_resolution_load(bitmap_data *bitmap);
void *texture_cache_bitmap_high_resolution_precache(bitmap_data *bitmap);
void *texture_cache_bitmap_high_resolution_important_precache(bitmap_data *bitmap);
void *texture_cache_bitmap_high_resolution_loaded(bitmap_data *bitmap);
void texture_cache_test_malloc(void);
#ifndef TAG_BUILD
bool texture_cache_enable_predictions(void);
void texture_cache_set_blocking(bool blocking);
#endif
void texture_cache_flush(void);
long texture_cache_compute_savings(void);
void texture_cache_list_print_string(char *buffer, long buffer_size, long block_index);
void texture_cache_debug_render(void);
long texture_cache_get_locked_size(void);
void *texture_cache_malloc(long size, e_texture_cache_allocation allocation_speed, char const *source_file, long source_line, void *user_data, void (*idle_proc)(void *, void *), void (*termination_proc)(void *, void *));
void texture_cache_free(void *pointer, char const *source_file, long source_line);

/* ---------- globals */

extern texture_cache_debug_options_definition texture_cache_debug_options;
extern long g_texture_cache_lruv_age;
extern bool g_texture_cache_allow_fast_path;
extern c_texture_cache_allocation *g_texture_cache_allocation;

#endif // __TEXTURE_CACHE_H__
