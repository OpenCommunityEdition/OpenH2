#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#undef memset
#undef memcpy
#include "camera/observer.h"
#include "game/players.h"
#include "cutscene/cinematics.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\render\\render_cameras.cpp"

/* ---------- prototypes */

real cinematic_get_vertical_field_of_view(real horizontal);

/* ---------- globals */

real cinematic_field_of_view_scale = 0.895f;
real camera_field_of_view_scale = 0.785f;
real wide_split_screen_field_of_view_scale = 0.785f;

bool debug_no_frustum_clip = false;
bool debug_camera_projection = false;

/* ---------- public code */

void render_view_compute_arrangement(long view_count, long arrangement, point2d *out_view_array_size)
{
	long x = 1;
	long y = 1;
	bool is_vertical = arrangement == _player_window_arrangement_vertical;

	match_assert(THIS_FILE, 118, out_view_array_size);
	match_assert(THIS_FILE, 119, (view_count > 0) && (view_count <= 4));

	while (x * y < view_count)
	{
		bool add_column;

		if (is_vertical)
		{
			add_column = x < y;
		}
		else
		{
			add_column = x <= y;
		}

		if (add_column)
		{
			x++;
		}
		else
		{
			x = 1;
			y++;
		}
	}

	out_view_array_size->x = (short)x;
	out_view_array_size->y = (short)y;
}

void render_view_compute_placement(long view_index, long view_count, long arrangement, point2d const *view_array_size, point2d *out_view_location, point2d *out_view_size)
{
	/* The first view can take up two places. */
	long view_offset = 0;

	match_assert(THIS_FILE, 162, (view_count > 0) && (view_count <= 4));
	match_assert(THIS_FILE, 163, (view_index >= 0) && (view_index < view_count));
	match_assert(THIS_FILE, 164, view_array_size);
	match_assert(THIS_FILE, 165, (view_array_size->x >= 1) && (view_array_size->y >= 1));
	match_assert(THIS_FILE, 166, view_count <= view_array_size->x*view_array_size->y);
	match_assert(THIS_FILE, 167, view_count > (view_array_size->x - 1)*view_array_size->y);
	match_assert(THIS_FILE, 168, view_count > view_array_size->x*(view_array_size->y - 1));
	match_assert(THIS_FILE, 169, out_view_location);
	match_assert(THIS_FILE, 170, out_view_size);

	out_view_size->x = out_view_size->y = 1;

	if (view_count < view_array_size->x * view_array_size->y)
	{
		if (arrangement == _player_window_arrangement_vertical)
		{
			if (view_index == 0)
			{
				out_view_size->x = 2;
			}
			else
			{
				view_offset = 1;
			}
		}
		else
		{
			if (view_index == 0)
			{
				out_view_size->y = 2;
			}
			else
			{
				view_offset = view_index / view_array_size->x;
			}
		}
	}

	out_view_location->x = (short)((view_index + view_offset) % view_array_size->x);
	out_view_location->y = (short)((view_index + view_offset) / view_array_size->x);
}

void render_view_compute_bounds(point2d const *view_array_size, point2d const *view_location, point2d const *view_size, rectangle2d *out_viewport_bounds, rectangle2d *out_window_bounds)
{
	long const border_size = 4;
	rectangle2d screen_bounds;
	rectangle2d frame_bounds;
	rectangle2d view_bounds;
	point2d view_dimensions;

	match_assert(THIS_FILE, 228, (view_size->x >= 1) && (view_size->y >= 1));
	match_assert(THIS_FILE, 229, (view_location->x >= 0) && (view_location->x + view_size->x <= view_array_size->x));
	match_assert(THIS_FILE, 230, (view_location->y >= 0) && (view_location->y + view_size->y <= view_array_size->y));
	match_assert(THIS_FILE, 231, out_viewport_bounds);
	match_assert(THIS_FILE, 232, out_window_bounds);

	render_view_compute_fullscreen_bounds(&screen_bounds, &frame_bounds);

	view_dimensions.x = (frame_bounds.x1 - frame_bounds.x0) / view_array_size->x;
	view_dimensions.y = (frame_bounds.y1 - frame_bounds.y0) / view_array_size->y;
	view_bounds.x0 = frame_bounds.x0 + view_dimensions.x * view_location->x;
	view_bounds.x1 = frame_bounds.x0 + view_dimensions.x * (view_location->x + view_size->x);
	view_bounds.y0 = frame_bounds.y0 + view_dimensions.y * view_location->y;
	view_bounds.y1 = frame_bounds.y0 + view_dimensions.y * (view_location->y + view_size->y);

	*out_viewport_bounds = view_bounds;
	*out_window_bounds = view_bounds;

	if (view_location->x == 0)
	{
		out_viewport_bounds->x0 = screen_bounds.x0;
	}
	else
	{
		out_window_bounds->x0 += border_size;
	}

	if (view_location->x + view_size->x >= view_array_size->x)
	{
		out_viewport_bounds->x1 = screen_bounds.x1;
	}
	else
	{
		out_window_bounds->x1 -= border_size;
	}

	if (view_location->y == 0)
	{
		out_viewport_bounds->y0 = screen_bounds.y0;
	}
	else
	{
		out_window_bounds->y0 += border_size;
	}

	if (view_location->y + view_size->y >= view_array_size->y)
	{
		out_viewport_bounds->y1 = screen_bounds.y1;
	}
	else
	{
		out_window_bounds->y1 -= border_size;
	}
}

