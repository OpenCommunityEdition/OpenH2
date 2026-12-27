#ifndef __GAME_STATE_PC_H__
#define __GAME_STATE_PC_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

void *game_state_allocate_buffer(long cpu_size, long gpu_size);
void game_state_protect_buffer(void *buffer, long cpu_size, long gpu_size);
void game_state_free_buffer(void);
void game_state_create_or_open_file(void);
void game_state_close_file(void);
unsigned char game_state_write_to_file(void);
unsigned char game_state_read_from_file(void);
unsigned char game_state_read_header_from_persistent_storage(void *header, unsigned long header_size);
void game_state_write_to_persistent_storage(void *buffer, unsigned long header_size, unsigned long buffer_size);
void game_state_read_from_persistent_storage(void *buffer, unsigned long buffer_size);

#endif // __GAME_STATE_PC_H__
