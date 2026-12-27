#pragma once

void *game_state_malloc(char const *name, char const *type, size_t unaligned_size);
void *game_state_malloc_aligned(char const *name, char const *type, size_t in_size, long alignment_bits);
struct s_memory_pool *game_state_memory_pool_new(char const *name, size_t size);
void const *game_state_get_buffer_address(long *buffer_size);
void game_state_get_core_file_reference(char const *core_name, struct s_file_reference *file);
void game_state_save_core(char const *name);
