#ifndef __RASTERIZER_SKY_H__
#define __RASTERIZER_SKY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct real_matrix4x3;

/* ---------- prototypes */

#ifdef _XBOX
void rasterizer_sky_draw(long render_model_index, real_matrix4x3 const *node_matrices);
#else
inline void rasterizer_sky_draw(long render_model_index, real_matrix4x3 const *node_matrices)
{
}
#endif

#endif // __RASTERIZER_SKY_H__
