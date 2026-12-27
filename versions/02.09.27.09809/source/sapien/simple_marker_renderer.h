#ifndef __SIMPLE_MARKER_RENDERER_H__
#define __SIMPLE_MARKER_RENDERER_H__
#pragma once

/* ---------- headers */

#include "math/color_math.h"
#include "math/real_math.h"

/* ---------- prototypes */

void render_debug_quad(real_point3d const *position, real_vector3d const *surface_normal, real_rgb_color const *rgb, bool selected, bool filled, real size);

/* Whether the ray meets a handle of the marker of an object. The type is one of the generic object pickers. */
bool simple_marker_hit_test(real_point3d const &position, real_quaternion const &orientation, real_point3d const &origin, real_vector3d const &direction, real radius, long type, bool ignore_marker_options, real_point3d *hit_point);
void render_simple_marker(real_point3d const &position, real_quaternion const &orientation, real scale, real_point3d const &camera_position, unsigned long marker_flags, long hilight_marker, bool selected, bool hilighted);

#endif // __SIMPLE_MARKER_RENDERER_H__
