#ifndef __RASTERIZER_XBOX_LENS_FLARES_H__
#define __RASTERIZER_XBOX_LENS_FLARES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

union real_point3d;

/* ---------- prototypes */

void rasterizer_sun_glow_draw(long lens_flare_index, real_point3d const *point);

#endif // __RASTERIZER_XBOX_LENS_FLARES_H__
