#ifndef __RASTERIZER_XBOX_FOG_H__
#define __RASTERIZER_XBOX_FOG_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct s_render_fog;
union real_point3d;
union real_vector3d;

/* ---------- prototypes */

void rasterizer_ui_progress_start(real duration);
void rasterizer_ui_progress_stop(void);
void rasterizer_ui_progress_start_track(real const *progress_fraction_addr);
bool rasterizer_ui_progress_running(void);
void rasterizer_fog_scene_begin(s_render_fog const *fog, real_point3d const *camera_position, real_vector3d const *camera_forward);

#endif // __RASTERIZER_XBOX_FOG_H__
