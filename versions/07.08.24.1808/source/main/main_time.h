#ifndef __MAIN_TIME_H__
#define __MAIN_TIME_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

void main_time_initialize(void);
real main_time_update(bool fixed_time_step, real fixed_seconds_elapsed);
long main_time_get_elapsed_ticks(void);
void main_time_advance(long milliseconds);
__int64 main_time_get_absolute(void);
long main_time_get_absolute_rate(void);
long main_time_get_native_tick_rate(void);
long main_time_get_tick_limit_factor(void);
void main_time_throttle(void);
void main_time_frame_rate_display(void);
void main_time_frame_rate_debug(void);
long main_time_get_vblank_rate(void);
void main_time_reset(void);
bool main_time_was_reset(void);
void main_time_clear_reset(void);
bool main_time_is_throttled(void);
void main_time_set_always_throttled(bool always_throttled);
void main_time_set_temporary_throttle(bool throttle);
void main_time_remove_temporary_throttle(void);

/* ---------- globals */

extern real last_framerate_time;
extern bool debug_frame_rate;
extern bool display_framerate;
extern bool display_frame_deltas;
extern bool debug_disable_frame_rate_throttle;
extern bool debug_frame_rate_based_on_system_time;
extern bool debug_frame_rate_stabilization;
extern bool enable_time_profiling;

#endif // __MAIN_TIME_H__
