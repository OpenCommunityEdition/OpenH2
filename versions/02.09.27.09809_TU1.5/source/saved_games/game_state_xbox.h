#ifndef __GAME_STATE_XBOX_H__
#define __GAME_STATE_XBOX_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct s_saved_game_io_completion;

/* ---------- prototypes */

void *game_state_allocate_buffer(long cpu_size, long gpu_size);
void game_state_set_buffer_protection(void *buffer, long cpu_size, long gpu_size);
void game_state_free_buffer(void);
void game_state_create_or_open_file(void);
void game_state_close_file(void);
void game_state_write_to_file(short file_index);
bool game_state_file_is_valid(short file_index);
bool game_state_read_from_file(short file_index);
bool game_state_persistent_storage_exists(long saved_game_file_index);
bool game_state_read_header_from_persistent_storage_nonblocking(long saved_game_file_index, void *header, unsigned long header_size, unsigned long buffer_size, s_saved_game_io_completion *completion);
bool game_state_write_to_persistent_storage_nonblocking(long saved_game_file_index, void *buffer, unsigned long header_size, unsigned long buffer_size, s_saved_game_io_completion *completion);
void game_state_create_persistent_storage(char const *name);

#endif // __GAME_STATE_XBOX_H__
