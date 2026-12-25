#ifndef __LOADING_H__
#define __LOADING_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum e_map_load_type
{
	_map_load_type_precache = 0,
	_map_load_type_pending,
	_map_load_type_immediate
};

enum e_map_load_status
{
	_map_load_status_none = 0,
	_map_load_status_loading,
	_map_load_status_loaded,
	_map_load_status_failed_to_load
};

/* ---------- prototypes */

void main_loading_initialize(void);
void main_loading_idle(void);
void main_loading_dispose(void);
bool main_load_map(char const *map_name, e_map_load_type map_load_type);
e_map_load_status main_load_map_status(char const *map_name);
bool main_blocking_load_in_progress(real *progress);
void main_tag_load_begin(long game_mode, long structure_bsp_index, char const *map_or_bsp_name);
void main_tag_load_end(void);
bool main_loading_is_idle(void);
bool main_load_next_map_loading(void);

/* ---------- globals */

extern bool disable_progress_screen;

#endif // __LOADING_H__
