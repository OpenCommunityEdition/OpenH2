#ifndef __SIMPLE_MARKER_RENDERER_H__
#define __SIMPLE_MARKER_RENDERER_H__
#pragma once

/* ---------- headers */

#include "math/color_math.h"
#include "math/real_math_types.h"

/* ---------- prototypes */

void render_debug_quad(real_point3d const *position, real_rgb_color const *rgb, bool selected, bool filled, real size);
void render_simple_marker(real_point3d const &position, real_quaternion const &orientation, real scale, real_point3d const &camera_position, unsigned long marker_flags, long hilight_marker, bool selected, bool hilighted);

#endif // __SIMPLE_MARKER_RENDERER_H__
