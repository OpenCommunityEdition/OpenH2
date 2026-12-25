#ifndef __SOUND_VOICE_MANAGER_H__
#define __SOUND_VOICE_MANAGER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct s_sound_preferences;
struct sound_datum;
struct s_data_array;

/* ---------- prototypes */

bool sound_voice_manager_initialize(s_sound_preferences const *preferences);
void sound_voice_manager_initialize_for_new_structure_bsp(void);
void sound_voice_manager_dispose_from_old_map(void);
void sound_voice_manager_dispose(void);
long sound_voice_manager_find_or_create_voice(sound_datum const *sound);
short sound_voice_manager_get_hardware_voice(long voice_index);
bool sound_voice_manager_update_voice(long voice_index, sound_datum const *sound, bool *out_first_time);
void sound_voice_manager_release_voice(long voice_index);

/* ---------- globals */

extern s_data_array *g_voice_data;

#endif // __SOUND_VOICE_MANAGER_H__
