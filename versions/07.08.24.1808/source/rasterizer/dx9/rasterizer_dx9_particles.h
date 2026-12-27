#ifndef __RASTERIZER_DX9_PARTICLES_H__
#define __RASTERIZER_DX9_PARTICLES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

bool rasterizer_particles_initialize(void);
void rasterizer_particles_frame_end(void);
void rasterizer_particles_dispose(void);

#endif // __RASTERIZER_DX9_PARTICLES_H__