void render_view_compute_fullscreen_bounds(rectangle2d *viewport_bounds, rectangle2d *window_bounds)
{
	rasterizer_get_screen_bounds(viewport_bounds);
	rasterizer_get_frame_bounds(window_bounds);
}

void render_camera_mirror(render_camera const *camera, render_mirror const *mirror, render_camera *result)
{
	real_plane3d plane = mirror->plane;

	*result = *camera;

	match_assert(THIS_FILE, 423, camera->viewport_bounds.x0==0);
	match_assert(THIS_FILE, 424, camera->viewport_bounds.y0==0);
	match_assert(THIS_FILE, 425, camera->viewport_bounds.x1==rasterizer_get_target_width());
	match_assert(THIS_FILE, 426, camera->viewport_bounds.y1==rasterizer_get_target_height());

	if (mirror->index_of_refraction == 0.0f)
	{
		real const minimum_reflection_dot = 0.0125f;
		real const reflection_adjust_factor = 0.005859375f;
		real_plane3d adjusted_plane;

		if (fabs(dot_product3d(&plane.n, &camera->forward)) < minimum_reflection_dot)
		{
			real_vector3d adjusted_normal;
			real_point3d point;

			point_from_line3d(&camera->position, &plane.n, -plane3d_distance_to_point(&plane, &camera->position), &point);
			point_from_line3d((real_point3d const *)(&plane.n), &camera->forward, reflection_adjust_factor, (real_point3d *)(&adjusted_normal));
			normalize3d(&adjusted_normal);
			plane3d_from_point_and_normal(&adjusted_plane, &point, &adjusted_normal);
			match_assert(THIS_FILE, 461, valid_real_plane3d(&adjusted_plane));
		}
		else
		{
			adjusted_plane = plane;
		}

		reflect_vector3d(&camera->forward, &adjusted_plane.n, &result->forward);
		reflect_vector3d(&camera->up, &adjusted_plane.n, &result->up);
		match_assert(THIS_FILE, 471, valid_real_vector3d(&result->forward));
		match_assert(THIS_FILE, 472, valid_real_vector3d(&result->up));

		point_from_line3d(&camera->position, &adjusted_plane.n, plane3d_distance_to_point(&adjusted_plane, &camera->position) * -2.0f, &result->position);
		result->mirrored = !camera->mirrored;
		negate_vector3d(&result->up, &result->up);
	}
	else
	{
		real eye_displacement;

		{
			real incident_magnitude = magnitude3d(&camera->forward);
			real one_over_incident_magnitude = 1.0f / incident_magnitude;
			real sine_incident = cross_product_magnitude3d(&camera->forward, &plane.n) * one_over_incident_magnitude;
			real cosine_incident = dot_product3d(&camera->forward, &plane.n) * one_over_incident_magnitude;
			real sine_refraction = mirror->index_of_refraction * sine_incident;
			real cosine_refraction = square_root(1.0f - sine_refraction * sine_refraction);

			eye_displacement = sine_incident != 0.0f ? -mirror->depth * (sine_refraction * cosine_incident) / (cosine_refraction * sine_incident) : 0.0f;
		}

		point_from_line3d(&camera->position, &plane.n, eye_displacement, &result->position);
	}

	result->z_near = 0.0f;
	result->mirror_plane = plane;
}

