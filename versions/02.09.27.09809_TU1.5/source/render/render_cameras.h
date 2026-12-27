#ifndef __RENDER_CAMERAS_H__
#define __RENDER_CAMERAS_H__
#pragma once

/* ---------- headers */

#include "math/integer_math.h"
#include "math/real_math.h"

/* ---------- constants */

enum e_player_window_arrangement
{
	_player_window_arrangement_single = 0,
	_player_window_arrangement_vertical,
	_player_window_arrangement_horizontal
};

/* ---------- types */

struct render_camera
{
	real_point3d position;
	real_vector3d forward;
	real_vector3d up;
	bool mirrored;
	real vertical_field_of_view;
	real field_of_view_scale;
	rectangle2d viewport_bounds;
	rectangle2d window_bounds;
	real z_near;
	real z_far;
	real_plane3d mirror_plane;
	bool enlarge_view;
	real_point2d enlarge_center;
	real enlarge_size;
	bool jitter_view;
	real_vector2d jitter_offset;
};

struct render_projection
{
	real_matrix4x3 world_to_view;
	real_matrix4x3 view_to_world;
	real_rectangle2d projection_bounds;
	real projection_matrix[4][4];
	real_vector2d world_to_screen_size;
};

struct render_view_parameters
{
	real_rectangle2d frustum_bounds;
	real_vector2d viewport_size;
	real_vector2d projection_scale;
	real_vector2d projection_offset;
	real_vector2d projection_coefficients;
	real_rectangle2d projection_bounds;
};

struct render_mirror
{
	real_plane3d plane;
	real index_of_refraction;
	real depth;
	short cluster_index;
};

/* ---------- forward declarations */

struct s_observer_result;

/* ---------- prototypes */

void render_view_compute_arrangement(long view_count, long arrangement, point2d *out_view_array_size);
void render_view_compute_placement(long view_index, long view_count, long arrangement, point2d const *view_array_size, point2d *out_view_location, point2d *out_view_size);
void render_view_compute_bounds(point2d const *view_array_size, point2d const *view_location, point2d const *view_size, rectangle2d *out_viewport_bounds, rectangle2d *out_window_bounds);
void render_view_compute_fullscreen_bounds(rectangle2d *viewport_bounds, rectangle2d *window_bounds);
void render_camera_build(render_camera *camera, s_observer_result const *observer, point2d const *view_size, point2d const *view_array_size);
void render_camera_mirror(render_camera const *camera, render_mirror const *mirror, render_camera *result);
bool render_camera_build_viewport_frustum_bounds(render_camera const *camera, real_rectangle2d *frustum_bounds);
bool render_camera_build_clipped_frustum_bounds(render_camera const *camera, real_rectangle2d const *clip, real_rectangle2d *frustum_bounds);
void render_camera_build_view_parameters(render_camera const *camera, real_rectangle2d const *frustum_bounds, render_view_parameters *parameters);
void render_camera_build_projection(render_camera const *camera, real_rectangle2d const *frustum_bounds, render_projection *projection);
real render_projection_sphere_diameter_in_pixels(render_projection const *projection, real_point3d const *point, real radius);
real render_projection_cube_fraction(render_projection const *projection, real_rectangle3d const *bounds);
void render_camera_world_sphere_to_screen_extents(render_camera const *camera, render_projection const *projection, real_point3d const *world_center, real world_radius, real_rectangle2d *screen_extents);
bool render_camera_world_to_screen(render_camera const *camera, render_projection const *projection, real_point3d const *world_point, real_point2d *screen_point);
bool render_camera_view_to_screen(render_camera const *camera, render_projection const *projection, rectangle2d const *render_pixel_bounds, real_point3d const *view_point, real_point2d *screen_point);
void render_camera_screen_to_view(render_camera const *camera, render_projection const *projection, rectangle2d const *viewport_bounds, real_point2d const *screen_point, real_vector3d *view_vector);
void render_camera_screen_to_world(render_camera const *camera, render_projection const *projection, real_point2d const *screen_point, real_point3d *world_point, real_vector3d *world_vector);
bool render_camera_project_vector_to_screen(real_vector3d const *world_vector, real_point3d const *world_point, real_matrix4x3 const *world_to_view, real_vector2d const *projection_scale, bool use_perspective, bool use_projection_scale, real_vector2d *result);
void render_debug_camera_projection(void);

/* ---------- globals */

extern bool debug_no_frustum_clip;
extern bool debug_camera_projection;

#endif // __RENDER_CAMERAS_H__
