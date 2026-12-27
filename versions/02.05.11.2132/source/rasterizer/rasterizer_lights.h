#ifndef __RASTERIZER_LIGHTS_H__
#define __RASTERIZER_LIGHTS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct light_definition;
struct light_geometry;
struct light_state;

/* ---------- prototypes */

void rasterizer_lights_begin(void);
void rasterizer_lights_end(void);
bool rasterizer_light_visible(long light_index, light_state const *state, light_definition const *definition, light_geometry const *geometry);
void rasterizer_light_begin(long light_index, light_state const *state, light_definition const *light_definition, light_geometry const *geometry, real shadow_extrusion);
void rasterizer_light_end(void);

#endif // __RASTERIZER_LIGHTS_H__