bool render_camera_build_viewport_frustum_bounds(render_camera const *camera, real_rectangle2d *frustum_bounds)
{
	match_assert(THIS_FILE, 513, camera);
	match_assert(THIS_FILE, 514, frustum_bounds);

	{
		rectangle2d const *viewport_bounds = &camera->viewport_bounds;
		rectangle2d const *window_bounds = &camera->window_bounds;
		real viewport_height_over_width = (real)(viewport_bounds->y1 - viewport_bounds->y0) / (real)(viewport_bounds->x1 - viewport_bounds->x0);
		real_point2d window_scale;
		real_point2d window_center;

		window_center.x = (real)(window_bounds->x0 + window_bounds->x1) / 2.0f;
		window_center.y = (real)(window_bounds->y0 + window_bounds->y1) / 2.0f;
		window_scale.y = 2.0f / (real)(window_bounds->y1 - window_bounds->y0);
		window_scale.x = window_scale.y * viewport_height_over_width;

		frustum_bounds->x0 = ((real)viewport_bounds->x0 - window_center.x) * window_scale.x;
		frustum_bounds->x1 = ((real)viewport_bounds->x1 - window_center.x) * window_scale.x;
		frustum_bounds->y0 = (window_center.y - (real)viewport_bounds->y1) * window_scale.y;
		frustum_bounds->y1 = (window_center.y - (real)viewport_bounds->y0) * window_scale.y;
	}

	render.force_highest_level_of_detail = camera->enlarge_view || camera->jitter_view;
	if (global_scenario_try_and_get())
	{
		render.force_highest_level_of_detail |= global_scenario_get()->type == _scenario_type_main_menu;
	}

	if (camera->enlarge_view)
	{
		real_point2d new_frustum_size;
		real_point2d new_frustum_center;

		new_frustum_size.x = (frustum_bounds->x1 - frustum_bounds->x0) * camera->enlarge_size;
		new_frustum_size.y = (frustum_bounds->y1 - frustum_bounds->y0) * camera->enlarge_size;
		new_frustum_center.x = (0.5f * camera->enlarge_center.x + 0.5f) * (frustum_bounds->x1 - frustum_bounds->x0) + frustum_bounds->x0;
		new_frustum_center.y = (0.5f * camera->enlarge_center.y + 0.5f) * (frustum_bounds->y1 - frustum_bounds->y0) + frustum_bounds->y0;
		frustum_bounds->x0 = new_frustum_center.x - 0.5f * new_frustum_size.x;
		frustum_bounds->x1 = new_frustum_center.x + 0.5f * new_frustum_size.x;
		frustum_bounds->y0 = new_frustum_center.y - 0.5f * new_frustum_size.y;
		frustum_bounds->y1 = new_frustum_center.y + 0.5f * new_frustum_size.y;
	}
	else if (camera->jitter_view)
	{
		real jitter_x = camera->jitter_offset.i * ((frustum_bounds->x1 - frustum_bounds->x0) / (real)rasterizer_get_target_width());
		real jitter_y = camera->jitter_offset.j * ((frustum_bounds->y1 - frustum_bounds->y0) / (real)rasterizer_get_target_height());

		frustum_bounds->x0 += jitter_x;
		frustum_bounds->x1 += jitter_x;
		frustum_bounds->y0 -= jitter_y;
		frustum_bounds->y1 -= jitter_y;
	}

	return true;
}

bool render_camera_build_clipped_frustum_bounds(render_camera const *camera, real_rectangle2d const *clip, real_rectangle2d *frustum_bounds)
{
	bool zero_area = true;

	match_assert(THIS_FILE, 594, camera);
	match_assert(THIS_FILE, 595, clip);
	match_assert(THIS_FILE, 596, frustum_bounds);

	if (!debug_no_frustum_clip && clip->x0 < clip->x1 && clip->y0 < clip->y1)
	{
		real viewport_height_over_width = (real)(camera->viewport_bounds.y1 - camera->viewport_bounds.y0) / (real)(camera->viewport_bounds.x1 - camera->viewport_bounds.x0);
		real y_scale = 1.0f / tangent(camera->vertical_field_of_view * 0.5f);
		real x_scale = y_scale * viewport_height_over_width;

		frustum_bounds->x0 = x_scale * clip->x0;
		frustum_bounds->x1 = x_scale * clip->x1;
		frustum_bounds->y0 = y_scale * clip->y0;
		frustum_bounds->y1 = y_scale * clip->y1;
		zero_area = frustum_bounds->x0 >= frustum_bounds->x1 || frustum_bounds->y0 >= frustum_bounds->y1;
	}

	if (zero_area)
	{
		frustum_bounds->y0 = -1.0f;
		frustum_bounds->x0 = -1.0f;
		frustum_bounds->y1 = 1.0f;
		frustum_bounds->x1 = 1.0f;
	}

	return !zero_area;
}

