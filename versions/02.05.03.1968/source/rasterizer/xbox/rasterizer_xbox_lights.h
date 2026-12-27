#ifndef __RASTERIZER_XBOX_LIGHTS_H__
#define __RASTERIZER_XBOX_LIGHTS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"

/* ---------- prototypes */

void rasterizer_light_submit(void);
void rasterizer_plasma_lights_update(real dt);

/* ---------- globals */

extern real_vector3d global_plasma_matrix[3];

#endif // __RASTERIZER_XBOX_LIGHTS_H__
