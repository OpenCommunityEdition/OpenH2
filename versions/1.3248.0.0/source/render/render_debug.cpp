#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#undef memset
#undef memcpy
#include "cseries/profile.h"
#include "cseries/sort.h"
#include "interface/interface.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "physics/collisions.h"
#include "rasterizer/rasterizer_debug.h"
#include "rasterizer/rasterizer_text.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "render/render_debug.h"
#include "render/render_visibility.h"
#include "text/draw_string.h"
#include "text/unicode.h"

#include <new>
#include <stdarg.h>

// These debug cache arguments are scalars and pointers passed in 8-byte x64 slots.
#ifndef va_arg
#define va_arg(list, type) (*(type *)(((list) += 8) - 8))
#endif

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\render\\render_debug.cpp"

enum
{
	QUARTER_CIRCLE_DIVISIONS = 4,
	HALF_CIRCLE_DIVISIONS = 8,
	THREE_QUARTER_CIRCLE_DIVISIONS = 12,
	CIRCLE_DIVISIONS = 16,

	MAXIMUM_RENDER_DEBUG_GROUP_LEVELS = 2,
	MAXIMUM_CACHE_STRING_LENGTH = 8191,
	MAXIMUM_DEBUG_CACHE_COUNT = 4096
};

enum
{
	_cache_entry_type_circle = 0,
	_cache_entry_type_point,
	_cache_entry_type_line,
	_cache_entry_type_sphere,
	_cache_entry_type_cylinder,
	_cache_entry_type_pill,
	_cache_entry_type_box,
	_cache_entry_type_box_outline,
	_cache_entry_type_triangle,
	_cache_entry_type_string,
	_cache_entry_type_string_at_point,
	_cache_entry_type_box2d_outline,
	NUMBER_OF_CACHE_ENTRY_TYPES
};

enum
{
	_cache_layer_opaque = 0,
	_cache_layer_transparent,
	k_cache_layer_count
};

enum
{
	k_box_corner_count = 8,
	k_box_edge_count = 12,
	k_box_face_count = 6,
	k_box_face_point_count = 4
};

/* ---------- types */

struct cache_entry
{
	short type;
	short layer;
	real sort_key;

	union
	{
		struct
		{
			real_plane3d plane;
			short projection_axis;
			bool projection_sign;
			real_point2d center;
			real radius;
			real_argb_color color;
			real offset;
		} circle;

		struct
		{
			real_point3d point;
			real size;
			real_argb_color color;
		} point;

		struct
		{
			real_point3d point0;
			real_point3d point1;
			real_argb_color color0;
			real_argb_color color1;
		} line;

		struct
		{
			real_point3d center;
			real radius;
			real_argb_color color;
		} sphere;

		struct
		{
			real_point3d base;
			real_vector3d height;
			real width;
			real_argb_color color;
		} cylinder;

		struct
		{
			real_point3d base;
			real_vector3d height;
			real width;
			real_argb_color color;
		} pill;

		struct
		{
			real_rectangle3d bounds;
			real_argb_color color;
		} box;

		struct
		{
			real_point3d point0;
			real_point3d point1;
			real_point3d point2;
			real_argb_color color;
		} triangle;

		struct
		{
			char const *string;
			short tab_stops[k_maximum_number_of_tab_stops];
			short tab_stop_count;
		} string;

		struct
		{
			char const *string;
			real_point3d point;
			real_argb_color color;
		} string_at_point;

		struct
		{
			real_rectangle2d bounds;
			real_argb_color color;
		} box2d_outline;
	};
};

struct s_render_debug_globals
{
	bool active;
	bool drawing_cached_geometry;
	real group_key;
	long group_ids[MAXIMUM_RENDER_DEBUG_GROUP_LEVELS];
	long group_level;
	short cache_count;
	short game_tick_cache_count;
	bool inside_game_tick;
	cache_entry cache[MAXIMUM_DEBUG_CACHE_COUNT];
	short cache_string_length;
	short game_tick_cache_string_length;
	char cache_string[MAXIMUM_CACHE_STRING_LENGTH + 1];
	byte unknown_tail[0x10];
};

static_assert(sizeof(s_render_debug_globals) == 0x42038, "render debug cache size");

/* ---------- prototypes */

static void render_debug_cache_sort(void);
static bool render_debug_cache_sort_function(void const *p0, void const *p1, void const *user_data);
static void render_debug_cache_draw(bool render_game_tick_cache);
static void render_debug_string_immediate(short const *tab_stops, short tab_stop_count, char const *string);
static void render_debug_string_at_point_immediate(real_point3d const *point, char const *string, real_argb_color const *color);
static bool render_debug_draw_immediately(real_argb_color const *color);
static bool render_debug_cache_currently_drawing(void);
static void render_debug_add_cache_entry(short type, ...);
static char const *render_debug_add_cache_string(char const *string);
static void render_debug_build_circle_points(real radius, real_point2d *points);
static void render_debug_build_pill_points(real_point3d const *base, real_vector3d const *height, real width, real_point3d *xy_top_points, real_point3d *xy_bottom_points, real_point3d *yz_top_points, real_point3d *yz_bottom_points, real_point3d *zx_top_points, real_point3d *zx_bottom_points);
static real build_height_matrix(real_point3d const *base, real_vector3d const *height, real_matrix4x3 *matrix);

/* ---------- globals */

long type_list[NUMBER_OF_CACHE_ENTRY_TYPES] =
{
	_rasterizer_debug_line,
	_rasterizer_debug_line,
	_rasterizer_debug_line,
	_rasterizer_debug_line,
	_rasterizer_debug_line,
	_rasterizer_debug_line,
	_rasterizer_debug_triangle,
	_rasterizer_debug_line,
	_rasterizer_debug_triangle,
	_rasterizer_debug_string,
	_rasterizer_debug_string,
	_rasterizer_debug_line
};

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
	memset(&render_debug_globals, 0, sizeof(render_debug_globals));
}

void render_debug_begin(bool render_game_tick_cache)
{

	match_assert(THIS_FILE, 273, !render_debug_globals.active);

	render_debug_globals.active = true;
	rasterizer_debug_begin(true);
}

void render_debug_end(bool render_game_tick_cache)
{
	match_assert(THIS_FILE, 284, render_debug_globals.active);

	render_debug_cache_sort();
	render_debug_cache_draw(render_game_tick_cache);
	rasterizer_debug_end();
	render_debug_globals.active = false;

}

bool render_debug_active(void)
{
	return render_debug_globals.active;
}

void render_debug_group_begin(real_point3d const *centroid)
{
	real_vector3d v;

	match_assert(THIS_FILE, 311, render_debug_globals.group_level<MAXIMUM_RENDER_DEBUG_GROUP_LEVELS);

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
	match_assert(THIS_FILE, 331, render_debug_globals.group_level>0);

	render_debug_globals.group_level--;
}

void render_debug_notify_game_tick_begin(void)
{
	match_assert(THIS_FILE, 341, !render_debug_globals.inside_game_tick);

	render_debug_globals.inside_game_tick = true;
	render_debug_globals.cache_count = 0;
	render_debug_globals.game_tick_cache_count = 0;
	render_debug_globals.cache_string_length = 0;
	render_debug_globals.game_tick_cache_string_length = 0;
	render_debug_globals.cache_string[0] = '\0';
}