void render_camera_build_view_parameters(render_camera const *camera, real_rectangle2d const *frustum_bounds, render_view_parameters *parameters)
{
	real tangent_vertical_field_of_view_over_two;
	real viewport_aspect;

	match_assert(THIS_FILE, 648, camera);
	match_assert(THIS_FILE, 649, parameters);

	match_assert(THIS_FILE, 651, camera->vertical_field_of_view<_pi - _real_epsilon);
	match_vassert(THIS_FILE, 653, camera->vertical_field_of_view > _real_epsilon, csnzprintf(temporary, sizeof(temporary),
		"### FATAL ERROR: field of view set to %f (0x%x)", camera->vertical_field_of_view, *(long *)&camera->vertical_field_of_view));
	match_assert(THIS_FILE, 654, camera->z_near>=0.0f);
	match_assert(THIS_FILE, 655, camera->z_far>camera->z_near);

	match_assert(THIS_FILE, 659, camera->viewport_bounds.x0<camera->viewport_bounds.x1);
	match_assert(THIS_FILE, 660, camera->viewport_bounds.y0<camera->viewport_bounds.y1);

	parameters->viewport_size.i = (real)(camera->viewport_bounds.x1 - camera->viewport_bounds.x0);
	parameters->viewport_size.j = (real)(camera->viewport_bounds.y1 - camera->viewport_bounds.y0);

	if (frustum_bounds == NULL)
	{
		parameters->frustum_bounds.y0 = -1.0f;
		parameters->frustum_bounds.x0 = -1.0f;
		parameters->frustum_bounds.y1 = 1.0f;
		parameters->frustum_bounds.x1 = 1.0f;
	}
	else
	{
		match_assert(THIS_FILE, 674, frustum_bounds->x0<frustum_bounds->x1);
		match_assert(THIS_FILE, 675, frustum_bounds->y0<frustum_bounds->y1);
		parameters->frustum_bounds = *frustum_bounds;
	}

	parameters->projection_scale.i = (parameters->frustum_bounds.x1 - parameters->frustum_bounds.x0) * 0.5f;
	parameters->projection_scale.j = (parameters->frustum_bounds.y1 - parameters->frustum_bounds.y0) * 0.5f;
	parameters->projection_offset.i = -(parameters->frustum_bounds.x1 + parameters->frustum_bounds.x0) * 0.5f / parameters->projection_scale.i;
	parameters->projection_offset.j = -(parameters->frustum_bounds.y1 + parameters->frustum_bounds.y0) * 0.5f / parameters->projection_scale.j;

	tangent_vertical_field_of_view_over_two = tangent(camera->vertical_field_of_view * 0.5f);
	viewport_aspect = parameters->viewport_size.i / parameters->viewport_size.j;

	parameters->projection_coefficients.i = 1.0f / (viewport_aspect * parameters->projection_scale.i * tangent_vertical_field_of_view_over_two);
	parameters->projection_coefficients.j = 1.0f / (parameters->projection_scale.j * tangent_vertical_field_of_view_over_two);

	parameters->projection_bounds.x0 = -(parameters->projection_offset.i + 1.0f) / parameters->projection_coefficients.i;
	parameters->projection_bounds.x1 = -(parameters->projection_offset.i - 1.0f) / parameters->projection_coefficients.i;
	parameters->projection_bounds.y0 = -(parameters->projection_offset.j + 1.0f) / parameters->projection_coefficients.j;
	parameters->projection_bounds.y1 = -(parameters->projection_offset.j - 1.0f) / parameters->projection_coefficients.j;
	match_assert(THIS_FILE, 705, parameters->projection_bounds.x0<parameters->projection_bounds.x1);
	match_assert(THIS_FILE, 706, parameters->projection_bounds.y0<parameters->projection_bounds.y1);
}

void render_camera_build_projection(render_camera const *camera, real_rectangle2d const *frustum_bounds, render_projection *projection)
{
	render_view_parameters parameters;
	real_plane3d clip_plane;

	match_assert(THIS_FILE, 793, camera);
	match_assert(THIS_FILE, 794, projection);

	render_camera_build_view_parameters(camera, frustum_bounds, &parameters);

	{
		real_vector3d x_axis;
		real_vector3d y_axis;
		real_vector3d z_axis;

		cross_product3d(&camera->forward, &camera->up, &x_axis);
		cross_product3d(&x_axis, &camera->forward, &y_axis);
		negate_vector3d(&camera->forward, &z_axis);
		normalize3d(&x_axis);
		normalize3d(&y_axis);
		normalize3d(&z_axis);
		projection->view_to_world.forward = x_axis;
		projection->view_to_world.left = y_axis;
		projection->view_to_world.up = z_axis;
		projection->view_to_world.position = camera->position;
		projection->view_to_world.scale = 1.0f;
		matrix4x3_inverse(&projection->view_to_world, &projection->world_to_view);
		match_assert_valid_real_matrix4x3(THIS_FILE, 742, &projection->world_to_view);
		match_assert_valid_real_matrix4x3(THIS_FILE, 743, &projection->view_to_world);
	}

	projection->world_to_screen_size.i = parameters.viewport_size.i * parameters.projection_coefficients.i * 0.5f;
	projection->world_to_screen_size.j = parameters.viewport_size.j * parameters.projection_coefficients.j * 0.5f;
	projection->projection_bounds = parameters.projection_bounds;

	if (camera->z_near == 0.0f)
	{
		matrix4x3_transform_plane(&projection->world_to_view, &camera->mirror_plane, &clip_plane);
	}
	else
	{
		clip_plane.n.i = 0.0f;
		clip_plane.n.j = 0.0f;
		clip_plane.n.k = 1.0f;
		clip_plane.d = -camera->z_near;
	}

	{
		real zn = -clip_plane.d / clip_plane.n.k;
		real zf = camera->z_far;
		real z_scale = zf / ((zf - zn) * (1.0f + fabs(clip_plane.n.i / clip_plane.n.k) + fabs(clip_plane.n.j / clip_plane.n.k)));

		clip_plane.n.i = z_scale * clip_plane.n.i / clip_plane.n.k;
		clip_plane.n.j = z_scale * clip_plane.n.j / clip_plane.n.k;
		clip_plane.n.k = z_scale;
		clip_plane.d = -z_scale * zn;
		if (clip_plane.d > 0.0f && camera->z_near == 0.0f)
		{
			clip_plane.n.i = -clip_plane.n.i;
			clip_plane.n.j = -clip_plane.n.j;
			clip_plane.n.k = -clip_plane.n.k;
			clip_plane.d = -clip_plane.d;
		}
	}

	memset(projection->projection_matrix, 0, sizeof(projection->projection_matrix));
	projection->projection_matrix[0][0] = parameters.projection_coefficients.i;
	projection->projection_matrix[0][2] = -clip_plane.n.i;
	projection->projection_matrix[1][1] = parameters.projection_coefficients.j;
	projection->projection_matrix[1][2] = -clip_plane.n.j;
	projection->projection_matrix[2][0] = -parameters.projection_offset.i;
	projection->projection_matrix[2][1] = -parameters.projection_offset.j;
	projection->projection_matrix[2][2] = -clip_plane.n.k;
	projection->projection_matrix[2][3] = -1.0f;
	projection->projection_matrix[3][2] = clip_plane.d;
}

