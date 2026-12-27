#ifndef __GAME_STATE_H__
#define __GAME_STATE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	k_game_state_cpu_size = 0x3BE000,
	k_game_state_gpu_size = 0x40000,
	k_game_state_file_size = k_game_state_cpu_size + k_game_state_gpu_size
};

/* ---------- forward declarations */

struct game_options;
struct memory_pool;
struct s_data_array;

/* ---------- prototypes */

void game_state_reset_mapping(void);
void game_state_initialize(void);
void game_state_dispose(void);
void game_state_initialize_for_new_map(void);
void game_state_dispose_from_old_map(void);
void *game_state_malloc(char const *name, char const *type, long size);
void *game_state_gpu_malloc(char const *name, char const *type, long size);
s_data_array *game_state_data_new(char const *name, long maximum_count, long size);
memory_pool *game_state_memory_pool_new(char const *name, long size);
void game_state_save(void);
void game_state_revert(void);
void game_state_try_and_load_from_persistent_storage(void);
void game_state_save_to_persistent_storage(void);
bool game_state_test_persistent_storage(char *const map_name, short *difficulty, bool *corrupted);
void game_state_save_core(char const *name);
void game_state_load_core(char const *name);
bool game_state_reverted(void);
bool game_state_get_game_options_from_core(char const *core_name, game_options *options);
void game_state_preserve(void);
void game_state_toggle_periodic_uploading_to_debug_server(bool upload_core);
void game_state_set_test_options(char const *test_option);
void game_state_upload_core_name(char const *core_name);
void game_state_upload_core(void);
bool game_state_debug_server_file_uploading_enabled(void);
bool game_state_backups_upload_to_debug_server(void);
bool game_state_backups_upload_complete(void);
void game_state_set_revert_time(void);

/* ---------- globals */

extern bool recover_saved_games_hack;

#endif // __GAME_STATE_H__
