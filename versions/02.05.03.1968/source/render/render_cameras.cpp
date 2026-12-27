/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/observer.h"
#include "cutscene/cinematics.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "render/old_render_debug.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "scenario/scenario.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\render\\render_cameras.cpp"

/* ---------- globals */

bool debug_no_frustum_clip = false;
bool debug_camera_projection = false;

/* ---------- public code */

void render_view_compute_arrangement(long view_count, point2d *out_view_array_size)
{
	long x = 1;
	long y = 1;
	bool is_vertical = true;

	match_assert(THIS_FILE, 110, out_view_array_size);
	match_assert(THIS_FILE, 111, (view_count > 0) && (view_count <= 4));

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

void render_view_compute_placement(long view_index, long view_count, point2d const *view_array_size, point2d *out_view_location, point2d *out_view_size)
{
	/* The first view can take up two places. */
	long view_offset = 0;

	match_assert(THIS_FILE, 153, (view_count > 0) && (view_count <= 4));
	match_assert(THIS_FILE, 154, (view_index >= 0) && (view_index < view_count));
	match_assert(THIS_FILE, 155, view_array_size);
	match_assert(THIS_FILE, 156, (view_array_size->x >= 1) && (view_array_size->y >= 1));
	match_assert(THIS_FILE, 157, view_count <= view_array_size->x*view_array_size->y);
	match_assert(THIS_FILE, 158, view_count > (view_array_size->x - 1)*view_array_size->y);
	match_assert(THIS_FILE, 159, view_count > view_array_size->x*(view_array_size->y - 1));
	match_assert(THIS_FILE, 160, out_view_location);
	match_assert(THIS_FILE, 161, out_view_size);

	out_view_size->x = out_view_size->y = 1;

	if (view_count > view_array_size->x * view_array_size->y)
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

	out_view_location->x = (short)((view_index + view_offset) % view_array_size->x);
	out_view_location->y = (short)((view_index + view_offset) / view_array_size->x);
}

void render_view_compute_bounds(point2d const *view_array_size, point2d const *view_location, point2d const *view_size, rectangle2d *out_viewport_bounds, rectangle2d *out_window_bounds)
{
	long const border_size = 4;
	rectangle2d screen_bounds;
	rectangle2d frame_bounds;
	point2d cell_size;
	rectangle2d view_bounds;

	match_assert(THIS_FILE, 202, (view_size->x >= 1) && (view_size->y >= 1));
	match_assert(THIS_FILE, 203, (view_location->x >= 0) && (view_location->x + view_size->x <= view_array_size->x));
	match_assert(THIS_FILE, 204, (view_location->y >= 0) && (view_location->y + view_size->y <= view_array_size->y));
	match_assert(THIS_FILE, 205, out_viewport_bounds);
	match_assert(THIS_FILE, 206, out_window_bounds);

	render_view_compute_fullscreen_bounds(&screen_bounds, &frame_bounds);

	cell_size.x = (frame_bounds.x1 - frame_bounds.x0) / view_array_size->x;
	cell_size.y = (frame_bounds.y1 - frame_bounds.y0) / view_array_size->y;
	view_bounds.x0 = frame_bounds.x0 + cell_size.x * view_location->x;
	view_bounds.x1 = frame_bounds.x0 + cell_size.x * (view_location->x + view_size->x);
	view_bounds.y0 = frame_bounds.y0 + cell_size.y * view_location->y;
	view_bounds.y1 = frame_bounds.y0 + cell_size.y * (view_location->y + view_size->y);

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

void render_camera_build(render_camera *camera, observer_result const *observer, real_matrix4x3 const *transform)
{
	real horizontal_field_of_view;

	match_assert(THIS_FILE, 291, camera);

	if (observer != NULL)
	{
		camera->position = observer->position;
		camera->forward = observer->forward;
		camera->up = observer->up;
		horizontal_field_of_view = observer->horizontal_field_of_view;

		if (transform != NULL)
		{
			real_matrix4x3 camera_matrix;

			matrix4x3_from_point_and_vectors(&camera_matrix, &camera->position, &camera->forward, &camera->up);
			matrix4x3_multiply(&camera_matrix, transform, &camera_matrix);
			matrix4x3_to_point_and_vectors(&camera_matrix, &camera->position, &camera->forward, &camera->up);
			match_assert_valid_real_vector3d_axes2(THIS_FILE, 310, &camera->forward, &camera->up);
		}
	}
	else
	{
		camera->position = *global_origin3d;
		camera->forward = *global_forward3d;
		camera->up = *global_up3d;
		horizontal_field_of_view = observer_default_field_of_view();
	}

	{
		real cinematic_fov_scale = cinematic_dolly_get_field_of_view_scale(&camera->position, &camera->forward);
		real default_field_of_view_scale = 0.85f;
		real aspect_ratio = 4.0f / 3.0f;
		real horizontal_half_tangent;

		horizontal_field_of_view = default_field_of_view_scale * cinematic_fov_scale * horizontal_field_of_view;
		horizontal_half_tangent = tangent(0.5f * horizontal_field_of_view);
		camera->vertical_field_of_view = 2.0f * arctangent(horizontal_half_tangent / aspect_ratio, 1.0f);
		camera->field_of_view_scale = horizontal_field_of_view / (observer_default_field_of_view() * default_field_of_view_scale);
	}

	camera->mirrored = false;
	rasterizer_get_z_planes(&camera->z_near, &camera->z_far);
	camera->enlarge_view = false;
}

void render_camera_mirror(render_camera const *camera, render_mirror const *mirror, render_camera *result)
{
	real_plane3d plane = mirror->plane;

	*result = *camera;

	match_assert(THIS_FILE, 362, camera->viewport_bounds.x0==0);
	match_assert(THIS_FILE, 363, camera->viewport_bounds.y0==0);
	match_assert(THIS_FILE, 364, camera->viewport_bounds.x1==RASTERIZER_TARGET_RENDER_PRIMARY_WIDTH);
	match_assert(THIS_FILE, 365, camera->viewport_bounds.y1==RASTERIZER_TARGET_RENDER_PRIMARY_HEIGHT);

	if (mirror->index_of_refraction == 0.0f)
	{
		real_plane3d adjusted_plane;
		real const minimum_reflection_dot = 0.0125f;
		real const reflection_adjust_factor = 0.005859375f;

		if (fabs(dot_product3d(&plane.n, &camera->forward)) < minimum_reflection_dot)
		{
			real_vector3d adjusted_normal;
			real_point3d point;

			point_from_line3d(&camera->position, &plane.n, -plane3d_distance_to_point(&plane, &camera->position), &point);
			point_from_line3d((real_point3d const *)(&plane.n), &camera->forward, reflection_adjust_factor, (real_point3d *)(&adjusted_normal));
			normalize3d(&adjusted_normal);
			plane3d_from_point_and_normal(&adjusted_plane, &point, &adjusted_normal);
			match_assert(THIS_FILE, 400, valid_real_plane3d(&adjusted_plane));
		}
		else
		{
			adjusted_plane = plane;
		}

		reflect_vector3d(&camera->forward, &adjusted_plane.n, &result->forward);
		reflect_vector3d(&camera->up, &adjusted_plane.n, &result->up);
		match_assert(THIS_FILE, 410, valid_real_vector3d(&result->forward));
		match_assert(THIS_FILE, 411, valid_real_vector3d(&result->up));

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
	match_assert(THIS_FILE, 452, camera);
	match_assert(THIS_FILE, 453, frustum_bounds);

	{
		rectangle2d const *viewport_bounds = &camera->viewport_bounds;
		rectangle2d const *window_bounds = &camera->window_bounds;
		real viewport_height_over_width = (real)(viewport_bounds->y1 - viewport_bounds->y0) / (real)(viewport_bounds->x1 - viewport_bounds->x0);
		real_point2d window_center;
		real_point2d window_scale;

		window_center.x = (real)(window_bounds->x0 + window_bounds->x1) / 2.0f;
		window_center.y = (real)(window_bounds->y0 + window_bounds->y1) / 2.0f;
		window_scale.y = 2.0f / (real)(window_bounds->y1 - window_bounds->y0);
		window_scale.x = window_scale.y * viewport_height_over_width;

		frustum_bounds->x0 = ((real)viewport_bounds->x0 - window_center.x) * window_scale.x;
		frustum_bounds->x1 = ((real)viewport_bounds->x1 - window_center.x) * window_scale.x;
		frustum_bounds->y0 = (window_center.y - (real)viewport_bounds->y1) * window_scale.y;
		frustum_bounds->y1 = (window_center.y - (real)viewport_bounds->y0) * window_scale.y;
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

	return true;
}

bool render_camera_build_clipped_frustum_bounds(render_camera const *camera, real_rectangle2d const *clip, real_rectangle2d *frustum_bounds)
{
	bool zero_area = true;

	match_assert(THIS_FILE, 512, camera);
	match_assert(THIS_FILE, 513, clip);
	match_assert(THIS_FILE, 514, frustum_bounds);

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

	match_assert(THIS_FILE, 566, camera);
	match_assert(THIS_FILE, 567, parameters);

	match_assert(THIS_FILE, 569, camera->vertical_field_of_view<_pi - _real_epsilon);
	match_vassert(THIS_FILE, 571, camera->vertical_field_of_view > _real_epsilon, csprintf(temporary,
		"### FATAL ERROR: field of view set to %f (0x%x)", camera->vertical_field_of_view, *(long *)&camera->vertical_field_of_view));
	match_assert(THIS_FILE, 572, camera->z_near>=0.0f);
	match_assert(THIS_FILE, 573, camera->z_far>camera->z_near);

	match_assert(THIS_FILE, 577, camera->viewport_bounds.x0<camera->viewport_bounds.x1);
	match_assert(THIS_FILE, 578, camera->viewport_bounds.y0<camera->viewport_bounds.y1);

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
		match_assert(THIS_FILE, 592, frustum_bounds->x0<frustum_bounds->x1);
		match_assert(THIS_FILE, 593, frustum_bounds->y0<frustum_bounds->y1);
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
	match_assert(THIS_FILE, 623, parameters->projection_bounds.x0<parameters->projection_bounds.x1);
	match_assert(THIS_FILE, 624, parameters->projection_bounds.y0<parameters->projection_bounds.y1);
}

void render_camera_build_projection(render_camera const *camera, real_rectangle2d const *frustum_bounds, render_projection *projection)
{
	render_view_parameters parameters;
	real_plane3d clip_plane;

	match_assert(THIS_FILE, 638, camera);
	match_assert(THIS_FILE, 639, projection);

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
		match_assert(THIS_FILE, 664, valid_real_matrix4x3(&projection->world_to_view));
		match_assert(THIS_FILE, 665, valid_real_matrix4x3(&projection->view_to_world));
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

	csmemset(projection->projection_matrix, 0, sizeof(projection->projection_matrix));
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

real render_projection_sphere_diameter_in_pixels(render_projection const *projection, real_point3d const *point, real radius)
{
	match_assert(THIS_FILE, 754, projection);
	match_assert(THIS_FILE, 755, point);

	real z = point->x * projection->world_to_view.n[0][2]
		+ point->y * projection->world_to_view.n[1][2]
		+ point->z * projection->world_to_view.n[2][2]
		+ projection->world_to_view.n[3][2];

	z = ABS(z);
	z = MAX(z, 0.1f);

	return 2.0f * radius * projection->world_to_screen_size.j / z;
}

real render_projection_cube_fraction(render_projection const *projection, real_rectangle3d const *bounds)
{
	real result = 0.0f;

	match_assert(THIS_FILE, 774, projection);
	match_assert(THIS_FILE, 775, bounds);
	match_assert(THIS_FILE, 776, bounds->x0<=bounds->x1);
	match_assert(THIS_FILE, 777, bounds->y0<=bounds->y1);
	match_assert(THIS_FILE, 778, bounds->z0<=bounds->z1);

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

		match_assert(THIS_FILE, 799, projection->projection_matrix[1][0]==0.0f);
		match_assert(THIS_FILE, 800, projection->projection_matrix[3][0]==0.0f);
		match_assert(THIS_FILE, 801, projection->projection_matrix[0][1]==0.0f);
		match_assert(THIS_FILE, 802, projection->projection_matrix[3][1]==0.0f);
		match_assert(THIS_FILE, 803, projection->projection_matrix[0][3]==0.0f);
		match_assert(THIS_FILE, 804, projection->projection_matrix[1][3]==0.0f);
		match_assert(THIS_FILE, 805, projection->projection_matrix[3][3]==0.0f);

		bounds2d.x0 = MAX(MIN((m00 * bounds->x0 + m20 * bounds->z0) * (-ooz0), (m00 * bounds->x0 + m20 * bounds->z1) * (-ooz1)), -1.0f);
		bounds2d.y0 = MAX(MIN((m11 * bounds->y0 + m21 * bounds->z0) * (-ooz0), (m11 * bounds->y0 + m21 * bounds->z1) * (-ooz1)), -1.0f);
		bounds2d.x1 = MIN(MAX((m00 * bounds->x1 + m20 * bounds->z0) * (-ooz0), (m00 * bounds->x1 + m20 * bounds->z1) * (-ooz1)), 1.0f);
		bounds2d.y1 = MIN(MAX((m11 * bounds->y1 + m21 * bounds->z0) * (-ooz0), (m11 * bounds->y1 + m21 * bounds->z1) * (-ooz1)), 1.0f);
		result = MAX((bounds2d.x1 - bounds2d.x0) * (bounds2d.y1 - bounds2d.y0) / 4.0f, 0.0f);
	}

	return result;
}

bool render_camera_world_to_screen(render_camera const *camera, render_projection const *projection, real_point3d const *world_point, real_point2d *screen_point)
{
	real_point3d view_point;

	match_assert(THIS_FILE, 834, camera);
	match_assert(THIS_FILE, 835, projection);
	match_assert(THIS_FILE, 836, world_point);
	match_assert(THIS_FILE, 837, screen_point);

	matrix4x3_transform_point(&projection->world_to_view, world_point, &view_point);
	return render_camera_view_to_screen(camera, projection, NULL, &view_point, screen_point);
}

bool render_camera_view_to_screen(render_camera const *camera, render_projection const *projection, rectangle2d const *render_pixel_bounds, real_point3d const *view_point, real_point2d *screen_point)
{
	bool on_screen = false;

	match_assert(THIS_FILE, 852, camera);
	match_assert(THIS_FILE, 853, projection);
	match_assert(THIS_FILE, 854, view_point);
	match_assert(THIS_FILE, 855, screen_point);

	if (render_pixel_bounds == NULL)
	{
		render_pixel_bounds = &camera->viewport_bounds;
	}

	if (view_point->z < 0.0f)
	{
		real oow = -1.0f / view_point->z;

		screen_point->x = (view_point->x * projection->projection_matrix[0][0] + view_point->z * projection->projection_matrix[2][0]) * oow;
		screen_point->y = -oow * (view_point->y * projection->projection_matrix[1][1] + view_point->z * projection->projection_matrix[2][1]);
		if (screen_point->x >= -1.0f && screen_point->x <= 1.0f && screen_point->y >= -1.0f && screen_point->y <= 1.0f)
		{
			real width = (real)(render_pixel_bounds->x1 - render_pixel_bounds->x0);
			real height = (real)(render_pixel_bounds->y1 - render_pixel_bounds->y0);

			screen_point->x = (real)render_pixel_bounds->x0 + (0.5f * screen_point->x + 0.5f) * width;
			screen_point->y = (real)render_pixel_bounds->y0 + (0.5f * screen_point->y + 0.5f) * height;
			on_screen = true;
		}
	}

	return on_screen;
}

void render_camera_screen_to_view(render_camera const *camera, render_projection const *projection, rectangle2d const *viewport_bounds, real_point2d const *screen_point, real_vector3d *view_vector)
{
	match_assert(THIS_FILE, 896, camera);
	match_assert(THIS_FILE, 897, projection);
	match_assert(THIS_FILE, 898, screen_point);
	match_assert(THIS_FILE, 899, view_vector);

	if (viewport_bounds == NULL)
	{
		viewport_bounds = &camera->viewport_bounds;
	}

	real width = (real)(viewport_bounds->x1 - viewport_bounds->x0);
	real height = (real)(viewport_bounds->y1 - viewport_bounds->y0);
	real_point2d normalized_point;

	normalized_point.x = (screen_point->x / width - (real)viewport_bounds->x0 - 0.5f) * 2.0f;
	normalized_point.y = (screen_point->y / height - (real)viewport_bounds->y0 - 0.5f) * 2.0f;
	view_vector->i = (normalized_point.x - projection->projection_matrix[2][0]) / projection->projection_matrix[0][0];
	view_vector->j = -(normalized_point.y + projection->projection_matrix[2][1]) / projection->projection_matrix[1][1];
	view_vector->k = -1.0f;

#ifdef _XBOX
	{
		real_point2d check_screen_point;

		match_assert(THIS_FILE, 930, !render_camera_view_to_screen(camera, projection, viewport_bounds, (const real_point3d *) view_vector, &check_screen_point) || distance2d(screen_point, &check_screen_point) < _real_epsilon);
	}
#endif // _XBOX
}

void render_camera_screen_to_world(render_camera const *camera, render_projection const *projection, real_point2d const *screen_point, real_point3d *world_point, real_vector3d *world_vector)
{
	real_vector3d view_vector;

	match_assert(THIS_FILE, 946, camera);
	match_assert(THIS_FILE, 947, projection);
	match_assert(THIS_FILE, 948, screen_point);
	match_assert(THIS_FILE, 949, world_point);
	match_assert(THIS_FILE, 950, world_vector);

	render_camera_screen_to_view(camera, projection, NULL, screen_point, &view_vector);
	*world_point = camera->position;
	matrix4x3_transform_vector(&projection->view_to_world, &view_vector, world_vector);
	normalize3d(world_vector);
}

void render_debug_camera_projection(void)
{
	if (debug_camera_projection)
	{
		real_point3d projection_grid[3][3];
		render_camera const *camera = &render.camera;
		render_projection const *projection = &render.projection;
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
				OLD_render_debug_line(true, &projection_grid[i][0], &projection_grid[j][2], global_real_argb_red);
				OLD_render_debug_line(true, &projection_grid[0][i], &projection_grid[2][j], global_real_argb_red);
			}
		}
	}
}
