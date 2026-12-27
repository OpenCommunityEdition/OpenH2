#ifndef __RASTERIZER_MAIN_H__
#define __RASTERIZER_MAIN_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

void rasterizer_initialize_for_new_map(void);
void rasterizer_dispose_from_old_map(void);
void rasterizer_initialize_for_new_structure_bsp(void);
void rasterizer_dispose_from_old_structure_bsp(void);
void rasterizer_frame_update(real dt);
bool rasterizer_is_fullscreen(void);
#ifdef TAG_BUILD
void rasterizer_flush_palettes_for_bsp_load(void);
#endif

/* ---------- globals */

extern real g_screen_distortion_distance;

#endif // __RASTERIZER_MAIN_H__
