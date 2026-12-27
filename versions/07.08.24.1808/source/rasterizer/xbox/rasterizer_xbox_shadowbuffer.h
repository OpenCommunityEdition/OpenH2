#ifndef __RASTERIZER_XBOX_SHADOWBUFFER_H__
#define __RASTERIZER_XBOX_SHADOWBUFFER_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct light_definition;
struct light_geometry;
struct light_state;
union real_rectangle2d;
union real_rectangle3d;

/* ---------- prototypes */

void rasterizer_shadowbuffer_begin(long light_index, light_state const *state, light_definition const *definition, light_geometry const *geometry);
void rasterizer_shadow_buffer_set_cinematic_shadow_projection(real_rectangle3d const *projected_bounds, real_rectangle2d const *frame_bounds);
void rasterizer_shadowbuffer_generation_begin(void);
void rasterizer_shadowbuffer_generation_end(void);
void rasterizer_shadowbuffer_application_begin(void);
void rasterizer_shadowbuffer_application_end(void);

#endif // __RASTERIZER_XBOX_SHADOWBUFFER_H__
