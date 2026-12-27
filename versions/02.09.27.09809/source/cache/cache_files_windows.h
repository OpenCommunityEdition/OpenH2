#ifndef __CACHE_FILES_WINDOWS_H__
#define __CACHE_FILES_WINDOWS_H__
#pragma once

/* ---------- headers */

#include "cache/cache_files.h"
#include "cseries/async.h"
#include "scenario/scenario.h"

/* ---------- constants */

/* The names are those of Halo 3, which has as many. */
enum e_cache_file_load_action
{
	_cache_file_load_action_precache_level = 0,
	_cache_file_load_action_request_level,
	_cache_file_load_action_console_command,
	_cache_file_load_action_precache_single_player_shared_level,
	_cache_file_load_action_introduction,
	_cache_file_load_action_precache_multiplayer_shared_level,
	_cache_file_load_action_precache_main_menu,
	k_cache_file_load_action_count,
	_cache_file_load_action_none = NONE
};

enum e_cache_file_status
{
	_cache_file_not_loaded = 0,
	_cache_file_pending,
	_cache_file_loading,
	_cache_file_loaded,
	_cache_file_failed_to_load
};

/* ---------- prototypes */

void cache_files_initialize(void);
void cache_files_dispose(void);
bool cache_file_open(char const *scenario_name, void *void_header);
void cache_file_close(void);
long cache_file_read_ex(long tag_index, long offset, long size, void *buffer, long volatile *bytes_read, bool volatile *completion_flag_reference, e_async_category category, e_async_priority priority);
void cache_file_block_until_not_busy(void);
bool cache_files_copy_map_start_only(char const *map_name, e_cache_file_load_action action);
bool cache_files_copy_map(char const *map_name, e_cache_file_load_action action);
void cache_files_copy_stop(char const *map_name);
e_cache_file_load_action cache_files_get_load_action(char const *map_name);
e_cache_file_status cache_files_get_file_status(char const *map_name);
void cache_file_copy_texture_cache_termination_proc(void *ptr, void *user_data);
#ifdef TAG_BUILD
inline void cache_file_map_clear_all_failures(void)
{
}
#else
void cache_file_map_clear_all_failures(void);
#endif
char const *shared_database_type_get_string(e_shared_resource_database_type database_type);
#ifdef TAG_BUILD
inline void cache_files_copy_do_work(void)
{
}
#else
void cache_files_copy_do_work(void);
#endif
bool cache_files_copy_in_progress(void);
real cache_files_individual_map_progress(char const *map_name);
void cache_files_copy_halt(void);
long cache_file_get_maximum_size(e_scenario_type scenario_type);
long cache_file_round_up_read_size(long size);
#ifdef TAG_BUILD
bool build_cache_file_begin(char const *scenario_name);
bool build_cache_file_add_resource(void const *buffer, long buffer_size, long *file_offset);
long build_cache_file_size(void);
unsigned long build_cache_file_checksum(void);
bool build_cache_file_end(s_cache_file_header *header);
void build_cache_file_cancel(void);
#endif

/* ---------- globals */

extern bool display_precache_progress;
extern bool g_log_precache_progress;

#ifdef TAG_BUILD

/* ---------- inline code */

/* The tools read the maps where they are: there is nothing to copy first. */

inline e_cache_file_status cache_files_get_file_status(char const *map_name)
{
	return _cache_file_loaded;
}

inline real cache_files_individual_map_progress(char const *map_name)
{
	return 1.0f;
}

#endif

#endif // __CACHE_FILES_WINDOWS_H__