void render_debug_notify_game_tick_end(void)
{
	match_assert(THIS_FILE, 354, render_debug_globals.inside_game_tick);

	render_debug_globals.inside_game_tick = false;
	render_debug_globals.game_tick_cache_count = render_debug_globals.cache_count;
	render_debug_globals.game_tick_cache_string_length = render_debug_globals.cache_string_length;
}

real_argb_color const *render_debug_random_color(real_argb_color *color)
{
	return render_debug_unique_color(_random(get_local_random_seed_address(), NULL, THIS_FILE, 363), color);
}

real_argb_color const *render_debug_unique_color(long index, real_argb_color *color)
{
	match_assert(THIS_FILE, 370, color);

	*color = global_render_debug_colors[abs(index) % (long)NUMBEROF(global_render_debug_colors)];

	return color;
}

void render_debug_spray(void (*collision_proc)(collision_result *, void *), long collision_flags, long x_count, long y_count, void *context)
{
	real const k_collision_debug_length = 100.0f;
	real_vector3d basis[3];
	short x;
	short y;
	real_rectangle2d bounds;

	match_assert(THIS_FILE, 387, collision_proc);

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
			collision_result collision;
			real_vector3d cast_direction;

			cast_direction.i = x * basis[0].i + y * basis[1].i + basis[2].i;
			cast_direction.j = x * basis[0].j + y * basis[1].j + basis[2].j;
			cast_direction.k = x * basis[0].k + y * basis[1].k + basis[2].k;

			if (collision_test_vector(collision_flags, &render.camera.position, &cast_direction, NONE, NONE, &collision))
			{
				collision_proc(&collision, context);
			}
		}
	}
}

void render_debug_point2d(bool immediate, real_plane3d const *plane, short projection_axis, bool projection_sign, real_point2d const *point, real size, real_argb_color const *color, real offset)
{
	match_assert(THIS_FILE, 440, plane);
	match_assert(THIS_FILE, 441, point);
	match_assert(THIS_FILE, 442, color);

	real_point3d q;

	project_point2d(point, plane, projection_axis, projection_sign, &q);
	q.n[projection_axis] += projection_sign ? offset : -offset;

	render_debug_point(immediate, &q, size, color);
}

void render_debug_line2d(bool immediate, real_plane3d const *plane, short projection_axis, bool projection_sign, real_point2d const *p0, real_point2d const *p1, real_argb_color const *color, real offset)
{
	match_assert(THIS_FILE, 463, plane);
	match_assert(THIS_FILE, 464, p0);
	match_assert(THIS_FILE, 465, p1);
	match_assert(THIS_FILE, 466, color);

	real_point3d q0;
	real_point3d q1;

	project_point2d(p0, plane, projection_axis, projection_sign, &q0);
	project_point2d(p1, plane, projection_axis, projection_sign, &q1);
	q0.n[projection_axis] += projection_sign ? offset : -offset;
	q1.n[projection_axis] += projection_sign ? offset : -offset;

	render_debug_line(immediate, &q0, &q1, color);
}

void render_debug_vector2d(bool immediate, real_plane3d const *plane, short projection_axis, bool projection_sign, real_point2d const *point, real_vector2d const *vector, real size, real_argb_color const *color, real offset)
{
	match_assert(THIS_FILE, 490, plane);
	match_assert(THIS_FILE, 491, point);
	match_assert(THIS_FILE, 492, vector);
	match_assert(THIS_FILE, 493, color);

	real_point2d point1;

	point_from_line2d(point, vector, size, &point1);

	render_debug_line2d(immediate, plane, projection_axis, projection_sign, point, &point1, color, offset);
}

void render_debug_circle(bool immediate, real_plane3d const *plane, short projection_axis, bool projection_sign, real_point2d const *center, real radius, real_argb_color const *color, real offset)
{
	match_assert(THIS_FILE, 511, plane);
	match_assert(THIS_FILE, 512, center);
	match_assert(THIS_FILE, 513, color);

	if (render_debug_draw_immediately(color))
	{
		real_point2d points[CIRCLE_DIVISIONS + 1];
		short segment_index;

		render_debug_build_circle_points(radius, points);

		for (segment_index = 0; segment_index < CIRCLE_DIVISIONS; segment_index++)
		{
			real_point2d const *p0 = &points[segment_index];
			real_point2d const *p1 = &points[segment_index + 1];
			real_point2d q0;
			real_point2d q1;

			set_real_point2d(&q0, center->x + p0->x, center->y + p0->y);
			set_real_point2d(&q1, center->x + p1->x, center->y + p1->y);

			render_debug_line2d(true, plane, projection_axis, projection_sign, &q0, &q1, color, offset);
		}
	}
	else
	{
		/* an original bug: the offset is missing, but render_debug_add_cache_entry reads one */
		render_debug_add_cache_entry(_cache_entry_type_circle, plane, projection_axis, projection_sign, center, radius, color);
	}
}

void render_debug_circle(bool immediate, real_point3d const *center, real_vector3d const *normal, real radius, real_argb_color const *color)
{
	real_matrix4x3 transform;

	match_assert(THIS_FILE, 551, center != NULL);
	match_assert(THIS_FILE, 552, normal != NULL);

	transform.forward = *normal;
	generate_up_vector3d(&transform.forward, &transform.up);
	cross_product3d(&transform.up, &transform.forward, &transform.left);
	transform.position = *global_origin3d;
	transform.scale = 1.0f;

	match_assert_valid_real_matrix4x3(THIS_FILE, 560, &transform);

	{
		real_point2d points[CIRCLE_DIVISIONS + 1];

		render_debug_build_circle_points(radius, points);

		for (long point_index = 0; point_index < CIRCLE_DIVISIONS; point_index++)
		{
			real_point3d p0;
			real_point3d p1;

			set_real_point3d(&p0, 0.0f, points[point_index].x, points[point_index].y);
			set_real_point3d(&p1, 0.0f, points[point_index + 1].x, points[point_index + 1].y);
			matrix4x3_transform_point(&transform, &p0, &p0);
			matrix4x3_transform_point(&transform, &p1, &p1);

			p0.x += center->x;
			p0.y += center->y;
			p0.z += center->z;
			p1.x += center->x;
			p1.y += center->y;
			p1.z += center->z;

			render_debug_line(immediate, &p0, &p1, color);
		}
	}
}

void render_debug_point(bool immediate, real_point3d const *point, real size, real_argb_color const *color)
{
	match_assert(THIS_FILE, 597, point);
	match_assert(THIS_FILE, 598, color);

	if (render_debug_draw_immediately(color))
	{
		real_point3d points[6];
		short line_index;

		size *= 0.5f;
		set_real_point3d(&points[0], point->x - size, point->y, point->z);
		set_real_point3d(&points[1], point->x + size, point->y, point->z);
		set_real_point3d(&points[2], point->x, point->y - size, point->z);
		set_real_point3d(&points[3], point->x, point->y + size, point->z);
		set_real_point3d(&points[4], point->x, point->y, point->z - size);
		set_real_point3d(&points[5], point->x, point->y, point->z + size);

		for (line_index = 0; line_index < (short)NUMBEROF(points); line_index += 2)
		{
			render_debug_line(true, &points[line_index], &points[line_index + 1], color);
		}
	}
	else
	{
		render_debug_add_cache_entry(_cache_entry_type_point, point, size, color);
	}
}

