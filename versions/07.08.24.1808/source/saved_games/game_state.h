#ifndef __GAME_STATE_H__
#define __GAME_STATE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

/* The flags of game_state_revert. */
enum
{
	_game_state_revert_by_scripting_bit = 0,
	_game_state_revert_keep_playing_cinematic_outros_bit,
	k_number_of_game_state_revert_bits
};

enum
{
	k_maximum_game_state_header_size = 5120
};

/* ---------- forward declarations */

enum e_campaign_difficulty_level;
enum e_map_id;
struct game_options;
struct s_file_reference;
struct s_memory_pool;
struct s_saved_game_io_completion;

/* ---------- prototypes */

void game_state_reset_mapping(long game_state_proc_flags);
void game_state_initialize(void);
void game_state_dispose(void);
void game_state_initialize_for_new_map(void);
void game_state_dispose_from_old_map(void);
void game_state_initialize_for_new_structure_bsp(void);
void game_state_dispose_from_old_structure_bsp(void);
void *game_state_malloc(char const *name, char const *type, long unaligned_size);
void *game_state_malloc_aligned(char const *name, char const *type, long in_size, long alignment_bits);
void *game_state_gpu_malloc(char const *name, char const *type, long size);
s_memory_pool *game_state_memory_pool_new(char const *name, long size);
void game_state_save(void);
void game_state_prepare_for_revert(void);
void game_state_revert(unsigned long revert_flags);
void game_state_try_and_load_from_persistent_storage(long saved_game_file_index);
void game_state_finish_load_from_persistent_storage(void);
bool game_state_is_blocking_due_to_shitty_hard_drive(void);
bool game_state_can_save_to_persistent_storage(void);
void game_state_save_to_persistent_storage_nonblocking(s_saved_game_io_completion *completion);
bool game_state_read_persistent_storage_header_nonblocking(long saved_game_file_index, byte (&header_storage)[k_maximum_game_state_header_size], s_saved_game_io_completion *completion);
bool game_state_query_persistent_storage_header(byte const (&header_storage)[k_maximum_game_state_header_size], e_map_id *out_map_id, e_campaign_difficulty_level *out_difficulty);
void game_state_save_core(char const *name);
void game_state_load_core(char const *name);
bool game_state_reverted(void);
bool game_state_get_game_options_from_core(char const *core_name, game_options *options);
void const *game_state_get_buffer_address(long *buffer_size);
void game_state_preserve(void);
void game_state_toggle_periodic_uploading_to_debug_server(bool upload_core);
char const *game_state_get_test_option_string(void);
void game_state_set_test_options(char const *test_option);
void game_state_upload_core_name(char const *core_name);
void game_state_upload_core(void);
bool game_state_debug_server_file_uploading_enabled(void);
long game_state_upload_debug_init(long maximum_file_count, s_file_reference *out_file_list);
void game_state_upload_debug_cleanup(void);
void game_state_get_core_file_reference(char const *core_name, s_file_reference *file);
bool create_file_from_buffer(char const *file_name, wchar_t const *file_contents);
void game_state_set_revert_time(long game_state_proc_flags);
void game_state_restore_internal(long game_state_proc_flags);
bool game_state_make_valid_persistent_storage(long saved_game_file_index);
bool game_state_read_header_from_persistent_storage_blocking(long saved_game_file_index, void *header, unsigned long header_size, unsigned long buffer_size);
void game_state_read_from_persistent_storage_blocking(long saved_game_file_index, void *buffer, unsigned long buffer_size);
bool game_state_write_to_persistent_storage_blocking(long saved_game_file_index, void *buffer, unsigned long header_size, unsigned long buffer_size);

/* ---------- globals */

extern bool recover_saved_games_hack;

#endif // __GAME_STATE_H__
