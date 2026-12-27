#ifndef __RASTERIZER_XBOX_WATER_H__
#define __RASTERIZER_XBOX_WATER_H__
#pragma once

/* ---------- types */

struct shader;
struct transparent_geometry_group;

/* ---------- prototypes */

void rasterizer_water_set_visibility_for_frame(bool visibility);
void rasterizer_water_set_visibility_for_window(bool visibility);
bool rasterizer_water_get_visibility_for_window(void);
void rasterizer_water_build_bumpmap(shader const *shader);
void rasterizer_water_draw(transparent_geometry_group const *group);

#endif // __RASTERIZER_XBOX_WATER_H__