void render_debug_line(bool immediate, real_point3d const *point0, real_point3d const *point1, real_argb_color const *color)
{
	match_assert(THIS_FILE, 633, point0);
	match_assert(THIS_FILE, 634, point1);
	match_assert(THIS_FILE, 635, color);

	if (render_debug_draw_immediately(color))
	{
		rasterizer_debug_line(point0, point1, color, color);
	}
	else
	{
		render_debug_add_cache_entry(_cache_entry_type_line, point0, point1, color, color);
	}
}

void render_debug_line_shaded(bool immediate, real_point3d const *point0, real_point3d const *point1, real_argb_color const *color0, real_argb_color const *color1)
{
	match_assert(THIS_FILE, 656, point0);
	match_assert(THIS_FILE, 657, point1);
	match_assert(THIS_FILE, 658, color0);
	match_assert(THIS_FILE, 659, color1);

	if (render_debug_draw_immediately(color0) && render_debug_draw_immediately(color1))
	{
		rasterizer_debug_line(point0, point1, color0, color1);
	}
	else
	{
		render_debug_add_cache_entry(_cache_entry_type_line, point0, point1, color0, color1);
	}
}

void render_debug_line_unclipped(bool immediate, real_point3d const *point0, real_point3d const *point1, real_argb_color const *color)
{
	real_point3d points[2];
	real_vector3d camera_vectors[2];
	real distance;

	match_assert(THIS_FILE, 684, point0);
	match_assert(THIS_FILE, 685, point1);

	points[0] = *point0;
	points[1] = *point1;

	vector_from_points3d(&render.camera.position, &points[0], &camera_vectors[0]);
	vector_from_points3d(&render.camera.position, &points[1], &camera_vectors[1]);

	distance = MAX(magnitude3d(&camera_vectors[0]), magnitude3d(&camera_vectors[1]));

	if (distance > 0.5f * render.camera.z_far)
	{
		real scale = 0.5f * render.camera.z_far / distance;

		point_from_line3d(&render.camera.position, &camera_vectors[0], scale, &points[0]);
		point_from_line3d(&render.camera.position, &camera_vectors[1], scale, &points[1]);
	}

	render_debug_line(immediate, &points[0], &points[1], color);
}

void render_debug_line_non_occluded(bool immediate, real_point3d const *point0, real_point3d const *point1, real_argb_color const *color)
{
	real_point3d points[2];
	real_vector3d camera_vectors[2];
	real distance;

	match_assert(THIS_FILE, 718, point0);
	match_assert(THIS_FILE, 719, point1);

	points[0] = *point0;
	points[1] = *point1;

	vector_from_points3d(&render.camera.position, &points[0], &camera_vectors[0]);
	vector_from_points3d(&render.camera.position, &points[1], &camera_vectors[1]);

	distance = MAX(magnitude3d(&camera_vectors[0]), magnitude3d(&camera_vectors[1]));

	if (distance > 0.5f * render.camera.z_near)
	{
		real scale = 0.5f * render.camera.z_near / distance;

		point_from_line3d(&render.camera.position, &camera_vectors[0], scale, &points[0]);
		point_from_line3d(&render.camera.position, &camera_vectors[1], scale, &points[1]);
	}

	render_debug_line(immediate, &points[0], &points[1], color);
}

void render_debug_vector(bool immediate, real_point3d const *point, real_vector3d const *vector, real size, real_argb_color const *color)
{
	match_assert(THIS_FILE, 751, point);
	match_assert(THIS_FILE, 752, vector);
	match_assert(THIS_FILE, 753, color);

	real_point3d point1;

	point_from_line3d(point, vector, size, &point1);

	render_debug_line(immediate, point, &point1, color);
}

void render_debug_tick(bool immediate, real_point3d const *point, real_vector3d const *tick_vector, real tick_size, real_argb_color const *color)
{
	real_point3d q0;
	real_point3d q1;

	point_from_line3d(point, tick_vector, tick_size, &q0);
	point_from_line3d(point, tick_vector, -tick_size, &q1);

	render_debug_line(immediate, &q0, &q1, color);
}

void render_debug_line_offset(bool immediate, real_point3d const *p0, real_point3d const *p1, real_argb_color const *color, real offset)
{
	real_point3d q0;
	real_point3d q1;

	point_from_line3d(p0, global_up3d, offset, &q0);
	point_from_line3d(p1, global_up3d, offset, &q1);

	render_debug_line(immediate, &q0, &q1, color);
}

void render_debug_vectors(bool immediate, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, real size)
{
	real_matrix4x3 matrix;

	matrix4x3_from_point_and_vectors(&matrix, position, forward, up);
	render_debug_matrix(immediate, &matrix, size);
}

void render_debug_quaternion(bool immediate, real_point3d const *position, real_quaternion const *rotation, real size)
{
	real_matrix4x3 matrix;

	matrix4x3_from_point_and_quaternion(&matrix, position, rotation);
	render_debug_matrix(immediate, &matrix, size);
}

void render_debug_matrix(bool immediate, real_matrix4x3 const *matrix, real size)
{
	render_debug_vector(immediate, &matrix->position, &matrix->forward, size * matrix->scale, global_real_argb_red);
	render_debug_vector(immediate, &matrix->position, &matrix->left, size * matrix->scale, global_real_argb_green);
	render_debug_vector(immediate, &matrix->position, &matrix->up, size * matrix->scale, global_real_argb_blue);
}

void render_debug_matrix3x3(bool immediate, real_matrix3x3 const *matrix, real_point3d const *position, real size)
{
	render_debug_vector(immediate, position, &matrix->basis[0], size, global_real_argb_red);
	render_debug_vector(immediate, position, &matrix->basis[1], size, global_real_argb_green);
	render_debug_vector(immediate, position, &matrix->basis[2], size, global_real_argb_blue);
}

void render_debug_triangle(bool immediate, real_point3d const *point0, real_point3d const *point1, real_point3d const *point2, real_argb_color const *color)
{
	match_assert(THIS_FILE, 856, point0);
	match_assert(THIS_FILE, 857, point1);
	match_assert(THIS_FILE, 858, point2);
	match_assert(THIS_FILE, 859, color);

	if (render_debug_draw_immediately(color))
	{
		rasterizer_debug_triangle(point0, point1, point2, color, NULL, NULL);
	}
	else
	{
		render_debug_add_cache_entry(_cache_entry_type_triangle, point0, point1, point2, color);
	}
}

void render_debug_triangle_outline(bool immediate, real_point3d const *point0, real_point3d const *point1, real_point3d const *point2, real_argb_color const *color)
{
	match_assert(THIS_FILE, 880, point0);
	match_assert(THIS_FILE, 881, point1);
	match_assert(THIS_FILE, 882, point2);

	render_debug_line(immediate, point0, point1, color);
	render_debug_line(immediate, point1, point2, color);
	render_debug_line(immediate, point2, point0, color);
}

void render_debug_quadrilateral(bool immediate, real_point3d const *point0, real_point3d const *point1, real_point3d const *point2, real_point3d const *point3, real_argb_color const *color)
{
	match_assert(THIS_FILE, 899, point0);
	match_assert(THIS_FILE, 900, point1);
	match_assert(THIS_FILE, 901, point2);
	match_assert(THIS_FILE, 902, point3);
	match_assert(THIS_FILE, 903, color);

	render_debug_triangle(immediate, point0, point1, point2, color);
	render_debug_triangle(immediate, point0, point2, point3, color);
}

