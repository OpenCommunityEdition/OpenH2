#ifndef __LOADING_H__
#define __LOADING_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum level_loading_options
{
	_level_loading_precache = 0,
	_level_loading_blocking
};

/* ---------- prototypes */

bool main_load_map(char const *map_name, level_loading_options loading_options);
void rasterizer_progress_bar_begin(bool in_game);
void rasterizer_progress_bar_end(void);
bool main_blocking_load_in_progress(real *progress);
void main_tag_load_begin(long game_mode, char const *map_name);
void main_tag_load_end(void);

#endif // __LOADING_H__
