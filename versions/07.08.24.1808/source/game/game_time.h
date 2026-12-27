#ifndef __GAME_TIME_H__
#define __GAME_TIME_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

long game_time_get(void);
real game_time_get_safe_in_seconds(void);
real game_tick_length(void);
real game_ticks_to_seconds(real ticks);
long game_seconds_to_ticks_round(real seconds);
real game_seconds_to_ticks_real(real seconds);
bool game_time_get_paused(void);
long game_tick_rate(void);
real game_time_get_speed(void);
real game_time_until_next_tick(void);
void game_time_set_paused(bool paused);
void game_time_set_speed(real speed);
void game_time_update(real world_dt, real *elapsed_game_dt, long *elapsed_game_ticks);
long game_seconds_integer_to_ticks(long seconds);
void game_time_initialize(void);
bool game_time_initialized(void);
void game_time_dispose(void);
void game_time_initialize_for_new_map(void);
void game_time_dispose_from_old_map(void);
void game_time_discard(long desired_ticks, long actual_ticks, real *elapsed_game_dt);
void game_time_advance(void);
void game_time_set_rate_scale(real rate_scale_initial, real rate_scale_final, real interpolation_seconds);

/* ---------- globals */

extern real debug_game_speed;
extern bool debug_game_time_lock;
extern bool debug_game_time_statistics;
extern bool debug_pause_game;

#endif // __GAME_TIME_H__
