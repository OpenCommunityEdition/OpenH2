#ifndef __RECORDED_ANIMATIONS_H__
#define __RECORDED_ANIMATIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct recorded_animation_definition;

/* ---------- prototypes */

void recorded_animations_initialize(void);
void recorded_animations_dispose(void);
void recorded_animations_initialize_for_new_map(void);
void recorded_animations_dispose_from_old_map(void);
void recorded_animations_clear_debug_storage(long game_state_proc_flags);
void recorded_animation_kill(long unit_index);
bool recorded_animation_play(long unit_index, short animation_index);
bool recorded_animation_play_and_delete(long unit_index, short animation_index);
bool recorded_animation_play_and_hover(long vehicle_index, short animation_index);
long recorded_animation_get_time_left_for_scripting(long unit_index);
void recorded_animations_update(void);
void recorded_animation_verify(recorded_animation_definition const *recording);
bool recorded_animation_controlling_unit(long unit_index);
void render_debug_recording(void);

/* ---------- globals */

extern bool debug_recording;
extern short debug_recording_newlines;

#endif // __RECORDED_ANIMATIONS_H__
