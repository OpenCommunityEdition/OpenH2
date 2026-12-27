#ifndef __MAIN_SCREENSHOT_H__
#define __MAIN_SCREENSHOT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct render_camera;
struct render_window;

/* ---------- prototypes */

/* The tools of 2007 take no screenshots: the functions that do nothing are inline. */
void dump_camera_to_file(char const *name, render_camera const *camera);
bool screenshot_render(render_window *window);
#ifdef TAG_BUILD
/* static: debug_keys.cpp and hs_function.cpp have a copy each. Whether the others are, too, does not show: each has one caller. */
static inline void screenshot_single(char const *name) {}
inline void screenshot_jittered(short size_multiple, char const *name) {}
inline void screenshot_multiple(short screen_size_multiple, char const *name) {}
inline void screenshot_cubemap(char const *name) {}
#else
void screenshot_single(char const *name);
void screenshot_player(char const *name);
void screenshot_jittered(short size_multiple, char const *name);
void screenshot_multiple(short screen_size_multiple, char const *name);
void screenshot_cubemap(char const *name);
#endif
bool screenshot_in_progress(void);
bool screenshot_disable_hud(void);
bool screenshot_multiple_page_in_progress(void);
real screenshot_mipmap_lod_bias(void);
#ifdef TAG_BUILD
inline void movie_record_distributed(short frame_rate, long seconds_to_record, short movie_screen_size_multiple, long mod_count, long mod_index) {}
inline void movie_record(short frame_rate, long seconds_to_record, short size_multiple) {}
inline void movie_stop(void) {}
/* static: main_time, game_time and game_sound each have a copy of it */
static inline bool movie_recording(void) { return false; }
inline real movie_recording_timestep(void) { return 0.0f; }
#else
void movie_record_distributed(short frame_rate, long seconds_to_record, short movie_screen_size_multiple, long mod_count, long mod_index);
void movie_record(short frame_rate, long seconds_to_record, short size_multiple);
void movie_stop(void);
bool movie_recording(void);
real movie_recording_timestep(void);
#endif
void screenshot_single_webmap(char const *name);

#endif // __MAIN_SCREENSHOT_H__
