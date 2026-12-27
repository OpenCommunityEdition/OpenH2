#ifndef __GAME_TIME_H__
#define __GAME_TIME_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	MILLISECONDS_PER_SECOND = 1000,
	TICKS_PER_SECOND = 30,
	SECONDS_PER_MINUTE = 60,
	TICKS_PER_MINUTE = SECONDS_PER_MINUTE * TICKS_PER_SECOND
};

enum
{
	_game_connection_none = 0,
	_game_connection_local,
	_game_connection_network_client,
	_game_connection_network_server,
	_game_connection_film_playback,
	NUMBER_OF_GAME_CONNECTIONS
};

/* ---------- macros */

#define SECONDS_PER_TICK (1.0f / TICKS_PER_SECOND)

/* ---------- prototypes */

bool game_time_initialized(void);
void game_time_initialize(void);
void game_time_initialize_for_new_map(void);
void game_time_dispose_from_old_map(void);
void game_time_dispose(void);
void game_time_reset(void);
void game_time_start(long game_connection);
void game_time_end(void);
real game_time_update(real time_delta_sec);
long game_time_get(void);
short game_time_get_elapsed(void);
bool game_in_progress(void);
bool game_connection_is_networked(long game_connection);
long game_connection_get(void);
bool game_time_get_paused(void);
void game_time_set_paused(bool paused);
real game_time_get_speed(void);
void game_time_set_speed(real speed);

/* ---------- globals */

extern bool debug_pause_game;
extern bool debug_pause_game_active;

#endif // __GAME_TIME_H__
