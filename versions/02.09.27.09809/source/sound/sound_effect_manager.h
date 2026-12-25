#ifndef __SOUND_EFFECT_MANAGER_H__
#define __SOUND_EFFECT_MANAGER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

enum e_looping_sound_refresh_state;
struct s_sound_impulse_definition;
struct s_data_array;

/* ---------- prototypes */

void sound_effect_manager_refresh_from_loop(long loop_definition_index, long looping_sound_index, long controller_identifier, unsigned long playback_flags, e_looping_sound_refresh_state refresh_state);
void sound_effect_manager_loop_stopped(long loop_definition_index, long looping_sound_index, long controller_identifier);
void sound_effect_manager_loop_inaudible(long loop_definition_index, long looping_sound_index, long controller_identifier);
long sound_effect_manager_create_impulse(long sound_definition_index, s_sound_impulse_definition *in_out_impulse_definition);
long sound_effect_manager_create_manual(long playback_designator, real scale, unsigned long playback_flags);
void sound_effect_manager_set_scale_manual(long sound_effect_index, real scale);
void sound_effect_manager_stop_manual(long sound_effect_index);
void sound_effects_update(void);
bool sound_effect_manager_initialize(void);
void sound_effect_manager_dispose_from_old_map(void);
void sound_effect_manager_dispose(void);
void sound_effect_manager_stop_all(void);

/* ---------- globals */

extern s_data_array *g_sound_effect_data;

#endif // __SOUND_EFFECT_MANAGER_H__
