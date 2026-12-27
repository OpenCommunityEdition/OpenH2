#ifndef __MAIN_SCREENSHOT_H__
#define __MAIN_SCREENSHOT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct render_camera;
struct render_window;

/* ---------- prototypes */

void dump_camera_to_file(char const *name, render_camera const *camera);
bool screenshot_render(render_window *window);
void screenshot_single(char const *name);
void screenshot_jittered(short size_multiple, char const *name);
void screenshot_multiple(short screen_size_multiple, char const *name);
void screenshot_cubemap(char const *name);
bool screenshot_in_progress(void);
bool screenshot_disable_hud(void);
bool screenshot_multiple_page_in_progress(void);
real screenshot_mipmap_lod_bias(void);
void movie_record_distributed(short frame_rate, long seconds_to_record, short movie_screen_size_multiple, long mod_count, long mod_index);
void movie_record(short frame_rate, long seconds_to_record, short size_multiple);
void movie_stop(void);
bool movie_recording(void);
real movie_recording_timestep(void);
void screenshot_single_webmap(char const *name);

#endif // __MAIN_SCREENSHOT_H__
