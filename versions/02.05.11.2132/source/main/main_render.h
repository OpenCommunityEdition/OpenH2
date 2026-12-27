#ifndef __MAIN_RENDER_H__
#define __MAIN_RENDER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct render_camera;

/* ---------- constants */

enum
{
	_main_blank_frame_normal = 0,
	_main_blank_frame_crash,
	NUMBER_OF_MAIN_BLANK_FRAME_TYPES
};

/* ---------- prototypes */

void main_render(real game_seconds_elapsed);
void main_render_blank_frame(long blank_frame_type, char const *text, long first_line, long line_count);
void main_render_pregame(void);
void main_render_game(real game_seconds_elapsed);
render_camera const *main_render_get_camera(void);

/* ---------- globals */

extern bool debug_render_freeze;
extern bool debug_force_all_player_views_to_default_player;

#endif // __MAIN_RENDER_H__