void render_debug_sphere(bool immediate, real_point3d const *center, real radius, real_argb_color const *color)
{
	match_assert(THIS_FILE, 917, center);
	match_assert(THIS_FILE, 918, color);

	if (render_debug_draw_immediately(color))
	{
		if (render_sphere_visible(center, radius))
		{
			real_point2d points[CIRCLE_DIVISIONS + 1];
			short segment_index;

			render_debug_build_circle_points(radius, points);

			for (segment_index = 0; segment_index < CIRCLE_DIVISIONS; segment_index++)
			{
				real_point2d const *p0 = &points[segment_index];
				real_point2d const *p1 = &points[segment_index + 1];
				real_point3d q0;
				real_point3d q1;

				set_real_point3d(&q0, center->x + p0->x, center->y + p0->y, center->z);
				set_real_point3d(&q1, center->x + p1->x, center->y + p1->y, center->z);
				render_debug_line(immediate, &q0, &q1, color);

				set_real_point3d(&q0, center->x + p0->y, center->y, center->z + p0->x);
				set_real_point3d(&q1, center->x + p1->y, center->y, center->z + p1->x);
				render_debug_line(immediate, &q0, &q1, color);

				set_real_point3d(&q0, center->x, center->y + p0->x, center->z + p0->y);
				set_real_point3d(&q1, center->x, center->y + p1->x, center->z + p1->y);
				render_debug_line(immediate, &q0, &q1, color);
			}
		}
	}
	else
	{
		render_debug_add_cache_entry(_cache_entry_type_sphere, center, radius, color);
	}
}

void render_debug_cylinder(bool immediate, real_point3d const *base, real_vector3d const *height, real width, real_argb_color const *color)
{
	match_assert(THIS_FILE, 965, base);
	match_assert(THIS_FILE, 966, height);
	match_assert(THIS_FILE, 967, color);

	if (render_debug_draw_immediately(color))
	{
		real_point3d top_points[CIRCLE_DIVISIONS + 1];
		real_point3d bottom_points[CIRCLE_DIVISIONS + 1];
		short segment_index;

		render_debug_build_pill_points(base, height, width, bottom_points, top_points, NULL, NULL, NULL, NULL);

		for (segment_index = 0; segment_index < CIRCLE_DIVISIONS; segment_index++)
		{
			render_debug_line(immediate, &top_points[segment_index], &top_points[segment_index + 1], color);
			render_debug_line(immediate, &bottom_points[segment_index], &bottom_points[segment_index + 1], color);
		}

		for (segment_index = 0; segment_index < CIRCLE_DIVISIONS; segment_index += QUARTER_CIRCLE_DIVISIONS)
		{
			render_debug_line(immediate, &top_points[segment_index], &bottom_points[segment_index], color);
		}

		for (segment_index = 0; segment_index < HALF_CIRCLE_DIVISIONS; segment_index += QUARTER_CIRCLE_DIVISIONS)
		{
			render_debug_line(immediate, &top_points[segment_index], &top_points[segment_index + HALF_CIRCLE_DIVISIONS], color);
			render_debug_line(immediate, &bottom_points[segment_index], &bottom_points[segment_index + HALF_CIRCLE_DIVISIONS], color);
		}
	}
	else
	{
		render_debug_add_cache_entry(_cache_entry_type_cylinder, base, height, width, color);
	}
}

void render_debug_pill(bool immediate, real_point3d const *base, real_vector3d const *height, real width, real_argb_color const *color)
{
	match_assert(THIS_FILE, 1013, base);
	match_assert(THIS_FILE, 1014, height);
	match_assert(THIS_FILE, 1015, color);

	if (render_debug_draw_immediately(color))
	{
		real_point3d xy_top_points[CIRCLE_DIVISIONS + 1];
		real_point3d xy_bottom_points[CIRCLE_DIVISIONS + 1];
		real_point3d yz_top_points[HALF_CIRCLE_DIVISIONS + 1];
		real_point3d yz_bottom_points[HALF_CIRCLE_DIVISIONS + 1];
		real_point3d zx_top_points[HALF_CIRCLE_DIVISIONS + 1];
		real_point3d zx_bottom_points[HALF_CIRCLE_DIVISIONS + 1];
		short segment_index;

		render_debug_build_pill_points(base, height, width, xy_top_points, xy_bottom_points, yz_top_points, yz_bottom_points, zx_top_points, zx_bottom_points);

		for (segment_index = 0; segment_index < CIRCLE_DIVISIONS; segment_index++)
		{
			render_debug_line(immediate, &xy_top_points[segment_index], &xy_top_points[segment_index + 1], color);
			render_debug_line(immediate, &xy_bottom_points[segment_index], &xy_bottom_points[segment_index + 1], color);
		}

		for (segment_index = 0; segment_index < CIRCLE_DIVISIONS; segment_index += QUARTER_CIRCLE_DIVISIONS)
		{
			render_debug_line(immediate, &xy_top_points[segment_index], &xy_bottom_points[segment_index], color);
		}

		for (segment_index = 0; segment_index < HALF_CIRCLE_DIVISIONS; segment_index++)
		{
			render_debug_line(immediate, &yz_top_points[segment_index], &yz_top_points[segment_index + 1], color);
			render_debug_line(immediate, &yz_bottom_points[segment_index], &yz_bottom_points[segment_index + 1], color);
			render_debug_line(immediate, &zx_top_points[segment_index], &zx_top_points[segment_index + 1], color);
			render_debug_line(immediate, &zx_bottom_points[segment_index], &zx_bottom_points[segment_index + 1], color);
		}
	}
	else
	{
		render_debug_add_cache_entry(_cache_entry_type_pill, base, height, width, color);
	}
}

void render_debug_box2d_outline(bool immediate, real_rectangle2d const *bounds, real_argb_color const *color)
{
	match_assert(THIS_FILE, 1065, bounds);
	match_assert(THIS_FILE, 1066, color);

	if (render_debug_draw_immediately(color))
	{
		real_point3d box_points[4];

		set_real_point3d(&box_points[0], bounds->x0, bounds->y0, -1.0f);
		set_real_point3d(&box_points[1], bounds->x1, bounds->y0, -1.0f);
		set_real_point3d(&box_points[2], bounds->x1, bounds->y1, -1.0f);
		set_real_point3d(&box_points[3], bounds->x0, bounds->y1, -1.0f);

		matrix4x3_transform_point(&render.projection.view_to_world, &box_points[0], &box_points[0]);
		matrix4x3_transform_point(&render.projection.view_to_world, &box_points[1], &box_points[1]);
		matrix4x3_transform_point(&render.projection.view_to_world, &box_points[2], &box_points[2]);
		matrix4x3_transform_point(&render.projection.view_to_world, &box_points[3], &box_points[3]);

		render_debug_polygon_edges(box_points, NUMBEROF(box_points), color);
	}
	else
	{
		render_debug_add_cache_entry(_cache_entry_type_box2d_outline, bounds, color);
	}
}

void render_debug_box(bool immediate, real_rectangle3d const *bounds, real_argb_color const *color)
{
	match_assert(THIS_FILE, 1097, bounds);
	match_assert(THIS_FILE, 1098, color);

	if (render_debug_draw_immediately(color))
	{
		real_point3d faces[k_box_face_count][k_box_face_point_count];
		rectangle3d_build_faces(bounds, k_box_face_count, faces);

		for (long face_index = 0; face_index < k_box_face_count; face_index++)
		{
			render_debug_quadrilateral(true, &faces[face_index][0], &faces[face_index][1], &faces[face_index][2], &faces[face_index][3], color);
		}
	}
	else
	{
		render_debug_add_cache_entry(_cache_entry_type_box, bounds, color);
	}
}

