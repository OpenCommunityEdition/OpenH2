#ifndef __RASTERIZER_XBOX_MOTION_SENSOR_H__
#define __RASTERIZER_XBOX_MOTION_SENSOR_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

union real_point2d;
union real_rgb_color;

/* ---------- prototypes */

void rasterizer_hud_motion_sensor_blip_begin(void);
void rasterizer_hud_motion_sensor_blip_draw(real_point2d const *blip_position, real fade, real radius, real_rgb_color const *blip_color, bool custom);
void rasterizer_hud_motion_sensor_blip_end(real_point2d const *center_point, real theta);

#endif // __RASTERIZER_XBOX_MOTION_SENSOR_H__
