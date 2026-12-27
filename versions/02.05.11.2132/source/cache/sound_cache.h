#ifndef __SOUND_CACHE_H__
#define __SOUND_CACHE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	_sound_cache_request_block_bit = 0,
	_sound_cache_request_load_bit,
	_sound_cache_request_add_reference_bit,
	_sound_cache_request_predict_bit,
	k_number_of_sound_cache_request_flags
};

enum
{
	_sound_cache_entry_loading_bit = 0,
	_sound_cache_entry_available_bit,
	_sound_cache_entry_added_reference_bit,
	k_number_of_sound_cache_entry_flags
};

/* ---------- forward declarations */

struct sound_permutation;

/* ---------- prototypes */

void sound_cache_new(void);
void sound_cache_delete(void);
void sound_cache_open(void);
void sound_cache_flush(void);
void sound_cache_close(void);
void sound_cache_idle(void);
void sound_cache_sound_new(long tag_index, sound_permutation *sound);
void sound_cache_sound_delete(sound_permutation *sound);
bool sound_cache_sound_loaded(sound_permutation *sound);
bool sound_cache_sound_add_reference(sound_permutation *sound);
unsigned long _sound_cache_sound_request(sound_permutation *sound, unsigned long request_flags);
void sound_cache_sound_finished(sound_permutation *sound);
void sound_cache_sound_hardware_lock(sound_permutation *sound);
void sound_cache_sound_hardware_unlock(sound_permutation *sound);
void sound_cache_debug_render(void);

/* ---------- globals */

extern bool display_sound_cache_usage;
extern bool debug_sound_cache;
extern bool debug_sound_reference_counts;

#endif // __SOUND_CACHE_H__