void render_debug_box_oriented(bool immediate, real_rectangle3d const *bounds, real_matrix4x3 const *matrix, real_argb_color const *color)
{
	real_point3d faces[k_box_face_count][k_box_face_point_count];
	rectangle3d_build_faces(bounds, k_box_face_count, faces);
	matrix4x3_transform_points(matrix, k_box_face_count * k_box_face_point_count, faces[0], faces[0]);

	for (long face_index = 0; face_index < k_box_face_count; face_index++)
	{
		render_debug_quadrilateral(immediate, &faces[face_index][0], &faces[face_index][1], &faces[face_index][2], &faces[face_index][3], color);
	}
}

void render_debug_box_outline(bool immediate, real_rectangle3d const *bounds, real_argb_color const *color)
{
	match_assert(THIS_FILE, 1144, bounds);
	match_assert(THIS_FILE, 1145, color);
	match_assert_valid_real_argb_color(THIS_FILE, 1146, color);

	if (render_debug_draw_immediately(color))
	{
		real_point3d edges[k_box_edge_count][2];
		rectangle3d_build_edges(bounds, k_box_edge_count, edges);

		for (long edge_index = 0; edge_index < k_box_edge_count; edge_index++)
		{
			render_debug_line(true, &edges[edge_index][0], &edges[edge_index][1], color);
		}
	}
	else
	{
		render_debug_add_cache_entry(_cache_entry_type_box_outline, bounds, color);
	}
}

void render_debug_box_outline_oriented(bool immediate, real_rectangle3d const *bounds, real_matrix4x3 const *matrix, real_argb_color const *color)
{
	match_assert(THIS_FILE, 1178, bounds);
	match_assert(THIS_FILE, 1179, matrix);
	match_assert(THIS_FILE, 1180, color);

	real_point3d edges[k_box_edge_count][2];
	rectangle3d_build_edges(bounds, k_box_edge_count, edges);

	for (long edge_index = 0; edge_index < k_box_edge_count; edge_index++)
	{
		matrix4x3_transform_point(matrix, &edges[edge_index][0], &edges[edge_index][0]);
		matrix4x3_transform_point(matrix, &edges[edge_index][1], &edges[edge_index][1]);

		render_debug_line(immediate, &edges[edge_index][0], &edges[edge_index][1], color);
	}
}

void render_debug_box_outline_unclipped(bool immediate, real_rectangle3d const *bounds, real_argb_color const *color)
{
	real_point3d corners[k_box_corner_count];
	real_vector3d camera_vectors[k_box_corner_count];
	long corner_index;
	long distance = 0;

	match_assert(THIS_FILE, 1204, bounds);

	corners[0].x = bounds->x0;
	corners[0].y = bounds->y0;
	corners[0].z = bounds->z0;
	corners[1].x = bounds->x1;
	corners[1].y = bounds->y0;
	corners[1].z = bounds->z0;
	corners[2].x = bounds->x0;
	corners[2].y = bounds->y1;
	corners[2].z = bounds->z0;
	corners[3].x = bounds->x1;
	corners[3].y = bounds->y1;
	corners[3].z = bounds->z0;
	corners[4].x = bounds->x0;
	corners[4].y = bounds->y0;
	corners[4].z = bounds->z1;
	corners[5].x = bounds->x1;
	corners[5].y = bounds->y0;
	corners[5].z = bounds->z1;
	corners[6].x = bounds->x0;
	corners[6].y = bounds->y1;
	corners[6].z = bounds->z1;
	corners[7].x = bounds->x1;
	corners[7].y = bounds->y1;
	corners[7].z = bounds->z1;

	for (corner_index = 0; corner_index < k_box_corner_count; corner_index++)
	{
		vector_from_points3d(&render.camera.position, &corners[corner_index], &camera_vectors[corner_index]);
		distance = (long)MAX((real)distance, magnitude3d(&camera_vectors[corner_index]));
	}

	if ((real)distance > 0.5f * render.camera.z_far)
	{
		real scale = 0.5f * render.camera.z_far / (real)distance;

		for (corner_index = 0; corner_index < k_box_corner_count; corner_index++)
		{
			point_from_line3d(&render.camera.position, &camera_vectors[corner_index], scale, &corners[corner_index]);
		}
	}

	render_debug_line(immediate, &corners[0], &corners[1], color);
	render_debug_line(immediate, &corners[1], &corners[3], color);
	render_debug_line(immediate, &corners[3], &corners[2], color);
	render_debug_line(immediate, &corners[2], &corners[0], color);

	render_debug_line(immediate, &corners[4], &corners[5], color);
	render_debug_line(immediate, &corners[5], &corners[7], color);
	render_debug_line(immediate, &corners[7], &corners[6], color);
	render_debug_line(immediate, &corners[6], &corners[4], color);

	render_debug_line(immediate, &corners[0], &corners[4], color);
	render_debug_line(immediate, &corners[1], &corners[5], color);
	render_debug_line(immediate, &corners[2], &corners[6], color);
	render_debug_line(immediate, &corners[3], &corners[7], color);
}

void render_debug_polygon(real_point3d const *points, short point_count, real_argb_color const *color)
{
	if (point_count > 1)
	{
		match_assert(THIS_FILE, 1257, points);
		match_assert(THIS_FILE, 1258, color);

		for (short point_index = 1; point_index < point_count - 1; point_index++)
		{
			render_debug_triangle(true, points, &points[point_index], &points[point_index + 1], color);
		}
	}
}

void render_debug_polygon_edges(real_point3d const *points, short point_count, real_argb_color const *color)
{
	if (point_count > 1)
	{
		match_assert(THIS_FILE, 1278, points);
		match_assert(THIS_FILE, 1279, color);

		if (point_count > 2)
		{
			render_debug_line(true, &points[point_count - 1], points, color);

			for (short point_index = 1; point_index < point_count; point_index++)
			{
				render_debug_line(true, &points[point_index - 1], &points[point_index], color);
			}
		}
	}
}

void render_debug_k_graph(real_point3d const *points, short point_count, real_argb_color const *color)
{
	match_assert(THIS_FILE, 1303, points);
	match_assert(THIS_FILE, 1304, color);

	if (point_count > 2)
	{
		short point_index;
		short other_point_index;

		for (point_index = 0; point_index < point_count; point_index++)
		{
			for (other_point_index = point_index + 1; other_point_index < point_count; other_point_index++)
			{
				render_debug_line(true, &points[point_index], &points[other_point_index], color);
			}
		}
	}
}

