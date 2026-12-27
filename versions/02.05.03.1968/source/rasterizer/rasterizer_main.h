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
bool rasterizer_is_initialized(void);
void rasterizer_frame_update(real dt);

#ifdef TAG_BUILD
long rasterizer_build_hack_palette(unsigned long *palette_data);
#endif

#endif // __RASTERIZER_MAIN_H__
