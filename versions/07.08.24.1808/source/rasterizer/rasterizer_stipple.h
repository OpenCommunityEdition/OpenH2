#ifndef __RASTERIZER_STIPPLE_H__
#define __RASTERIZER_STIPPLE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

void rasterizer_stipple_initialize(void);
unsigned long const *rasterizer_get_stipple_pattern(real stipple_value);

#endif // __RASTERIZER_STIPPLE_H__
