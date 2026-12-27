/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/profile.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "physics/collisions.h"
#include "rasterizer/rasterizer_debug.h"
#include "rasterizer/xbox/rasterizer_xbox_debug.h"
#include "render/render.h"
#include "render/render_debug.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\render\\render_debug.cpp"

enum
{
	MAXIMUM_RENDER_DEBUG_GROUP_LEVELS = 2,

	k_vertices_per_triangle_count = 3,
	k_vertices_per_quadrilateral_count = 4
};

/* ---------- types */

struct s_render_debug_globals
{
	bool active;
	real group_key;
	long group_ids[MAXIMUM_RENDER_DEBUG_GROUP_LEVELS];
	long group_level;
};

/* ---------- prototypes */

static void render_debug_compute_centroid_from_3_points(real_point3d const *point0, real_point3d const *point1, real_point3d const *point2, real_point3d *result);
static void render_debug_start_box(real_rectangle3d *box, real_point3d const *point);
static void render_debug_expand_box(real_rectangle3d *box, real_point3d const *point);
static void render_debug_compute_centroid_from_box(real_rectangle3d const *box, real_point3d *result);
static void render_debug_compute_centroid_from_4_points(real_point3d const *point0, real_point3d const *point1, real_point3d const *point2, real_point3d const *point3, real_point3d *result);
static void render_debug_compute_centroid_from_n_points(real_point3d const *points, long count, real_point3d *result);

/* ---------- globals */

static real_argb_color const global_render_debug_colors[] =
{
	{ 1.0f, 1.0f, 0.0f, 1.0f },
	{ 1.0f, 0.0f, 1.0f, 1.0f },
	{ 1.0f, 1.0f, 0.5f, 0.0f },
	{ 1.0f, 0.0f, 1.0f, 0.5f },
	{ 1.0f, 0.5f, 0.0f, 1.0f },
	{ 1.0f, 1.0f, 0.0f, 0.5f },
	{ 1.0f, 0.5f, 1.0f, 0.0f },
	{ 1.0f, 0.0f, 0.5f, 1.0f },
	{ 1.0f, 0.5f, 0.0f, 0.0f },
	{ 1.0f, 0.0f, 0.5f, 0.0f },
	{ 1.0f, 0.0f, 0.0f, 0.5f },
	{ 1.0f, 1.0f, 1.0f, 0.5f },
	{ 1.0f, 1.0f, 0.5f, 1.0f },
	{ 1.0f, 0.5f, 1.0f, 1.0f },
	{ 1.0f, 0.5f, 0.5f, 0.0f },
	{ 1.0f, 0.0f, 0.5f, 0.5f },
	{ 1.0f, 0.5f, 0.0f, 0.5f }
};

static s_render_debug_globals render_debug_globals;

/* ---------- public code */

void render_debug_initialize(void)
{
	csmemset(&render_debug_globals, 0, sizeof(render_debug_globals));
}

void render_debug_begin(void)
{
	profile_attribute_enter_private(_profile_system_render, _profile_render_subsystem_debug);

	match_assert(THIS_FILE, 81, !render_debug_globals.active);

	render_debug_globals.active = true;
	rasterizer_debug_immediate_begin();
}

void render_debug_end(void)
{
	match_assert(THIS_FILE, 92, render_debug_globals.active);

	render_debug_globals.active = false;
	rasterizer_debug_immediate_end();
	rasterizer_debug_draw();

	profile_attribute_exit_private(_profile_system_render, _profile_render_subsystem_debug);
}

void render_debug_group_begin(real_point3d const *centroid)
{
	real_vector3d v;

	match_assert(THIS_FILE, 110, render_debug_globals.group_level<MAXIMUM_RENDER_DEBUG_GROUP_LEVELS);

	vector_from_points3d(&render.camera.position, centroid, &v);

	if (render_debug_globals.group_level == 0)
	{
		render_debug_globals.group_key = MAX(0.0f, dot_product3d(&render.camera.forward, &v));
	}

	render_debug_globals.group_ids[render_debug_globals.group_level]++;
	render_debug_globals.group_level++;
}

void render_debug_group_end(void)
{
	match_assert(THIS_FILE, 129, render_debug_globals.group_level>0);

	render_debug_globals.group_level--;
}

real_argb_color const *render_debug_random_color(real_argb_color *color)
{
	return render_debug_unique_color(_random(get_global_local_random_seed_address(), THIS_FILE, 139), color);
}

real_argb_color const *render_debug_unique_color(long index, real_argb_color *color)
{
	match_assert(THIS_FILE, 146, color);

	*color = global_render_debug_colors[abs(index) % (long)NUMBEROF(global_render_debug_colors)];

	return color;
}

void render_debug_vertex(real_point3d const *position, real size, real_argb_color const *color)
{
	real_point3d point0;
	real_point3d point1;

	match_assert(THIS_FILE, 160, position);
	match_assert(THIS_FILE, 161, size>0.0f);

	point_from_line3d(position, global_forward3d, -size, &point0);
	point_from_line3d(position, global_forward3d, size, &point1);
	render_debug_line(&point0, &point1, color);

	point_from_line3d(position, global_left3d, -size, &point0);
	point_from_line3d(position, global_left3d, size, &point1);
	render_debug_line(&point0, &point1, color);

	point_from_line3d(position, global_up3d, -size, &point0);
	point_from_line3d(position, global_up3d, size, &point1);
	render_debug_line(&point0, &point1, color);
}

