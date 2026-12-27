#ifndef __ATTRACT_MODE_H__
#define __ATTRACT_MODE_H__
#pragma once

/* ---------- headers */

#include "memory/static_arrays.h"

/* ---------- constants */

enum e_movie_type
{
	k_no_movie = NONE,
	_bink_attract_movie = 0,
	_bink_intro_movie,
	_bink_outro_movie,
	k_bink_movie_count
};

/* ---------- prototypes */

bool attract_mode_get_built_in_movie_path(e_movie_type movie, c_static_string<256> *out_fullpath);
bool attract_mode_get_movie_path(char const *movie_name, c_static_string<256> *out_fullpath);
void attract_mode_reset_timer(void);
void attract_mode_start();
void attract_mode_set_countdown_length(long countdown_length);
bool attract_mode_should_start();
bool attract_mode_should_music_be_playing();

#endif // __ATTRACT_MODE_H__
