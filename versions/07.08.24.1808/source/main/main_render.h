#ifndef __MAIN_RENDER_H__
#define __MAIN_RENDER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

/* The names are those of Halo 3, which has one more value in the middle. */
enum e_main_pregame_frame
{
	_main_pregame_frame_none = 0,
	_main_pregame_frame_normal,
	_main_pregame_frame_loading_debug,
	_main_pregame_frame_crash_uploading,
	_main_pregame_frame_crash_done,
	_main_pregame_frame_upload,
	k_main_pregame_frame_count
};

/* ---------- prototypes */

void main_render(void);
void main_render_start_blocking_frame(void);
void main_render_blocking_load(real progress);
void main_render_start_blocking_frame(void);
void main_render_pregame(e_main_pregame_frame pregame_frame_type, char const *text);

/* ---------- globals */

extern bool debug_render_freeze;
extern bool debug_render_horizontal_splitscreen;
extern bool debug_force_all_player_views_to_default_player;

#endif // __MAIN_RENDER_H__
