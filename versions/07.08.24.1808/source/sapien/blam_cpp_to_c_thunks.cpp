/* ---------- headers */

#include "stdafx.h"
#include "sapien/blam_cpp_to_c_thunks.h"

#include "math/random_math.h"
#include "render/render_cameras.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\blam_cpp_to_c_thunks.cpp"

/* ---------- globals */

extern render_camera editor_render_camera;
extern render_projection editor_render_projection;

/* ---------- code */

SIZE get_render_screen_dimensions()
{
	SIZE screen;

	screen.cx = editor_render_camera.viewport_bounds.x1 - editor_render_camera.viewport_bounds.x0;
	screen.cy = editor_render_camera.viewport_bounds.y1 - editor_render_camera.viewport_bounds.y0;

	return screen;
}

bool render_transform_point(real_point2d const *dimensions, real_point3d const *point, real_point2d *result)
{
	real_point2d normalized_screen_pos;
	bool visible = render_camera_world_to_screen(&editor_render_camera, &editor_render_projection, point, result);

	normalized_screen_pos.x = (result->x - editor_render_camera.viewport_bounds.x0) / (editor_render_camera.viewport_bounds.x1 - editor_render_camera.viewport_bounds.x0);
	normalized_screen_pos.y = (result->y - editor_render_camera.viewport_bounds.y0) / (editor_render_camera.viewport_bounds.y1 - editor_render_camera.viewport_bounds.y0);
	result->x = normalized_screen_pos.x * dimensions->x;
	result->y = normalized_screen_pos.y * dimensions->y;

	return visible;
}

bool hack_fast_vector_intersects_sphere(real_point3d const *point, real_vector3d const *vector, real_point3d const *center, real radius)
{
	return fast_vector_intersects_sphere(point, vector, center, radius) == TRUE;
}

bool hack_random_boolean()
{
	match_line_base(52);

	return _random_boolean(get_local_random_seed_address(), NULL, THIS_FILE, __LINE__Var + 1) == TRUE;
}

unsigned short hack_random()
{
	match_line_base(57);

	return _random(get_local_random_seed_address(), NULL, THIS_FILE, __LINE__Var + 1);
}

short hack_random_range(short lower_bound, short upper_bound)
{
	match_line_base(62);

	return _random_range(get_local_random_seed_address(), NULL, THIS_FILE, __LINE__Var + 1, lower_bound, upper_bound);
}

void hack_vectors_interpolate(real_vector3d const *a, real_vector3d const *b, real t, real_vector3d *result)
{
	vectors_interpolate(a, b, t, result);
}

void hack_normals_interpolate(real_vector3d const *a, real_vector3d const *b, real t, real_vector3d *result)
{
	normals_interpolate(a, b, t, result);
}
