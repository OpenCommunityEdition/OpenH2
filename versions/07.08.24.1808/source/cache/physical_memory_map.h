#ifndef __PHYSICAL_MEMORY_MAP_H__
#define __PHYSICAL_MEMORY_MAP_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/allocation.h"
#ifndef _XBOX
#include "cseries/debug_memory.h"
#endif

/* ---------- constants */

enum memory_stage
{
	_memory_stage_initial = 0,
	_memory_stage_game_initialize,
	_memory_stage_map_configuration,
	_memory_stage_level_initialize,
	_memory_stage_in_level,
	k_memory_stage_count
};

/* see compute_desired_map_memory_configuration */
enum e_map_memory_configuration
{
	_map_memory_configuration_none = 0,
	_map_memory_configuration_multiplayer, // the main menu too
	_map_memory_configuration_online_campaign,
	_map_memory_configuration_online_coop_campaign,
	_map_memory_configuration_campaign,
	_map_memory_configuration_coop_campaign,
	k_map_memory_configuration_count
};

#ifndef _XBOX
enum
{
	k_physical_memory_page_bits = 12
};
#endif

enum e_physical_memory_flags
{
	_physical_memory_write_combine_bit = 0,
	_physical_memory_fixed_address_bit,
	_physical_memory_minidump_bit,
	k_physical_memory_flags_count
};

/* ---------- macros */

/* Windows has no physical memory map: the blocks come from the debug heap. */
#ifdef _XBOX
#define match_physical_memory_free(file, line, base_address) physical_memory_free(base_address)
#else
#define _physical_memory_malloc(stage, name, size, flags, file, line) debug_malloc(size, k_physical_memory_page_bits, file, line, "physical memory", #stage, name)
#define match_physical_memory_free(file, line, base_address) debug_free(base_address, file, line)
#endif

/* ---------- forward declarations */

struct s_physical_memory_journal_entry;

/* ---------- prototypes */

void physical_memory_initialize(void);
void physical_memory_dispose(void);
void physical_memory_stage_push(memory_stage stage);
void physical_memory_stage_pop(memory_stage stage);
#ifdef _XBOX
void *_physical_memory_malloc(memory_stage stage, char const *name, long size, unsigned long flags, char const *file, long line);
#endif
void physical_memory_free(void *base_address);
void *physical_memory_map_physical_address(unsigned long physical_address);
long physical_memory_get_remaining(void);
bool physical_memory_range_writable(void *base, long length);
s_physical_memory_journal_entry *physical_memory_get_free_journal_entry(void);
s_physical_memory_journal_entry *physical_memory_get_journal_entry(void *ptr);
void physical_memory_free_journal_entry(s_physical_memory_journal_entry *journal_entry);
s_physical_memory_journal_entry *physical_memory_get_next_journal_entry(memory_stage stage, s_physical_memory_journal_entry const *journal_entry);
unsigned int get_extra_physical_memory_size(void);
long physical_memory_get_minidump_count(void);

bool map_memory_configuration_is_campaign(e_map_memory_configuration configuration);
bool map_memory_configuration_is_coop_campaign(e_map_memory_configuration configuration);
bool map_memory_configuration_is_online_campaign(e_map_memory_configuration configuration);
void *physical_memory_get_minidump_block(long desired_index, unsigned long *size);

/* ---------- globals */

extern bool debug_physical_memory;

/* ---------- public code */

inline long physical_memory_round_up_allocation_size(long size)
{
	long rounded_size = (size + k_physical_memory_page_mask) & ~k_physical_memory_page_mask;

	return rounded_size;
}

class c_physical_memory_allocation : public c_allocation_base
{
public:
	c_physical_memory_allocation(memory_stage stage, char const *name) :
		m_memory_stage(stage)
#ifdef DEBUG
		, m_name(name)
#endif
	{
	}

	virtual void *ALLOCATE(unsigned int size, char const *file, long line, char const *type, char const *subtype, char const *name)
	{
#ifdef DEBUG
		void *result = _physical_memory_malloc(m_memory_stage, m_name, size, FLAG(_physical_memory_minidump_bit), "e:\\h2v\\main\\source\\cache\\physical_memory_map.h", 177);
#else
		void *result = _physical_memory_malloc(_memory_stage_map_configuration, "physical memory", size, FLAG(_physical_memory_minidump_bit), "e:\\h2v\\main\\source\\cache\\physical_memory_map.h", 205);
#endif

		return result;
	}

	virtual void DEALLOCATE(void *pointer, char const *file, long line)
	{
		match_physical_memory_free("e:\\h2v\\main\\source\\cache\\physical_memory_map.h", 187, pointer);
	}

private:
	memory_stage m_memory_stage;
#ifdef DEBUG
	char const *m_name;
#endif
};

#endif // __PHYSICAL_MEMORY_MAP_H__
