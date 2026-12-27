#ifndef __RASTERIZER_DYNAMIC_SCREEN_GEOMETRY_H__
#define __RASTERIZER_DYNAMIC_SCREEN_GEOMETRY_H__
#pragma once

/* ---------- headers */

#include "rasterizer/rasterizer.h"

/* ---------- prototypes */

void rasterizer_psuedo_dynamic_screen_quad_draw(rasterizer_dynamic_screen_geometry_parameters const *parameters, dynamic_screen_vertex *vertices);

#endif // __RASTERIZER_DYNAMIC_SCREEN_GEOMETRY_H__