real render_projection_cube_fraction(render_projection const *projection, real_rectangle3d const *bounds)
{
	real result = 0.0f;

	match_assert(THIS_FILE, 960, projection);
	match_assert(THIS_FILE, 961, bounds);
	match_assert(THIS_FILE, 962, bounds->x0<=bounds->x1);
	match_assert(THIS_FILE, 963, bounds->y0<=bounds->y1);
	match_assert(THIS_FILE, 964, bounds->z0<=bounds->z1);

	if (bounds->z0 >= 0.0f)
	{
		result = 0.0f;
	}
	else if (bounds->z1 >= 0.0f)
	{
		result = 1.0f;
	}
	else
	{
		real_rectangle2d bounds2d;
		real m00 = projection->projection_matrix[0][0];
		real m20 = projection->projection_matrix[2][0];
		real m11 = projection->projection_matrix[1][1];
		real m21 = projection->projection_matrix[2][1];
		real ooz0 = 1.0f / bounds->z0;
		real ooz1 = 1.0f / bounds->z1;

		match_assert(THIS_FILE, 985, projection->projection_matrix[1][0]==0.0f);
		match_assert(THIS_FILE, 986, projection->projection_matrix[3][0]==0.0f);
		match_assert(THIS_FILE, 987, projection->projection_matrix[0][1]==0.0f);
		match_assert(THIS_FILE, 988, projection->projection_matrix[3][1]==0.0f);
		match_assert(THIS_FILE, 989, projection->projection_matrix[0][3]==0.0f);
		match_assert(THIS_FILE, 990, projection->projection_matrix[1][3]==0.0f);
		match_assert(THIS_FILE, 991, projection->projection_matrix[3][3]==0.0f);

		bounds2d.x0 = MAX(MIN((m00 * bounds->x0 + m20 * bounds->z0) * (-ooz0), (m00 * bounds->x0 + m20 * bounds->z1) * (-ooz1)), -1.0f);
		bounds2d.y0 = MAX(MIN((m11 * bounds->y0 + m21 * bounds->z0) * (-ooz0), (m11 * bounds->y0 + m21 * bounds->z1) * (-ooz1)), -1.0f);
		bounds2d.x1 = MIN(MAX((m00 * bounds->x1 + m20 * bounds->z0) * (-ooz0), (m00 * bounds->x1 + m20 * bounds->z1) * (-ooz1)), 1.0f);
		bounds2d.y1 = MIN(MAX((m11 * bounds->y1 + m21 * bounds->z0) * (-ooz0), (m11 * bounds->y1 + m21 * bounds->z1) * (-ooz1)), 1.0f);
		result = MAX((bounds2d.x1 - bounds2d.x0) * (bounds2d.y1 - bounds2d.y0) / 4.0f, 0.0f);
	}

	return result;
}