void render_debug_vector(real_point3d const *position, real_vector3d const *forward, real length, real_argb_color const *color)
{
	real_point3d point;

	match_assert(THIS_FILE, 186, position);
	match_assert(THIS_FILE, 187, forward);
	match_assert(THIS_FILE, 188, length>0.0f);

	point_from_line3d(position, forward, length, &point);
	render_debug_line(position, &point, color);
}

void render_debug_line(real_point3d const *position0, real_point3d const *position1, real_argb_color const *color)
{
	match_assert(THIS_FILE, 203, position0);
	match_assert(THIS_FILE, 204, position1);

	if ((color && color->alpha < 1.0f) || !render_debug_globals.active)
	{
		rasterizer_debug_line(position0, position1, color);
	}
	else
	{
		rasterizer_debug_immediate_line(position0, position1, color ? &color->rgb : NULL, NULL);
	}
}

void render_debug_line_shaded(real_point3d const *position0, real_point3d const *position1, real_argb_color const *color0, real_argb_color const *color1)
{
	match_assert(THIS_FILE, 225, position0);
	match_assert(THIS_FILE, 226, position1);
	match_assert(THIS_FILE, 227, color0);
	match_assert(THIS_FILE, 228, color1);

	if (color0->alpha < 1.0f || color1->alpha < 1.0f || !render_debug_globals.active)
	{
		rasterizer_debug_line_shaded(position0, position1, color0, color1);
	}
	else
	{
		rasterizer_debug_immediate_line(position0, position1, &color0->rgb, &color1->rgb);
	}
}

void render_debug_triangle(real_point3d const *position0, real_point3d const *position1, real_point3d const *position2, real_argb_color const *color)
{
	match_assert(THIS_FILE, 249, position0);
	match_assert(THIS_FILE, 250, position1);
	match_assert(THIS_FILE, 251, position2);

	if (color->alpha < 1.0f || !render_debug_globals.active)
	{
		rasterizer_debug_triangle(position0, position1, position2, color);
	}
	else
	{
		rasterizer_debug_immediate_triangle(position0, position1, position2, color ? &color->rgb : NULL, NULL, NULL);
	}
}

void render_debug_triangle_outline(real_point3d const *position0, real_point3d const *position1, real_point3d const *position2, real_argb_color const *color)
{
	real_point3d center;

	match_assert(THIS_FILE, 274, position0);
	match_assert(THIS_FILE, 275, position1);
	match_assert(THIS_FILE, 276, position2);

	render_debug_compute_centroid_from_3_points(position0, position1, position2, &center);

	render_debug_line(position0, position1, color);
	render_debug_line(position1, position2, color);
	render_debug_line(position2, position0, color);
}

void render_debug_quadrilateral(real_point3d const *position0, real_point3d const *position1, real_point3d const *position2, real_point3d const *position3, real_argb_color const *color)
{
	real_point3d center;

	match_assert(THIS_FILE, 297, position0);
	match_assert(THIS_FILE, 298, position1);
	match_assert(THIS_FILE, 299, position2);
	match_assert(THIS_FILE, 300, position3);

	render_debug_compute_centroid_from_4_points(position0, position1, position2, position3, &center);

	render_debug_triangle(position0, position1, position2, color);
	render_debug_triangle(position0, position2, position3, color);
}

void render_debug_quadrilateral_outline(real_point3d const *position0, real_point3d const *position1, real_point3d const *position2, real_point3d const *position3, real_argb_color const *color)
{
	real_point3d center;

	match_assert(THIS_FILE, 320, position0);
	match_assert(THIS_FILE, 321, position1);
	match_assert(THIS_FILE, 322, position2);
	match_assert(THIS_FILE, 323, position3);

	render_debug_compute_centroid_from_4_points(position0, position1, position2, position3, &center);

	render_debug_line(position0, position1, color);
	render_debug_line(position1, position2, color);
	render_debug_line(position2, position3, color);
	render_debug_line(position3, position0, color);
}

void render_debug_polygon(real_point3d const *positions, long count, real_argb_color const *color)
{
	real_point3d center;
	long index;

	match_assert(THIS_FILE, 344, positions);
	match_assert(THIS_FILE, 345, count>=k_vertices_per_triangle_count);

	render_debug_compute_centroid_from_n_points(positions, count, &center);

	for (index = 1; index < count - 1; index++)
	{
		render_debug_triangle(&positions[0], &positions[index], &positions[index + 1], color);
	}
}

void render_debug_polygon_outline(real_point3d const *positions, long count, real_argb_color const *color)
{
	real_point3d center = *global_origin3d;
	long index;

	match_assert(THIS_FILE, 368, positions);
	match_assert(THIS_FILE, 369, count>=k_vertices_per_triangle_count);

	render_debug_compute_centroid_from_n_points(positions, count, &center);

	for (index = 0; index < count; index++)
	{
		render_debug_line(&positions[index], &positions[index + 1 < count ? index + 1 : 0], color);
	}
}

