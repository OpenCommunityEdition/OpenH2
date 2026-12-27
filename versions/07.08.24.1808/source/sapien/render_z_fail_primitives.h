#ifndef __RENDER_Z_FAIL_PRIMITIVES_H__
#define __RENDER_Z_FAIL_PRIMITIVES_H__
#pragma once

/* ---------- headers */

#include "sapien/marker_renderer.h"

/* ---------- types */

struct bitmap_data;

/* Markers that stay visible, but fainter, behind other geometry. */
class z_fail_transparent_marker_renderer : public marker_renderer
{
public:
	z_fail_transparent_marker_renderer();

	virtual void render_handle(real_point3d const &position, real size, real maximum_size, real_argb_color const &color, bool solid) const;
	virtual void render_line(real_point3d const &point0, real_point3d const &point1, real_argb_color const &color) const;
	virtual void render_triangle(real_point3d const &point0, real_point3d const &point1, real_point3d const &point2, real_argb_color const &color) const;
};

/* ---------- prototypes */

void render_line_z_fail_transparent(real_point3d const &point0, real_point3d const &point1, real_argb_color const &color);
void render_quad_z_fail_transparent(bitmap_data *bitmap, real_point3d const &point0, real_point3d const &point1, real_point3d const &point2, real_point3d const &point3, real_argb_color const &color, real_argb_color const &line_color, long unknown7 = -4, long unknown8 = NONE);
void render_polygon_z_fail_transparent(real_point3d const *points, long point_count, real_argb_color const &color);

#endif // __RENDER_Z_FAIL_PRIMITIVES_H__
