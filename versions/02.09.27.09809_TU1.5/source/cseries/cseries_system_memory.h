#ifndef __CSERIES_SYSTEM_MEMORY_H__
#define __CSERIES_SYSTEM_MEMORY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

void system_heap_validate(void);
void *system_malloc(unsigned int size);
void system_free(void *pointer);
void *system_realloc(void *pointer, unsigned int size);
unsigned int system_get_used_memory_size(void *pointer);
unsigned long system_memory_get_alignment_bits(void);

#endif // __CSERIES_SYSTEM_MEMORY_H__
