#pragma once

void system_heap_validate(void);
void *system_malloc(size_t size, char const *file, long line);
void *system_realloc(void *pointer, size_t size, char const *file, long line);
void system_free(void *pointer);
size_t system_get_used_memory_size(void *pointer);
unsigned long system_memory_get_alignment_bits(void);
