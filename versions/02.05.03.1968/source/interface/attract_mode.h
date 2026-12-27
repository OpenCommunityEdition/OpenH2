#ifndef __ATTRACT_MODE_H__
#define __ATTRACT_MODE_H__
#pragma once

/* ---------- constants */

enum
{
	_bink_attract1_movie = 0,
	_bink_attract2_movie,
	_bink_attract3_movie,
	NUMBER_OF_ATTRACT_MODE_MOVIES,

	_bink_intro_movie = NUMBER_OF_ATTRACT_MODE_MOVIES,
	_bink_outro_movie,
	NUMBER_OF_BINK_MOVIES
};

/* ---------- prototypes */

bool attract_mode_should_start(void);
void attract_mode_start(void);
void game_end_credits_start(void);
void attract_mode_reset_timer(void);
char *attract_mode_get_localized_movie_path(short movie);

#endif // __ATTRACT_MODE_H__
