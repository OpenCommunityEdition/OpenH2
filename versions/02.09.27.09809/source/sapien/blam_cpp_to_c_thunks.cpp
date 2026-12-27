/* ---------- headers */

#include "stdafx.h"
#include "sapien/blam_cpp_to_c_thunks.h"

#include "math/random_math.h"
#include "render/render_cameras.h"

/* ---------- prototypes */

/* The object has copies of these inline functions that nothing in it calls; how they were asked for is a guess. */
extern unsigned short _random(unsigned long *seed, char const *purpose, char const *source_file, unsigned long source_line);
extern bool _random_boolean(unsigned long *seed, char const *purpose, char const *source_file, unsigned long source_line);
extern short _random_range(unsigned long *seed, char const *purpose, char const *source_file, unsigned long source_line, short lower_bound, short upper_bound);

/* ---------- globals */

extern render_camera editor_render_camera;
extern render_projection editor_render_projection;

/* ---------- code */

SIZE get_render_screen_dimensions()
{
	SIZE dimensions;

	dimensions.cx = editor_render_camera.viewport_bounds.x1 - editor_render_camera.viewport_bounds.x0;
	dimensions.cy = editor_render_camera.viewport_bounds.y1 - editor_render_camera.viewport_bounds.y0;

	return dimensions;
}

bool render_transform_point(real_point2d const *dimensions, real_point3d const *point, real_point2d *result)
{
	bool visible = render_camera_world_to_screen(&editor_render_camera, &editor_render_projection, point, result);
	real_point2d screen_point;

	screen_point.x = (result->x - editor_render_camera.viewport_bounds.x0) / (editor_render_camera.viewport_bounds.x1 - editor_render_camera.viewport_bounds.x0);
	screen_point.y = (result->y - editor_render_camera.viewport_bounds.y0) / (editor_render_camera.viewport_bounds.y1 - editor_render_camera.viewport_bounds.y0);
	result->x = screen_point.x * dimensions->x;
	result->y = screen_point.y * dimensions->y;

	return visible;
}

void hack_vectors_interpolate(real_vector3d const *a, real_vector3d const *b, real t, real_vector3d *result)
{
	vectors_interpolate(a, b, t, result);
}
