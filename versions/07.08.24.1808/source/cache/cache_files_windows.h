#ifndef __CACHE_FILES_WINDOWS_H__
#define __CACHE_FILES_WINDOWS_H__
#pragma once

/* The tools have the first half of the prototypes, the game the second. Names of the second half that 2004 does not have are ours. */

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

#ifdef TAG_BUILD

/* ---------- prototypes */

void cache_files_initialize(void);
void cache_files_dispose(void);
bool cache_file_open(char const *scenario_name, void *void_header);
void cache_file_close(void);
long cache_file_read_ex(long tag_index, long offset, long size, void *buffer, long volatile *bytes_read, bool volatile *completion_flag_reference, e_async_category category, e_async_priority priority, long unused = 0);
void cache_file_block_until_not_busy(void);
bool cache_files_copy_map_start_only(char const *map_name, e_cache_file_load_action action);
bool cache_files_copy_map(char const *map_name, e_cache_file_load_action action);
void cache_files_copy_stop(char const *map_name);
e_cache_file_load_action cache_files_get_load_action(char const *map_name);
e_cache_file_status cache_files_get_file_status(char const *map_name);
void cache_file_copy_texture_cache_termination_proc(void *ptr, void *user_data);
inline void cache_file_map_clear_all_failures(void)
{
}
char const *shared_database_type_get_string(e_shared_resource_database_type database_type);
inline void cache_files_copy_do_work(void)
{
}
bool cache_files_copy_in_progress(void);
real cache_files_individual_map_progress(char const *map_name);
void cache_files_copy_halt(void);
long cache_file_get_maximum_size(e_scenario_type scenario_type);
long cache_file_round_up_read_size(long size);
bool build_cache_file_begin(wchar_t const *scenario_name);
bool build_cache_file_add_resource(void const *buffer, long buffer_size, long *file_offset);
long build_cache_file_get_offset(void);
long build_cache_file_size(void);
unsigned long build_cache_file_checksum(void);
bool build_cache_file_end(s_cache_file_header *header);
void build_cache_file_cancel(void);

#else

/* ---------- forward declarations */

struct s_file_handle;
struct s_map_id;

/* ---------- prototypes */

bool cache_files_initialize(void);
void cache_files_dispose(void);
bool cache_file_open_handle(wchar_t const *cache_file_path, s_cache_file_header *header, s_file_handle *out_file_handle, bool reopen);
bool cache_file_open_custom_map(wchar_t const *cache_file_path, s_cache_file_header *header, bool reopen);
bool cache_file_open_scenario(char const *scenario_name, void *void_header);
bool cache_file_open(char const *scenario_name, void *void_header, long index, bool *done);
bool cache_file_open_secure(struct s_map_id const *secure_map_id, void *void_header, long index, bool *done);
void cache_file_close_handle(s_file_handle *file_handle);
void cache_file_close(void);
bool cache_file_get_size(s_file_handle const *file_handle, long *out_size_high, unsigned long *out_size_low);
bool cache_file_blocking_read_from_file(s_file_handle const *file_handle, long tag_index, long offset, long size, void *buffer, bool blocking);
bool shared_cache_file_blocking_read(e_shared_resource_database_type database_type, long tag_index, long offset, long size, void *buffer, bool blocking);
long cache_file_read_from_file(s_file_handle const *file_handle, long tag_index, long offset, long size, void *buffer, bool volatile *completion_flag_reference, e_async_category category, e_async_priority priority);
long cache_file_read_ex(s_file_handle const *file_handle, long tag_index, long offset, long size, void *buffer, long volatile *bytes_read, bool volatile *completion_flag_reference, e_async_category category, e_async_priority priority, bool blocking);
void cache_file_block_until_not_busy(void);
bool cache_files_copy_next_map(char const *map_name, e_cache_file_load_action action);
bool cache_files_copy_map(char const *map_name, e_cache_file_load_action action);
void cache_files_copy_stop(char const *map_name);
e_cache_file_load_action cache_files_get_load_action(char const *map_name);
e_cache_file_status cache_files_get_file_status(char const *map_name);
e_cache_file_status cache_files_get_secure_file_status(s_map_id const *secure_map_id);
long cache_files_get_moved_file_count(void);
void cache_file_copy_texture_cache_termination_proc(void *ptr, void *user_data);
void cache_file_map_clear_all_failures(void);
bool cache_files_running_off_dvd(void);
char const *shared_database_type_get_string(e_shared_resource_database_type database_type);
bool cache_files_exit_game(void);
void cache_files_copy_do_work(void);
bool cache_files_copy_in_progress(void);
real cache_files_individual_map_progress(char const *map_name);
void cache_files_copy_halt(void);
long cache_file_get_maximum_size(e_scenario_type scenario_type);
long cache_file_round_up_read_size(long size);
void canonicalize_map_path(char const *source, c_static_string<256> *out_destination);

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