void render_camera_world_sphere_to_screen_extents(render_camera const *camera, render_projection const *projection, real_point3d const *world_center, real world_radius, real_rectangle2d *screen_extents)
{
	real const k_local_epsilon = 0.01f;
	real const k_local_epsilon_squared = k_local_epsilon * k_local_epsilon;
	real_vector3d camera_to_sphere;
	real i;
	real j;
	real k;
	real r = world_radius;

	match_assert(THIS_FILE, 1024, camera);
	match_assert(THIS_FILE, 1025, projection);
	match_assert(THIS_FILE, 1026, world_center);
	match_assert(THIS_FILE, 1027, screen_extents);

	vector_from_points3d(&camera->position, world_center, &camera_to_sphere);
	matrix4x3_transform_vector(&projection->world_to_view, &camera_to_sphere, &camera_to_sphere);

	i = camera_to_sphere.i;
	j = camera_to_sphere.j;
	k = camera_to_sphere.k * -1.0f;

	if (k + r > k_local_epsilon)
	{
		real pxx = projection->projection_matrix[0][0];
		real pxw = projection->projection_matrix[2][0];
		real pyy = projection->projection_matrix[1][1];
		real pyw = projection->projection_matrix[2][1];
		real_rectangle2d bounds;

		bounds.x0 = (real)camera->viewport_bounds.x0 * 0.5f;
		bounds.y0 = (real)camera->viewport_bounds.y0 * 0.5f;
		bounds.x1 = (real)camera->viewport_bounds.x1 * 0.5f;
		bounds.y1 = (real)camera->viewport_bounds.y1 * 0.5f;

		{
			real root = i * i + k * k - r * r;

			if (root > k_local_epsilon_squared)
			{
				real sroot = square_root(root);
				real denom = r / (i * i + k * k);
				real x0 = i - (i * r + k * sroot) * denom;
				real z0 = k - (k * r + i * sroot) * denom;
				real x1 = i - (i * r - k * sroot) * denom;
				real z1 = k - (k * r - i * sroot) * denom;

				if (z0 > k_local_epsilon)
				{
					real x_normalized = x0 / z0 * pxx + pxw;

					screen_extents->x0 = (1.0f - x_normalized) * bounds.x0 + (1.0f + x_normalized) * bounds.x1;
				}
				else
				{
					screen_extents->x0 = k_real_min;
				}

				if (z1 > k_local_epsilon)
				{
					real x_normalized = x1 / z1 * pxx + pxw;

					screen_extents->x1 = (1.0f - x_normalized) * bounds.x0 + (1.0f + x_normalized) * bounds.x1;
				}
				else
				{
					screen_extents->x1 = k_real_max;
				}
			}
			else
			{
				screen_extents->x0 = k_real_min;
				screen_extents->x1 = k_real_max;
			}
		}

		{
			real root = j * j + k * k - r * r;

			if (root > k_local_epsilon_squared)
			{
				real sroot = square_root(root);
				real denom = r / (j * j + k * k);
				real y0 = j - (j * r + k * sroot) * denom;
				real z0 = k - (k * r + j * sroot) * denom;
				real y1 = j - (j * r - k * sroot) * denom;
				real z1 = k - (k * r - j * sroot) * denom;

				if (z0 > k_local_epsilon)
				{
					real y_normalized = y0 / z0 * pyy + pyw;

					screen_extents->y0 = (1.0f - y_normalized) * bounds.y0 + (1.0f + y_normalized) * bounds.y1;
				}
				else
				{
					screen_extents->y0 = k_real_min;
				}

				if (z1 > k_local_epsilon)
				{
					real y_normalized = y1 / z1 * pyy + pyw;

					screen_extents->y1 = (1.0f - y_normalized) * bounds.y0 + (1.0f + y_normalized) * bounds.y1;
				}
				else
				{
					screen_extents->y1 = k_real_max;
				}
			}
			else
			{
				screen_extents->y0 = k_real_min;
				screen_extents->y1 = k_real_max;
			}
		}

		if (screen_extents->x0 > screen_extents->x1 || screen_extents->y0 > screen_extents->y1)
		{
			static bool x_warned = false;

			if (!x_warned)
			{
				match_warn(THIS_FILE, 1035, "render_camera_world_sphere_to_screen_extents failed!");
				x_warned = true;
			}
		}
	}
	else
	{
		screen_extents->x0 = k_real_max;
		screen_extents->x1 = k_real_min;
		screen_extents->y0 = k_real_max;
		screen_extents->y1 = k_real_min;
	}
}

bool render_camera_world_to_screen(render_camera const *camera, render_projection const *projection, real_point3d const *world_point, real_point2d *screen_point)
{
	real_point3d view_point;

	match_assert(THIS_FILE, 1170, camera);
	match_assert(THIS_FILE, 1171, projection);
	match_assert(THIS_FILE, 1172, world_point);
	match_assert(THIS_FILE, 1173, screen_point);

	matrix4x3_transform_point(&projection->world_to_view, world_point, &view_point);
	return render_camera_view_to_screen(camera, projection, NULL, &view_point, screen_point);
}

bool render_camera_view_to_screen(render_camera const *camera, render_projection const *projection, rectangle2d const *render_pixel_bounds, real_point3d const *view_point, real_point2d *screen_point)
{
	bool on_screen = false;

	match_assert(THIS_FILE, 1188, camera);
	match_assert(THIS_FILE, 1189, projection);
	match_assert(THIS_FILE, 1190, view_point);
	match_assert(THIS_FILE, 1191, screen_point);

	if (render_pixel_bounds == NULL)
	{
		render_pixel_bounds = &camera->viewport_bounds;
	}

	if (view_point->z < 0.0f)
	{
		real width = (real)(render_pixel_bounds->x1 - render_pixel_bounds->x0);
		real height = (real)(render_pixel_bounds->y1 - render_pixel_bounds->y0);
		real oow = -1.0f / view_point->z;

		screen_point->x = (view_point->x * projection->projection_matrix[0][0] + view_point->z * projection->projection_matrix[2][0]) * oow;
		screen_point->y = -oow * (view_point->y * projection->projection_matrix[1][1] + view_point->z * projection->projection_matrix[2][1]);
		if (screen_point->x >= -1.0f && screen_point->x <= 1.0f && screen_point->y >= -1.0f && screen_point->y <= 1.0f)
		{
			on_screen = true;
		}
		screen_point->x = (real)render_pixel_bounds->x0 + (0.5f * screen_point->x + 0.5f) * width;
		screen_point->y = (real)render_pixel_bounds->y0 + (0.5f * screen_point->y + 0.5f) * height;
	}
	else
	{
		screen_point->x = 0.0f;
		screen_point->y = 0.0f;
	}

	return on_screen;
}

