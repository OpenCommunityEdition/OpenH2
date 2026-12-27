#ifndef __STEREO_SYSTEM_H__
#define __STEREO_SYSTEM_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- types */

struct stereo_system_definition
{
	long unused;
};

/* ---------- prototypes */

/* Of this widget only the tag group and empty functions are left in the Windows programs, and nothing calls them. No map names
	them: the names and parameters follow the other widgets, and what the last ones did is a guess from the values they return. */

void stereo_system_initialize(void);
void stereo_system_initialize_for_new_map(void);
void stereo_system_dispose_from_old_map(void);
void stereo_system_dispose(void);
long stereo_system_new(long stereo_system_definition_index, long object_index);
void stereo_system_delete(long stereo_system_index);
void stereo_system_render(long object_index, long stereo_system_index);
void stereo_system_update(real dt);
bool stereo_system_is_playing(void);
wchar_t const *stereo_system_get_soundtrack_name(void);
wchar_t const *stereo_system_get_song_name(void);
long stereo_system_get_song_index(void);
real stereo_system_get_volume(void);
void stereo_system_set_volume(real volume);
void stereo_system_increase_volume(void);
void stereo_system_decrease_volume(void);
void stereo_system_play(void);
void stereo_system_pause(void);
void stereo_system_resume(void);
void stereo_system_stop(void);
void stereo_system_next_song(void);
void stereo_system_previous_song(void);
void stereo_system_next_soundtrack(void);
void stereo_system_previous_soundtrack(void);
void stereo_system_random_song(void);
void stereo_system_reset(void);

#endif // __STEREO_SYSTEM_H__
