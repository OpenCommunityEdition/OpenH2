#ifndef __LOOPING_SOUND_MANAGER_H__
#define __LOOPING_SOUND_MANAGER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

class c_looping_sound_controller;
struct loop_impulse_sound_tracking_data;
struct looping_sound_datum;
struct s_data_array;
struct sound_source;

/* ---------- prototypes */

c_looping_sound_controller *get_looping_controller(looping_sound_datum *datum, long controller_identifier);
c_looping_sound_controller *looping_sound_controller_get(long controller_index);
bool looping_sound_initialize(void);
void looping_sound_dispose_from_old_map(void);
void looping_sound_dispose(void);
void sound_refresh_looping_controller(long controller_identifier, sound_source const *source);
bool sound_refresh_looping(long definition_index, unsigned long playback_flags, long identifier, long controller_identifier, sound_source *source, short refresh_state, bool alternate, real force_stop_time);
void looping_sound_stop(long looping_sound_index, long loop_track_index, long sound_index);
void process_looping_sounds(void);
bool track_loop_impulse_sound(long looping_sound_index, loop_impulse_sound_tracking_data const *track_data, sound_source *source);
void update_channel_for_looping_sound(short channel_index, real fade);

/* ---------- globals */

extern s_data_array *g_looping_sound_data;
extern s_data_array *g_looping_sound_controller_data;

#endif // __LOOPING_SOUND_MANAGER_H__