void render_debug_comment(char const *text, real_point3d const *position, real_argb_color const *color)
{
	match_assert(THIS_FILE, 389, text);
	match_assert(THIS_FILE, 390, position);

	match_vassert(THIS_FILE, 392, false, "unsupported render debug comment");
}

void render_debug_spray(void (*collision_proc)(collision_result *, void *), long collision_flags, long x_count, long y_count, void *context)
{
	real const k_collision_debug_length = 100.0f;
	real_rectangle2d bounds;
	real_vector3d basis[3];
	short x;
	short y;

	match_assert(THIS_FILE, 408, collision_proc);

	bounds = render.projection.projection_bounds;
	bounds.x0 = bounds.x0 / 2.0f;
	bounds.x1 = bounds.x1 / 2.0f;
	bounds.y0 = bounds.y0 / 2.0f;
	bounds.y1 = bounds.y1 / 2.0f;

	set_real_vector3d(&basis[0], (bounds.x1 - bounds.x0) * k_collision_debug_length / x_count, 0.0f, 0.0f);
	set_real_vector3d(&basis[1], 0.0f, (bounds.y1 - bounds.y0) * k_collision_debug_length / y_count, 0.0f);
	set_real_vector3d(&basis[2], k_collision_debug_length * bounds.x0, k_collision_debug_length * bounds.y0, -k_collision_debug_length);

	matrix4x3_transform_vector(&render.projection.view_to_world, &basis[0], &basis[0]);
	matrix4x3_transform_vector(&render.projection.view_to_world, &basis[1], &basis[1]);
	matrix4x3_transform_vector(&render.projection.view_to_world, &basis[2], &basis[2]);

	for (y = 0; y < y_count; y++)
	{
		for (x = 0; x < x_count; x++)
		{
			real_vector3d cast_direction;
			collision_result collision;

			cast_direction.i = x * basis[0].i + y * basis[1].i + basis[2].i;
			cast_direction.j = x * basis[0].j + y * basis[1].j + basis[2].j;
			cast_direction.k = x * basis[0].k + y * basis[1].k + basis[2].k;

			if (collision_test_vector(collision_flags, &render.camera.position, &cast_direction, NONE, &collision))
			{
				collision_proc(&collision, context);
			}
		}
	}
}

/* ---------- private code */

static void render_debug_compute_centroid_from_3_points(real_point3d const *point0, real_point3d const *point1, real_point3d const *point2, real_point3d *result)
{
	real_rectangle3d box;

	render_debug_start_box(&box, point0);
	render_debug_expand_box(&box, point1);
	render_debug_expand_box(&box, point2);
	render_debug_compute_centroid_from_box(&box, result);
}

static void render_debug_start_box(real_rectangle3d *box, real_point3d const *point)
{
	match_assert(THIS_FILE, 453, box);
	match_assert(THIS_FILE, 454, point);

	box->x0 = box->x1 = point->x;
	box->y0 = box->y1 = point->y;
	box->z0 = box->z1 = point->z;
}

static void render_debug_expand_box(real_rectangle3d *box, real_point3d const *point)
{
	match_assert(THIS_FILE, 467, box);
	match_assert(THIS_FILE, 468, point);

	box->x0 = MIN(point->x, box->x0);
	box->x1 = MAX(point->x, box->x1);
	box->y0 = MIN(point->y, box->y0);
	box->y1 = MAX(point->y, box->y1);
	box->z0 = MIN(point->z, box->z0);
	box->z1 = MAX(point->z, box->z1);
}

static void render_debug_compute_centroid_from_box(real_rectangle3d const *box, real_point3d *result)
{
	match_assert(THIS_FILE, 481, box);
	match_assert(THIS_FILE, 482, result);

	result->x = (box->x0 + box->x1) / 2.0f;
	result->y = (box->y0 + box->y1) / 2.0f;
	result->z = (box->z0 + box->z1) / 2.0f;
}

static void render_debug_compute_centroid_from_4_points(real_point3d const *point0, real_point3d const *point1, real_point3d const *point2, real_point3d const *point3, real_point3d *result)
{
	real_rectangle3d box;

	render_debug_start_box(&box, point0);
	render_debug_expand_box(&box, point1);
	render_debug_expand_box(&box, point2);
	render_debug_expand_box(&box, point3);
	render_debug_compute_centroid_from_box(&box, result);
}

static void render_debug_compute_centroid_from_n_points(real_point3d const *points, long count, real_point3d *result)
{
	real_rectangle3d box;
	long index;

	match_assert(THIS_FILE, 533, points);
	match_assert(THIS_FILE, 534, count>=k_vertices_per_quadrilateral_count);
	match_assert(THIS_FILE, 535, result);

	render_debug_start_box(&box, &points[0]);

	for (index = 1; index < count; index++)
	{
		render_debug_expand_box(&box, &points[index]);
	}

	render_debug_compute_centroid_from_box(&box, result);
}