void render_debug_cone_outline(bool immediate, real_point3d const *origin, real_vector3d const *center, real length_along_edge, real cone_angle, real_argb_color const *color)
{
	long const k_side_count = 10;

	real_vector3d circle_up;
	real_vector3d circle_left;
	real_point3d circle_center;
	real_point3d circle_corners[k_side_count];
	long corner_index;
	real circle_radius;
	real length_along_center;
	real_vector3d local_center = *center;

	normalize3d(&local_center);

	circle_radius = sinf(cone_angle) * length_along_edge;
	length_along_center = cosf(cone_angle) * length_along_edge;

	point_from_line3d(origin, &local_center, length_along_center, &circle_center);

	perpendicular3d(&local_center, &circle_up);
	normalize3d(&circle_up);

	cross_product3d(&circle_up, &local_center, &circle_left);
	normalize3d(&circle_left);

	for (corner_index = 0; corner_index < k_side_count; corner_index++)
	{
		real angle = (real)corner_index * (2.0f * _pi) / k_side_count;

		point_from_line3d(&circle_center, &circle_up, sine(angle) * circle_radius, &circle_corners[corner_index]);
		point_from_line3d(&circle_corners[corner_index], &circle_left, cosine(angle) * circle_radius, &circle_corners[corner_index]);
	}

	for (corner_index = 0; corner_index < k_side_count; corner_index++)
	{
		long next_corner_index = (corner_index + 1) % k_side_count;

		render_debug_line(immediate, &circle_corners[corner_index], &circle_corners[next_corner_index], color);
		render_debug_line(immediate, &circle_corners[corner_index], origin, color);
	}
}

void render_debug_string(char const *string)
{
	match_assert(THIS_FILE, 1370, string);
	render_debug_add_cache_entry(_cache_entry_type_string, string);
}

void render_debug_string_at_point(real_point3d const *point, char const *string, real_argb_color const *color)
{
	match_assert(THIS_FILE, 1416, point);
	match_assert(THIS_FILE, 1417, string);
	match_assert(THIS_FILE, 1418, color);

	render_debug_add_cache_entry(_cache_entry_type_string_at_point, string, point, color);
}

void render_debug_string_at_point(real_point3d const *point, wchar_t const *string, real_argb_color const *color)
{
	match_assert(THIS_FILE, 1416, point);
	match_assert(THIS_FILE, 1417, string);
	match_assert(THIS_FILE, 1418, color);

	/* One byte for each character is too little when the text is not plain ASCII. */
	utf8 *utf8_string;
	long utf8_string_size = wcslen(string) + 1;

	utf8_string = new utf8[utf8_string_size];
	match_assert(THIS_FILE, 1438, utf8_string);

	wchar_string_to_utf8_string(string, utf8_string, utf8_string_size);
	render_debug_add_cache_entry(_cache_entry_type_string_at_point, (char const *)utf8_string, point, color);

	delete[] utf8_string;
}

/* ---------- private code */

static void render_debug_cache_sort(void)
{
	if (render_debug_globals.cache_count > 0)
	{
		qsort_elements(render_debug_globals.cache, render_debug_globals.game_tick_cache_count, sizeof(cache_entry), render_debug_cache_sort_function, NULL);
		qsort_elements(&render_debug_globals.cache[render_debug_globals.game_tick_cache_count], render_debug_globals.cache_count - render_debug_globals.game_tick_cache_count, sizeof(cache_entry), render_debug_cache_sort_function, NULL);
	}
}

static bool render_debug_cache_sort_function(void const *p0, void const *p1, void const *user_data)
{
	cache_entry const *entry0 = (cache_entry const *)p0;
	cache_entry const *entry1 = (cache_entry const *)p1;

	if (entry0->layer < entry1->layer)
	{
		return false;
	}
	else if (entry0->layer > entry1->layer)
	{
		return true;
	}

	if (type_list[entry0->type] < type_list[entry1->type])
	{
		return false;
	}
	else if (type_list[entry0->type] > type_list[entry1->type])
	{
		return true;
	}

	if (entry0->sort_key < entry1->sort_key)
	{
		return false;
	}
	else if (entry0->sort_key > entry1->sort_key)
	{
		return true;
	}

	return false;
}

static void render_debug_cache_draw(bool render_game_tick_cache)
{
	long cache_start_index = render_game_tick_cache ? 0 : render_debug_globals.game_tick_cache_count;

	if (render_debug_globals.cache_count - cache_start_index > 0)
	{
		long current_layer = _cache_layer_opaque;
		long current_type = _rasterizer_debug_line;
		long current_type_count = 0;

		match_assert(THIS_FILE, 1652, !render_debug_globals.drawing_cached_geometry);
		render_debug_globals.drawing_cached_geometry = true;

		rasterizer_debug_end();
		rasterizer_debug_begin(true);
		rasterizer_debug_cached_type_begin(_rasterizer_debug_line);

		for (long entry_index = cache_start_index; entry_index < render_debug_globals.cache_count; entry_index++)
		{
			cache_entry const *entry = &render_debug_globals.cache[entry_index];

			if (entry->layer != current_layer)
			{
				rasterizer_debug_end();
				current_layer = entry->layer;
				rasterizer_debug_begin(current_layer == _cache_layer_opaque);
			}

			if (type_list[entry->type] != current_type)
			{
				rasterizer_debug_cached_type_end(current_type);
				current_type = type_list[entry->type];
				rasterizer_debug_cached_type_begin(current_type);
				current_type_count = 0;
			}

			current_type_count++;

			switch (entry->type)
			{
			case _cache_entry_type_circle:
				render_debug_circle(true, &entry->circle.plane, entry->circle.projection_axis, entry->circle.projection_sign, &entry->circle.center, entry->circle.radius, &entry->circle.color, entry->circle.offset);
				break;
			case _cache_entry_type_point:
				render_debug_point(true, &entry->point.point, entry->point.size, &entry->point.color);
				break;
			case _cache_entry_type_line:
				render_debug_line_shaded(true, &entry->line.point0, &entry->line.point1, &entry->line.color0, &entry->line.color1);
				break;
			case _cache_entry_type_sphere:
				render_debug_sphere(true, &entry->sphere.center, entry->sphere.radius, &entry->sphere.color);
				break;
			case _cache_entry_type_cylinder:
				render_debug_cylinder(true, &entry->cylinder.base, &entry->cylinder.height, entry->cylinder.width, &entry->cylinder.color);
				break;
			case _cache_entry_type_pill:
				render_debug_pill(true, &entry->pill.base, &entry->pill.height, entry->pill.width, &entry->pill.color);
				break;
			case _cache_entry_type_box:
				render_debug_box(true, &entry->box.bounds, &entry->box.color);
				break;
			case _cache_entry_type_box_outline:
				render_debug_box_outline(true, &entry->box.bounds, &entry->box.color);
				break;
			case _cache_entry_type_triangle:
				render_debug_triangle(true, &entry->triangle.point0, &entry->triangle.point1, &entry->triangle.point2, &entry->triangle.color);
				break;
			case _cache_entry_type_string:
				render_debug_string_immediate(entry->string.tab_stops, entry->string.tab_stop_count, entry->string.string);
				break;
			case _cache_entry_type_string_at_point:
				render_debug_string_at_point_immediate(&entry->string_at_point.point, entry->string_at_point.string, &entry->string_at_point.color);
				break;
			case _cache_entry_type_box2d_outline:
				render_debug_box2d_outline(true, &entry->box2d_outline.bounds, &entry->box2d_outline.color);
				break;
			default:
				match_halt(THIS_FILE, 1699);
				break;
			}
		}

		if (current_type_count != 0)
		{
			rasterizer_debug_cached_type_end(current_type);
		}

		render_debug_globals.drawing_cached_geometry = false;
	}

	render_debug_globals.cache_count = render_debug_globals.game_tick_cache_count;
	render_debug_globals.cache_string_length = render_debug_globals.game_tick_cache_string_length;
}

