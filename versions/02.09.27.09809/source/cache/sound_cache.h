#ifndef __SOUND_CACHE_H__
#define __SOUND_CACHE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/static_arrays.h"
#include "sound/sound_definitions.h"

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

/* ---------- types */

/* Counts the references the sound code knows of, to compare them with those of the cache. */
class c_sound_cache_debugger
{
public:
	enum
	{
		k_number_of_reference_counts = 512
	};

	c_sound_cache_debugger();
	void add_reference(s_sound_permutation_chunk *permutation);
	void lock_sound(s_sound_permutation_chunk *permutation);
	void verify();

private:
	c_static_flags<k_number_of_reference_counts> m_referenced_sound_bit_vector;
	byte m_software_reference_counts[k_number_of_reference_counts];
	byte m_hardware_reference_counts[k_number_of_reference_counts];
};

/* ---------- prototypes */

void sound_cache_new(void);
void sound_cache_delete(void);
void sound_cache_open(void);
void sound_cache_flush(void);
void sound_cache_close(void);
void sound_cache_idle(void);
#ifdef TAG_BUILD
/* write_proc gets the samples as the Xbox wants them, for example to put them into a cache file. */
void sound_cache_sound_new(long tag_index, s_sound_permutation_chunk *sound, bool (*write_proc)(void *user_data, void *samples, long sample_size, s_sound_permutation_chunk *sound), void *user_data);
#endif
void sound_cache_sound_delete(s_sound_permutation_chunk *sound);
bool sound_cache_sound_loaded(s_sound_permutation_chunk *sound);
bool sound_cache_sound_add_reference(s_sound_permutation_chunk *sound);
long sound_cache_sound_get_owner_tag_index(s_sound_permutation_chunk *sound);
unsigned long _sound_cache_sound_request(long tag_index, s_sound_permutation_chunk *sound, unsigned long request_flags);
void sound_cache_sound_finished(s_sound_permutation_chunk *sound);
void *sound_cache_sound_hardware_lock(s_sound_permutation_chunk *sound);
void sound_cache_sound_hardware_unlock(s_sound_permutation_chunk *sound);
void sound_cache_debug_render(void);

inline unsigned long sound_cache_sound_request(long tag_index, s_sound_permutation_chunk *sound);
inline unsigned long sound_cache_sound_predict(long tag_index, s_sound_permutation_chunk *sound);

/* ---------- globals */

extern bool sound_cache_graph;
extern bool debug_sound_cache;
extern bool debug_sound_stabbed;
extern bool debug_sound_reference_counts;

/* ---------- inline code */

inline unsigned long sound_cache_sound_request(long tag_index, s_sound_permutation_chunk *sound)
{
	return _sound_cache_sound_request(tag_index, sound, FLAG(_sound_cache_request_load_bit));
}

inline unsigned long sound_cache_sound_predict(long tag_index, s_sound_permutation_chunk *sound)
{
	return _sound_cache_sound_request(tag_index, sound, FLAG(_sound_cache_request_predict_bit));
}

#endif // __SOUND_CACHE_H__
