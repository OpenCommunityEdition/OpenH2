#ifndef __RASTERIZER_XBOX_SCREEN_EFFECT_H__
#define __RASTERIZER_XBOX_SCREEN_EFFECT_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct rasterizer_screen_effect_parameters;

/* ---------- prototypes */

void rasterizer_screen_effect(rasterizer_screen_effect_parameters const *parameters);
void rasterizer_screen_flash(void);

#endif // __RASTERIZER_XBOX_SCREEN_EFFECT_H__