static void render_debug_string_immediate(short const *tab_stops, short tab_stop_count, char const *string)
{
	short old_tab_stops[k_maximum_number_of_tab_stops];
	short old_tab_stop_count = font_drawing_globals.tab_stop_count;

	if (old_tab_stop_count > 0)
	{
		match_assert(THIS_FILE, 1386, old_tab_stop_count*sizeof(short) <= sizeof(old_tab_stops));
		memcpy(old_tab_stops, font_drawing_globals.tab_stops, old_tab_stop_count * sizeof(short));
	}

	match_assert(THIS_FILE, 1390, string);

	draw_string_set_tab_stops(tab_stops, tab_stop_count);
#ifndef TAG_BUILD
	interface_set_bitmap_text_draw_mode(0, _text_style_plain, _text_justification_left, 0, 5, 0);
#endif
	rasterizer_debug_end();
	rasterizer_draw_string(NULL, NULL, NULL, 0, string);
	rasterizer_debug_begin(true);
	draw_string_set_tab_stops(old_tab_stops, old_tab_stop_count);
}

static void render_debug_string_at_point_immediate(real_point3d const *point, char const *string, real_argb_color const *color)
{
	real_point2d screen_point;

	match_assert(THIS_FILE, 1456, point);
	match_assert(THIS_FILE, 1457, string);
	match_assert(THIS_FILE, 1458, color);

	if (render_camera_world_to_screen(&render.camera, &render.projection, point, &screen_point))
	{
		rectangle2d bounds;
#ifdef TAG_BUILD
		real_argb_color draw_color;
		real_argb_color shadow_color;
#endif

		bounds.x0 = (short)(screen_point.x - render.camera.viewport_bounds.x0);
		bounds.y0 = (short)(screen_point.y - render.camera.viewport_bounds.y0);
		bounds.x1 = SHORT_MAX;
		bounds.y1 = SHORT_MAX;

#ifdef TAG_BUILD
		draw_color = *color;
		shadow_color.rgb = *global_real_rgb_black;
		shadow_color.alpha = draw_color.alpha;

		draw_string_set_draw_mode((e_font_id)0, _text_style_plain, _text_justification_left, 0, &draw_color, &shadow_color);
#else
		interface_set_bitmap_text_draw_mode(0, _text_style_plain, _text_justification_left, 0, 5, 0);
#endif
		draw_string_set_color(color);
		rasterizer_draw_string(&bounds, NULL, NULL, 0, string);
	}
}

static bool render_debug_draw_immediately(real_argb_color const *color)
{
	bool draw_immediate = false;

	if (render_debug_active())
	{
		if (color == NULL)
		{
			draw_immediate = true;
		}
		else if (render_debug_cache_currently_drawing())
		{
			draw_immediate = true;
		}
		else
		{
			draw_immediate = color->alpha >= 1.0f;
		}
	}

	return draw_immediate;
}

static bool render_debug_cache_currently_drawing(void)
{
	return render_debug_globals.drawing_cached_geometry;
}

static void render_debug_add_cache_entry(short type, ...)
{
	if (render_debug_globals.cache_count < MAXIMUM_DEBUG_CACHE_COUNT)
	{
		cache_entry *entry = &render_debug_globals.cache[render_debug_globals.cache_count++];
		bool discard_entry = false;
		real entry_alpha = 1.0f;
		real_point3d centroid = *global_origin3d;
		va_list arglist;

		va_start(arglist, type);

		switch (type)
		{
		case _cache_entry_type_circle:
			entry->circle.plane = *va_arg(arglist, real_plane3d const *);
			entry->circle.projection_axis = va_arg(arglist, short);
			entry->circle.projection_sign = va_arg(arglist, long) != 0;
			entry->circle.center = *va_arg(arglist, real_point2d const *);
			entry->circle.radius = (real)va_arg(arglist, double);
			entry->circle.color = *va_arg(arglist, real_argb_color const *);
			entry->circle.offset = (real)va_arg(arglist, double);
			entry_alpha = entry->circle.color.alpha;
			project_point2d(&entry->circle.center, &entry->circle.plane, entry->circle.projection_axis, entry->circle.projection_sign, &centroid);
			centroid.n[entry->circle.projection_axis] += entry->circle.projection_sign ? entry->circle.offset : -entry->circle.offset;
			break;
		case _cache_entry_type_point:
			entry->point.point = *va_arg(arglist, real_point3d const *);
			entry->point.size = (real)va_arg(arglist, double);
			entry->point.color = *va_arg(arglist, real_argb_color const *);
			entry_alpha = entry->point.color.alpha;
			centroid = entry->point.point;
			break;
		case _cache_entry_type_line:
			entry->line.point0 = *va_arg(arglist, real_point3d const *);
			entry->line.point1 = *va_arg(arglist, real_point3d const *);
			entry->line.color0 = *va_arg(arglist, real_argb_color const *);
			entry->line.color1 = *va_arg(arglist, real_argb_color const *);
			entry_alpha = MIN(entry->line.color0.alpha, entry->line.color1.alpha);
			midpoint3d(&entry->line.point0, &entry->line.point1, &centroid);
			break;
		case _cache_entry_type_sphere:
			entry->sphere.center = *va_arg(arglist, real_point3d const *);
			entry->sphere.radius = (real)va_arg(arglist, double);
			entry->sphere.color = *va_arg(arglist, real_argb_color const *);
			entry_alpha = entry->sphere.color.alpha;
			centroid = entry->sphere.center;
			break;
		case _cache_entry_type_cylinder:
			entry->cylinder.base = *va_arg(arglist, real_point3d const *);
			entry->cylinder.height = *va_arg(arglist, real_vector3d const *);
			entry->cylinder.width = (real)va_arg(arglist, double);
			entry->cylinder.color = *va_arg(arglist, real_argb_color const *);
			entry_alpha = entry->cylinder.color.alpha;
			point_from_line3d(&entry->cylinder.base, &entry->cylinder.height, 0.5f, &centroid);
			break;
		case _cache_entry_type_pill:
			entry->pill.base = *va_arg(arglist, real_point3d const *);
			entry->pill.height = *va_arg(arglist, real_vector3d const *);
			entry->pill.width = (real)va_arg(arglist, double);
			entry->pill.color = *va_arg(arglist, real_argb_color const *);
			entry_alpha = entry->pill.color.alpha;
			point_from_line3d(&entry->pill.base, &entry->pill.height, 0.5f, &centroid);
			break;
		case _cache_entry_type_box:
		case _cache_entry_type_box_outline:
			entry->box.bounds = *va_arg(arglist, real_rectangle3d const *);
			entry->box.color = *va_arg(arglist, real_argb_color const *);
			entry_alpha = entry->box.color.alpha;
			rectangle3d_center(&entry->box.bounds, &centroid);
			break;
		case _cache_entry_type_triangle:
			entry->triangle.point0 = *va_arg(arglist, real_point3d const *);
			entry->triangle.point1 = *va_arg(arglist, real_point3d const *);
			entry->triangle.point2 = *va_arg(arglist, real_point3d const *);
			entry->triangle.color = *va_arg(arglist, real_argb_color const *);
			entry_alpha = entry->triangle.color.alpha;
			point_from_line3d(global_origin3d, (real_vector3d const *)&entry->triangle.point0, 1.0f / 3.0f, &centroid);
			point_from_line3d(&centroid, (real_vector3d const *)&entry->triangle.point1, 1.0f / 3.0f, &centroid);
			point_from_line3d(&centroid, (real_vector3d const *)&entry->triangle.point2, 1.0f / 3.0f, &centroid);
			break;
		case _cache_entry_type_string:
			{
				char const *string = render_debug_add_cache_string(va_arg(arglist, char const *));

				if (string)
				{
					entry->string.tab_stop_count = MIN(font_drawing_globals.tab_stop_count, k_maximum_number_of_tab_stops);
					if (entry->string.tab_stop_count > 0)
					{
						memcpy(entry->string.tab_stops, font_drawing_globals.tab_stops, entry->string.tab_stop_count * sizeof(short));
					}
					entry->string.string = string;
					centroid = render.camera.position;
				}
				else
				{
					discard_entry = true;
				}
			}
			break;
		case _cache_entry_type_string_at_point:
			{
				char const *string = render_debug_add_cache_string(va_arg(arglist, char const *));

				if (string)
				{
					entry->string_at_point.string = string;
					entry->string_at_point.point = *va_arg(arglist, real_point3d const *);
					entry->string_at_point.color = *va_arg(arglist, real_argb_color const *);
					entry_alpha = entry->string_at_point.color.alpha;
					centroid = entry->string_at_point.point;
				}
				else
				{
					discard_entry = true;
				}
			}
			break;
		case _cache_entry_type_box2d_outline:
			entry->box2d_outline.bounds = *va_arg(arglist, real_rectangle2d const *);
			entry->box2d_outline.color = *va_arg(arglist, real_argb_color const *);
			break;
		}

		entry->type = type;

		if (discard_entry || entry_alpha <= 0.0f)
		{
			render_debug_globals.cache_count -= 1;
		}
		else if (entry_alpha < 1.0f)
		{
			entry->layer = _cache_layer_transparent;
		}
		else
		{
			entry->layer = _cache_layer_opaque;
		}

		if (render_debug_globals.group_level > 0)
		{
			entry->sort_key = render_debug_globals.group_key;
		}
		else
		{
			real_vector3d v;

			vector_from_points3d(&render.camera.position, &centroid, &v);
			entry->sort_key = MAX(0.0f, dot_product3d(&render.camera.forward, &v));
		}

		va_end(arglist);
	}
	else
	{
		static bool warned = false;

		if (!warned)
		{
			error(_error_silent, "render debug cache overflow.");
			warned = true;
		}
	}
}

