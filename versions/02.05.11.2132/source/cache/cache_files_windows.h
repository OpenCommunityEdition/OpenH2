#ifndef __CACHE_FILES_WINDOWS_H__
#define __CACHE_FILES_WINDOWS_H__
#pragma once

/* ---------- headers */

#include "cache/cache_files.h"
#include "cseries/async.h"
#include "scenario/scenario.h"

/* ---------- constants */

enum cache_file_status
{
	_cache_file_not_loaded = 0,
	_cache_file_loading,
	_cache_file_loaded,
	_cache_file_failed_to_load
};

enum cache_file_priority
{
	_cache_file_priority_blocking = 0,
	_cache_file_priority_background
};

/* ---------- forward declarations */

struct cache_file_structure_bsp_header;
struct cache_file_tags_header;

/* ---------- prototypes */

void cache_files_initialize(void);
void cache_files_dispose(void);
bool cache_file_open(char const *scenario_name, void *void_header);
void cache_file_close(void);
void cache_file_block_until_not_busy(void);
void tags_header_register_vertex_buffers(cache_file_tags_header *tags_header);
void tags_header_deregister_vertex_buffers(cache_file_tags_header *tags_header);
void structure_bsp_header_register_vertex_buffers(cache_file_structure_bsp_header *structure_bsp_header);
void structure_bsp_header_deregister_vertex_buffers(cache_file_structure_bsp_header *structure_bsp_header);
cache_file_status cache_files_get_file_status(char const *map_name);
bool cache_files_copy_start(char const *map_name, cache_file_priority priority);
void cache_files_copy_set_priority(bool blocking);
void cache_files_copy_do_work(void);
bool cache_files_copy_in_progress(real *progress);
void cache_files_copy_halt(void);
long cache_file_round_up_read_size(long size);

#ifdef TAG_BUILD
bool build_cache_file_begin(char const *scenario_name);
bool build_cache_file_add_resource(void const *buffer, long buffer_size, long *file_offset);
long build_cache_file_size(void);
unsigned long build_cache_file_checksum(void);
bool build_cache_file_end(void const *header);
void build_cache_file_cancel(void);
#endif

/* ---------- globals */

extern bool display_precache_progress;

#endif // __CACHE_FILES_WINDOWS_H__
