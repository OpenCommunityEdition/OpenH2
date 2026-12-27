#ifndef __MARKER_RENDERER_H__
#define __MARKER_RENDERER_H__
#pragma once

/* ---------- headers */

#include "math/color_math.h"
#include "math/real_math_types.h"

/* ---------- forward declarations */

union real_argb_color;

/* ---------- types */

/* Draws the parts of the markers with which objects are moved and turned. */
class marker_renderer
{
public:
	virtual void render_handle(real_point3d const &position, real size, real maximum_size, real_argb_color const &color, bool solid) const = 0;
	virtual void render_line(real_point3d const &point0, real_point3d const &point1, real_argb_color const &color) const = 0;
	virtual void render_triangle(real_point3d const &point0, real_point3d const &point1, real_point3d const &point2, real_argb_color const &color) const = 0;
};

#endif // __MARKER_RENDERER_H__