static char const *render_debug_add_cache_string(char const *string)
{
	char *cache_string = NULL;

	for (short search_index = 0; search_index < render_debug_globals.cache_string_length; search_index++)
	{
		if (strcmp(string, &render_debug_globals.cache_string[search_index]) == 0)
		{
			cache_string = &render_debug_globals.cache_string[search_index];
			break;
		}
	}

	if (!cache_string)
	{
		if (render_debug_globals.cache_string_length >= 0 && render_debug_globals.cache_string_length < MAXIMUM_CACHE_STRING_LENGTH)
		{
			cache_string = &render_debug_globals.cache_string[render_debug_globals.cache_string_length];
			strncpy_s(cache_string, MAXIMUM_CACHE_STRING_LENGTH - render_debug_globals.cache_string_length, string, MAXIMUM_CACHE_STRING_LENGTH - render_debug_globals.cache_string_length - 1);
			render_debug_globals.cache_string[MAXIMUM_CACHE_STRING_LENGTH] = 0;

			render_debug_globals.cache_string_length += (short)strlen(string) + 1;
			render_debug_globals.cache_string_length = MIN(render_debug_globals.cache_string_length, MAXIMUM_CACHE_STRING_LENGTH);
		}
		else
		{
			static bool warned = false;

			if (!warned)
			{
				error(_error_silent, "render debug cache string overflow");
				warned = true;
			}
		}
	}

	return cache_string;
}

static void render_debug_build_circle_points(real radius, real_point2d *points)
{
	real const angle = 2.0f * _pi / CIRCLE_DIVISIONS;
	real sine_angle = sine(angle);
	real cosine_angle = cosine(angle);
	short point_index;

	set_real_point2d(&points[0], radius, 0.0f);

	for (point_index = 0; point_index < CIRCLE_DIVISIONS; point_index++)
	{
		rotate_vector2d((real_vector2d const *)&points[point_index], sine_angle, cosine_angle, (real_vector2d *)&points[point_index + 1]);
	}

	points[CIRCLE_DIVISIONS] = points[0];
}

static void render_debug_build_pill_points(real_point3d const *base, real_vector3d const *height, real width, real_point3d *xy_top_points, real_point3d *xy_bottom_points, real_point3d *yz_top_points, real_point3d *yz_bottom_points, real_point3d *zx_top_points, real_point3d *zx_bottom_points)
{
	real_matrix4x3 matrix;
	real height_magnitude = build_height_matrix(base, height, &matrix);

	real_point2d circle_points[CIRCLE_DIVISIONS + 1];
	render_debug_build_circle_points(width, circle_points);

	if (xy_top_points != NULL && xy_bottom_points != NULL)
	{
		for (short point_index = 0; point_index < CIRCLE_DIVISIONS + 1; point_index++)
		{
			real_point2d const *p = &circle_points[point_index];

			set_real_point3d(&xy_top_points[point_index], p->x, p->y, height_magnitude);
			set_real_point3d(&xy_bottom_points[point_index], p->x, p->y, 0.0f);

			matrix4x3_transform_point(&matrix, &xy_top_points[point_index], &xy_top_points[point_index]);
			matrix4x3_transform_point(&matrix, &xy_bottom_points[point_index], &xy_bottom_points[point_index]);
		}
	}

	if (yz_top_points != NULL && yz_bottom_points != NULL && zx_top_points != NULL && zx_bottom_points != NULL)
	{
		for (short point_index = 0; point_index < HALF_CIRCLE_DIVISIONS + 1; point_index++)
		{
			real_point2d const *top_p = &circle_points[point_index];
			real_point2d const *bottom_p = &circle_points[point_index + HALF_CIRCLE_DIVISIONS];

			set_real_point3d(&yz_top_points[point_index], 0.0f, top_p->x, top_p->y + height_magnitude);
			set_real_point3d(&yz_bottom_points[point_index], 0.0f, bottom_p->x, bottom_p->y);
			set_real_point3d(&zx_top_points[point_index], top_p->x, 0.0f, top_p->y + height_magnitude);
			set_real_point3d(&zx_bottom_points[point_index], bottom_p->x, 0.0f, bottom_p->y);

			matrix4x3_transform_point(&matrix, &yz_top_points[point_index], &yz_top_points[point_index]);
			matrix4x3_transform_point(&matrix, &yz_bottom_points[point_index], &yz_bottom_points[point_index]);
			matrix4x3_transform_point(&matrix, &zx_top_points[point_index], &zx_top_points[point_index]);
			matrix4x3_transform_point(&matrix, &zx_bottom_points[point_index], &zx_bottom_points[point_index]);
		}
	}
}

static real build_height_matrix(real_point3d const *base, real_vector3d const *height, real_matrix4x3 *matrix)
{
	matrix->scale = 1.0f;
	matrix->up = *height;
	perpendicular3d(&matrix->up, &matrix->left);

	real height_magnitude = normalize3d(&matrix->up);
	normalize3d(&matrix->left);

	cross_product3d(&matrix->left, &matrix->up, &matrix->forward);
	matrix->position = *base;

	return height_magnitude;
}
