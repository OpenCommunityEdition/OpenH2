#ifndef __CREATE_TOOL_OLD_MARKERS_H__
#define __CREATE_TOOL_OLD_MARKERS_H__
#pragma once

/* ---------- headers */

#include "math/real_math.h"
#include "sapien/marker_renderer.h"

/* ---------- constants */

/* what a marker of a selected object is made of: an object is moved with the center and the axes, and rotated with the planes */
enum
{
	_cursor_hit_center = 0,
	_cursor_hit_x_axis,
	_cursor_hit_y_axis,
	_cursor_hit_z_axis,
	_cursor_hit_xy_plane,
	_cursor_hit_yz_plane,
	_cursor_hit_xz_plane,
	_marker_world_yaw,
	NUMBER_OF_MARKERS
};

/* ---------- classes */

class default_marker_renderer : public marker_renderer
{
public:
	virtual void render_handle(real_point3d const &position, real size, real maximum_size, real_argb_color const &color, bool selected) const;
	virtual void render_line(real_point3d const &point0, real_point3d const &point1, real_argb_color const &color) const;
	virtual void render_triangle(real_point3d const &point0, real_point3d const &point1, real_point3d const &point2, real_argb_color const &color) const;
};

/* ---------- prototypes */

/* without a renderer, global_marker_renderer is used */
void render_marker_center(marker_renderer const *renderer, real_quaternion const *rotation, real_point3d const *world_pos, real_point3d const *center, real size, real_argb_color const *color, long selection_type, bool selected);
void render_marker_axis(marker_renderer const *renderer, real_quaternion const *rotation, real_point3d const *world_pos, real_point3d const *center, real size, real_argb_color const *color, long axis, bool selected);
void render_marker_plane(marker_renderer const *renderer, real_quaternion const *rotation, real_point3d const *world_pos, real_point3d const *center, real size, real_argb_color const *color, long plane, bool selected);
/* turned about the vertical axis only */
void render_marker_horizontal_plane(marker_renderer const *renderer, real_quaternion const *rotation, real_point3d const *world_pos, real_point3d const *center, real size, real_argb_color const *color, long plane, bool selected);

/* ---------- globals */

extern default_marker_renderer global_marker_renderer;

#endif // __CREATE_TOOL_OLD_MARKERS_H__
