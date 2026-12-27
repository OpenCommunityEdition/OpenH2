/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/sound_cache.h"
#include "sound/sound_definitions.h"

/* ---------- globals */

bool display_sound_cache_usage = false;
bool debug_sound_cache = false;
bool debug_sound_reference_counts = false;

/* ---------- code */

void sound_cache_new(void)
{
}

void sound_cache_delete(void)
{
}

void sound_cache_idle(void)
{
}

void sound_cache_sound_new(long tag_index, sound_permutation *sound)
{
	sound->cache_block_index = NONE;
	sound->cache_base_address = NULL;
	sound->cache_tag_index = tag_index;
}

void sound_cache_sound_delete(sound_permutation *sound)
{
}

bool sound_cache_sound_loaded(sound_permutation *sound)
{
	return false;
}

bool sound_cache_sound_add_reference(sound_permutation *sound)
{
	return false;
}

unsigned long _sound_cache_sound_request(sound_permutation *sound, unsigned long request_flags)
{
	return 0;
}

void sound_cache_sound_finished(sound_permutation *sound)
{
}

void sound_cache_open(void)
{
}

void sound_cache_close(void)
{
}

void sound_cache_debug_render(void)
{
}

void sound_cache_flush(void)
{
}
