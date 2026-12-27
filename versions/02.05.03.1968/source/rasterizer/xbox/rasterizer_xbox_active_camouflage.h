#ifndef __RASTERIZER_XBOX_ACTIVE_CAMOUFLAGE_H__
#define __RASTERIZER_XBOX_ACTIVE_CAMOUFLAGE_H__
#pragma once

/* ---------- types */

struct transparent_geometry_group;

/* ---------- prototypes */

void rasterizer_active_camouflage_set_visibility(bool visibility);
void rasterizer_active_camouflage_cache_primary_render_target(void);
void rasterizer_active_camouflage_draw(transparent_geometry_group const *group);

#endif // __RASTERIZER_XBOX_ACTIVE_CAMOUFLAGE_H__