void render_camera_screen_to_view(render_camera const *camera, render_projection const *projection, rectangle2d const *viewport_bounds, real_point2d const *screen_point, real_vector3d *view_vector)
{
	match_assert(THIS_FILE, 1235, camera);
	match_assert(THIS_FILE, 1236, projection);
	match_assert(THIS_FILE, 1237, screen_point);
	match_assert(THIS_FILE, 1238, view_vector);

	if (viewport_bounds == NULL)
	{
		viewport_bounds = &camera->viewport_bounds;
	}

	real width = (real)(viewport_bounds->x1 - viewport_bounds->x0);
	real height = (real)(viewport_bounds->y1 - viewport_bounds->y0);
	real_point2d normalized_point;

	normalized_point.x = 2.0f * (screen_point->x / width - (real)viewport_bounds->x0 - 0.5f);
	normalized_point.y = 2.0f * (screen_point->y / height - (real)viewport_bounds->y0 - 0.5f);
	view_vector->i = (normalized_point.x - projection->projection_matrix[2][0]) / projection->projection_matrix[0][0];
	view_vector->j = -(normalized_point.y + projection->projection_matrix[2][1]) / projection->projection_matrix[1][1];
	view_vector->k = -1.0f;
}

void render_camera_screen_to_world(render_camera const *camera, render_projection const *projection, real_point2d const *screen_point, real_point3d *world_point, real_vector3d *world_vector)
{
	real_vector3d view_vector;

	match_assert(THIS_FILE, 1286, camera);
	match_assert(THIS_FILE, 1287, projection);
	match_assert(THIS_FILE, 1288, screen_point);
	match_assert(THIS_FILE, 1289, world_point);
	match_assert(THIS_FILE, 1290, world_vector);

	render_camera_screen_to_view(camera, projection, NULL, screen_point, &view_vector);
	*world_point = camera->position;
	matrix4x3_transform_vector(&projection->view_to_world, &view_vector, world_vector);
	normalize3d(world_vector);
}

void render_debug_camera_projection(void)
{
	if (debug_camera_projection)
	{
		render_camera const *camera = &render.camera;
		render_projection const *projection = &render.projection;
		real_point3d projection_grid[3][3];
		long i;
		long j;

		for (j = 0; j < 3; j++)
		{
			for (i = 0; i < 3; i++)
			{
				set_real_point3d(
					&projection_grid[i][j],
					(real)(i - 1) * tangent(camera->vertical_field_of_view * 0.5f) * (real)(camera->window_bounds.x1 - camera->window_bounds.x0) / (real)(camera->window_bounds.y1 - camera->window_bounds.y0),
					(real)(j - 1) * tangent(camera->vertical_field_of_view * 0.5f),
					-1.0f);
				matrix4x3_transform_point(&projection->view_to_world, &projection_grid[i][j], &projection_grid[i][j]);
			}
		}

		for (j = 0; j < 3; j++)
		{
			for (i = 0; i < 3; i++)
			{
				render_debug_line(true, &projection_grid[i][0], &projection_grid[j][2], global_real_argb_red);
				render_debug_line(true, &projection_grid[0][i], &projection_grid[2][j], global_real_argb_red);
			}
		}
	}
}

real render_camera_get_scaled_field_of_view(bool wide_split_screen, real vertical, real horizontal, real *scale)
{
	if (cinematic_in_progress())
	{
		*scale = cinematic_field_of_view_scale;
		return cinematic_get_vertical_field_of_view(horizontal) * cinematic_field_of_view_scale;
	}

	*scale = wide_split_screen ? wide_split_screen_field_of_view_scale : camera_field_of_view_scale;
	return vertical * *scale;
}

void render_camera_build(render_camera *camera, s_observer_result const *observer, point2d const *view_size, point2d const *view_array_size)
{
	match_assert(THIS_FILE, 342, camera);

	if (observer != NULL)
	{
		bool wide_split_screen = false;
		real fov_scale = 1.0f;

		camera->position = observer->position;
		camera->forward = observer->forward;
		camera->up = observer->up;
		camera->field_of_view_scale = observer->field_of_view_scale;

		if (view_size != NULL && view_array_size != NULL)
		{
			bool split_screen = players_user_active_count() >= 2;
			long aspect_percentage = view_size->x * 100 * view_array_size->y / (view_array_size->x * view_size->y);

			if (aspect_percentage == 200 && split_screen)
			{
				wide_split_screen = true;
			}
		}

		camera->vertical_field_of_view = render_camera_get_scaled_field_of_view(wide_split_screen, observer->vertical_field_of_view, observer->horizontal_field_of_view, &fov_scale);
		match_assert(THIS_FILE, 368, camera->vertical_field_of_view < _pi - _real_epsilon);
		match_assert(THIS_FILE, 369, camera->vertical_field_of_view > _real_epsilon);
		camera->field_of_view_scale = camera->field_of_view_scale * fov_scale;
	}
	else
	{
		camera->position = *global_origin3d;
		camera->forward = *global_forward3d;
		camera->up = *global_up3d;

		{
			rectangle2d resolution;
			rasterizer_get_resolution(&resolution);
			real aspect_ratio = (real)resolution.x1 / (real)resolution.y1;
			real horizontal_half_tangent = tangent(0.5f * k_default_horizontal_field_of_view);

			camera->vertical_field_of_view = 2.0f * arctangent(horizontal_half_tangent / aspect_ratio, 1.0f);
			camera->field_of_view_scale = 1.0f;
		}

		match_assert(THIS_FILE, 391, camera->vertical_field_of_view < _pi - _real_epsilon);
		match_assert(THIS_FILE, 392, camera->vertical_field_of_view > _real_epsilon);
	}

	camera->mirrored = false;
	rasterizer_get_z_planes(&camera->z_near, &camera->z_far);
	camera->enlarge_view = false;
	match_assert(THIS_FILE, 403, camera->vertical_field_of_view < _pi - _real_epsilon);
	match_assert(THIS_FILE, 404, camera->vertical_field_of_view > _real_epsilon);
}

