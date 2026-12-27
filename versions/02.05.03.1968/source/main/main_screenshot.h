#ifndef __MAIN_SCREENSHOT_H__
#define __MAIN_SCREENSHOT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct render_window;

/* ---------- prototypes */

bool screenshot_render(render_window *window);
void screenshot_single(char const *name);
void screenshot_multiple(short screen_size_multiple, char const *name);
bool screenshot_in_progress(void);
bool screenshot_multiple_page_in_progress(void);
void movie_record(short frame_rate, long seconds_to_record, short size_multiple);
void movie_stop(void);
bool movie_recording(void);
real movie_recording_timestep(void);

#endif // __MAIN_SCREENSHOT_H__
