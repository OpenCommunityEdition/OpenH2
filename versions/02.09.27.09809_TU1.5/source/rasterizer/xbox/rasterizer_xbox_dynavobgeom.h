#ifndef __RASTERIZER_XBOX_DYNAVOBGEOM_H__
#define __RASTERIZER_XBOX_DYNAVOBGEOM_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct shader;

/* ---------- prototypes */

void rasterizer_submit_legacy_shader(shader const *shader, long bitmap_group_index, long bitmap_index, unsigned long geometry_flags, short sort_layer);

#endif // __RASTERIZER_XBOX_DYNAVOBGEOM_H__
