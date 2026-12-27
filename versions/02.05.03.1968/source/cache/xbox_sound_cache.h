#ifndef __XBOX_SOUND_CACHE_H__
#define __XBOX_SOUND_CACHE_H__
#pragma once

/* ---------- forward declarations */

struct sound_permutation;

/* ---------- prototypes */

char const *sound_cache_get_sound_cache_packet_name(char *buffer, long block_index);

#endif // __XBOX_SOUND_CACHE_H__
