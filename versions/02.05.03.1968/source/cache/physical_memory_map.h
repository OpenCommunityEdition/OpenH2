#ifndef __PHYSICAL_MEMORY_MAP_H__
#define __PHYSICAL_MEMORY_MAP_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum memory_stage
{
	_memory_stage_initial = 0,
	_memory_stage_game_initialize,
	_memory_stage_level_initialize,
	_memory_stage_in_level,
	k_memory_stage_count
};

enum e_physical_memory_flags
{
	_physical_memory_write_combine_bit = 0,
	_physical_memory_fixed_address_bit,
	_physical_memory_minidump_bit,
	k_physical_memory_flags_count
};

/* ---------- forward declarations */

struct s_physical_memory_journal_entry;

/* ---------- prototypes */

void physical_memory_initialize(void);
void physical_memory_dispose(void);
#ifdef _XBOX
void physical_memory_stage_push(memory_stage stage);
void physical_memory_stage_pop(memory_stage stage);
#endif
void *_physical_memory_malloc(memory_stage stage, char const *name, long size, long flags, char const *file, long line);
void physical_memory_free(void *base_address);
long physical_memory_get_remaining(void);
bool physical_memory_range_writable(void *base, long length);
s_physical_memory_journal_entry *physical_memory_get_free_journal_entry(void);
s_physical_memory_journal_entry *physical_memory_get_journal_entry(void *ptr);
void physical_memory_free_journal_entry(s_physical_memory_journal_entry *journal_entry);
s_physical_memory_journal_entry *physical_memory_get_next_journal_entry(memory_stage stage, s_physical_memory_journal_entry const *journal_entry);

/* ---------- globals */

extern bool debug_physical_memory;

/* ---------- public code */

#ifndef _XBOX
inline void physical_memory_stage_push(memory_stage stage)
{
}

inline void physical_memory_stage_pop(memory_stage stage)
{
}
#endif

inline long physical_memory_round_up_allocation_size(long size)
{
	long rounded_size = (size + k_physical_memory_page_mask) & ~k_physical_memory_page_mask;

	return rounded_size;
}

#endif // __PHYSICAL_MEMORY_MAP_H__
