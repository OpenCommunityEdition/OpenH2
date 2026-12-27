#ifndef __RASTERIZER_LOADING_H__
#define __RASTERIZER_LOADING_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

void rasterizer_loading_initialize(bool fade_to_white);
void rasterizer_loading_dispose(void);
void rasterizer_loading_finish(void);
bool rasterizer_loading_screen_active(void);
bool rasterizer_loading_in_loading_thread(void);

/* ---------- globals */

extern void *g_rasterizer_loading_thread;

#endif // __RASTERIZER_LOADING_H__