real render_projection_sphere_diameter_in_pixels(render_projection const *projection, real_point3d const *point, real radius, bool adjust_for_viewport)
{
	match_assert(THIS_FILE, 911, projection);
	match_assert(THIS_FILE, 912, point);

	real z = point->x * projection->world_to_view.n[0][2]
		+ point->y * projection->world_to_view.n[1][2]
		+ point->z * projection->world_to_view.n[2][2]
		+ projection->world_to_view.n[3][2];

	z = ABS(z);
	z = MAX(z, 0.1f);

	if (adjust_for_viewport)
	{
		render_camera const &camera = global_window_parameters.camera;
		real scale = camera_field_of_view_scale;
		if (cinematic_in_progress())
		{
			scale = cinematic_field_of_view_scale;
		}

		real half_fov = (camera.field_of_view_scale / scale) * (35.0f * k_degrees_to_radians);
		real base_fov = 2.0f * arctangent(tangent(half_fov) / (4.0f / 3.0f), 1.0f) * scale;
		real radius_scale = tangent(camera.vertical_field_of_view * 0.5f) / tangent(base_fov * 0.5f);
		radius *= radius_scale * 480.0f / (real)(camera.viewport_bounds.y1 - camera.viewport_bounds.y0);
	}
	return 2.0f * radius * projection->world_to_screen_size.j / z;
}

bool render_camera_project_vector_to_screen(real_vector3d const *world_vector, real_point3d const *world_point, real_matrix4x3 const *world_to_view, real_vector2d const *projection_scale, bool use_perspective, bool use_projection_scale, real_vector2d *result)
{
	real_point3d view_points[2];
	real_point3d p_temp;
	real one_over_z[2] = { 0.0f, 0.0f };
	bool on_screen = true;

	match_assert(THIS_FILE, 1315, world_vector);
	match_assert(THIS_FILE, 1316, world_point || !use_perspective);
	match_assert(THIS_FILE, 1317, result);

	if (world_point == NULL)
	{
		world_point = global_origin3d;
	}
	if (world_to_view == NULL)
	{
		world_to_view = &render.projection.world_to_view;
	}
	if (projection_scale == NULL)
	{
		projection_scale = &render.projection.world_to_screen_size;
	}

	point_from_line3d(world_point, world_vector, 1.0f, &p_temp);
	matrix4x3_transform_point(world_to_view, world_point, &view_points[0]);
	matrix4x3_transform_point(world_to_view, &p_temp, &view_points[1]);

	if (use_perspective)
	{
		if (((real)fabs(view_points[1].z - 0.0f) < k_real_epsilon))
		{
			point_from_line3d(world_point, world_vector, -1.0f, &p_temp);
			matrix4x3_transform_point(world_to_view, &p_temp, &view_points[1]);
		}

		if (!((real)fabs(view_points[0].z - 0.0f) < k_real_epsilon))
		{
			one_over_z[0] = 1.0f / view_points[0].z;
		}
		if (!((real)fabs(view_points[1].z - 0.0f) < k_real_epsilon))
		{
			one_over_z[1] = 1.0f / view_points[1].z;
		}
	}
	else
	{
		one_over_z[0] = 1.0f;
		one_over_z[1] = 1.0f;
	}

	if (one_over_z[0] != 0.0f && one_over_z[1] != 0.0f)
	{
		real x0 = view_points[0].x * one_over_z[0];
		real x1 = view_points[1].x * one_over_z[1];
		real y1 = view_points[1].y * one_over_z[1];
		real y0 = view_points[0].y * one_over_z[0];
		real dx = x1 - x0;
		real dy = y1 - y0;

		if (use_projection_scale)
		{
			dx = -projection_scale->i * dx;
			dy = -projection_scale->j * dy;
		}

		result->i = dx;
		result->j = dy;
		on_screen = true;
	}
	else
	{
		result->i = 0.0f;
		result->j = 0.0f;
		on_screen = false;
	}

	result->j = -result->j;

	return on_screen && (result->i != 0.0f || result->j != 0.0f);
}
