#ifndef __RASTERIZER_XBOX_LENS_FLARES_H__
#define __RASTERIZER_XBOX_LENS_FLARES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct rasterizer_lens_flare_submit_parameters;

/* ---------- prototypes */

void rasterizer_sun_glow_draw(rasterizer_lens_flare_submit_parameters const *flare);

#endif // __RASTERIZER_XBOX_LENS_FLARES_H__
