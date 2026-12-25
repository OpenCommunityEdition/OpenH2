#ifndef __ANIMATION_CACHE_H__
#define __ANIMATION_CACHE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/physical_memory_map.h"

/* ---------- forward declarations */

enum string_id;

/* ---------- types */

/* Part of the animation graph tag. */
struct s_animation_block_info
{
	long owner_tag_index;
	long animation_block_size;
	long animation_block_offset;
	long runtime_cache_block_index;
	bool written_to_cache;
};

/* Members are named after the console variables that set them. */
struct s_animation_cache_debug_options_definition
{
	bool graph;
	bool list;
	bool status;
	bool block_warning;
	bool debug_display;
};

/* ---------- prototypes */

void animation_cache_new(void);
void animation_cache_memory_initialize(e_map_memory_configuration memory_configuration);
void animation_cache_memory_dispose(void);
void animation_cache_delete(void);
void animation_cache_open(void);
void animation_cache_close(void);
bool animation_cache_in_use(void);
bool animation_cache_unavailable(void);
void animation_cache_idle(void);
void animation_cache_flush(void);
void animation_cache_flush_tag(long tag_index);
void animation_cache_preload_data(s_animation_block_info *block_info, bool important);
void *animation_cache_retrieve_data(s_animation_block_info *block_info, string_id animation_name);
void animation_cache_block_new(s_animation_block_info *animation_block_info);
void animation_cache_block_delete(s_animation_block_info *animation_block_info);
void animation_cache_debug_render(void);
void animation_cache_stats_reset(void);
void animation_cache_prepare_for_tag_reload(void);
bool animation_cache_recover_from_tag_reload(void);
void animation_cache_log_event(char const *format, ...);

/* ---------- globals */

extern s_animation_cache_debug_options_definition animation_cache_debug_options;
extern bool g_animation_cache_generate_log;
extern bool g_animation_cache_list_delays;
extern long maximum_incoming_animation_blocks;

#endif // __ANIMATION_CACHE_H__
