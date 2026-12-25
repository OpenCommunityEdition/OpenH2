#ifndef __LOOPING_SOUND_MANAGER_H__
#define __LOOPING_SOUND_MANAGER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

enum e_looping_sound_refresh_state;
struct real_decibel;
struct s_sound_output_parameters;
struct s_sound_source;
struct s_data_array;

/* ---------- prototypes */

bool looping_sound_initialize(void);
void looping_sound_initialize_for_new_structure_bsp(void);
void looping_sound_dispose_from_old_map(void);
void looping_sound_dispose(void);
void looping_sound_manager_reset(void);
bool sound_refresh_looping(long definition_index, unsigned long playback_flags, long identifier, long controller_identifier, s_sound_source const *in_source, e_looping_sound_refresh_state refresh_state, unsigned long loop_flags, real force_stop_time);
void process_looping_sounds(bool game_sound_updated_this_frame);
void update_channel_for_looping_sound(short channel_index, real_decibel fade_db, s_sound_output_parameters const *channel_output_parameters);
void looping_sound_render_debug(void);

/* ---------- globals */

extern s_data_array *g_looping_sound_data;

#endif // __LOOPING_SOUND_MANAGER_H__
