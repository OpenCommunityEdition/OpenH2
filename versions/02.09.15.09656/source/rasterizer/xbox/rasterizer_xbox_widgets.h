#ifndef __RASTERIZER_XBOX_WIDGETS_H__
#define __RASTERIZER_XBOX_WIDGETS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

union real_point3d;
union real_vector2d;
union real_vector4d;

/* ---------- prototypes */

bool rasterizer_widget_project_billboard(real_point3d const *point, real radius, real_vector4d *projected_center, real_vector2d *projected_axes);
void rasterizer_widget_draw_sprite3d_rotated(real_point3d const *point, real radius_x, real radius_y, real cos_theta, real sin_theta, unsigned long color);
void rasterizer_widget_draw_sprite3d_rotated2(real_point3d const *point, real depth, real radius_x, real radius_y, real cos_theta, real sin_theta, unsigned long color);

#endif // __RASTERIZER_XBOX_WIDGETS_H__
