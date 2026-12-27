/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "ai/ai_debug.h"
#include "ai/ai_profile.h"
#include "ai/path_obstacle_avoidance.h"
#include "bitmaps/bitmap_macros.h"
#include "bitmaps/bitmap_palettes.h"
#include "cache/cache_files.h"
#include "cache/geometry_cache.h"
#include "cache/sound_cache.h"
#include "cache/texture_cache.h"
#include "cutscene/recorded_animations.h"
#include "effects/decals.h"
#include "game/game.h"
#include "game/game_time.h"
#include "game/players.h"
#include "hs/hs_runtime.h"
#include "input/input.h"
#include "input/input_xbox.h"
#include "interface/interface.h"
#include "main/main_render.h"
#include "math/color_math.h"
#include "memory/array.h"
#include "objects/damage.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_debug.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "physics/havok.h"
#include "rasterizer/rasterizer_debug.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/xbox/rasterizer_xbox_debug.h"
#include "render/old_render_debug.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "render/render_debug.h"
#include "render/render_objects.h"
#include "render/render_structure.h"
#include "render/render_visibility.h"
#include "scenario/scenario.h"
#include "sound/sound_manager.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_detail_objects.h"
#include "structures/structures.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"
#include "text/draw_string.h"
#include "units/bipeds.h"
#include "units/vehicles.h"
#include "visibility/visibility.h"

#include <stdarg.h>
#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\render\\old_render_debug.cpp"

enum
{
	QUARTER_CIRCLE_DIVISIONS = 4,
	HALF_CIRCLE_DIVISIONS = 8,
	CIRCLE_DIVISIONS = 16,
	NUMBER_OF_CIRCLE_POINTS = CIRCLE_DIVISIONS + 1,
	NUMBER_OF_HALF_CIRCLE_POINTS = HALF_CIRCLE_DIVISIONS + 1,

	k_box_edge_count = 12,
	k_box_corner_count = 8,

	MAXIMUM_CACHE_STRING_LENGTH = 8191,
	MAXIMUM_DEBUG_CACHE_COUNT = 4096,
	MAXIMUM_STRIP_SECTIONS_PER_CLUSTER = 16384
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
	_cache_entry_type_string,
	_cache_entry_type_string_at_point,
	NUMBER_OF_CACHE_ENTRY_TYPES
};

#define RADIANS_TO_DEGREES 57.29578f
#define DEBUG_CAMERA_GROUND_DISTANCE 1000.0f
#define DEBUG_DECAL_SPHERE_RADIUS 0.1f
#define DEBUG_VECTOR_PALETTE_POINT_RADIUS 0.05f

#define DECAL_YAW_SCALE ((2.0f * _pi) / (2 * CHAR_MAX))
#define DECAL_PITCH_SCALE (_pi / (2 * CHAR_MAX))

/* ---------- types */

struct cache_entry
{
	short type;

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
			real_argb_color color;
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
			char const *string;
			short tab_stops[MAXIMUM_NUMBER_OF_TAB_STOPS];
			short tab_stop_count;
		} string;

		struct
		{
			char const *string;
			real_point3d point;
			real_argb_color color;
		} string_at_point;
	};
};

struct s_render_debug_subcluster_data
{
	structure_cluster const *cluster;
	real_argb_color const *color;
	bool outline;
};

/* ---------- prototypes */

static void build_circle_points(real radius, real_point2d *points);
static void build_pill_points(real_point3d const *base, real_vector3d const *height, real width, real_point3d *xy_top_points, real_point3d *xy_bottom_points, real_point3d *yz_top_points, real_point3d *yz_bottom_points, real_point3d *zx_top_points, real_point3d *zx_bottom_points);
static real build_height_matrix(real_point3d const *base, real_vector3d const *height, real_matrix4x3 *matrix);
static void render_debug_input(void);
static void render_debug_cache_geometry(void);
static void OLD_render_debug_string_immediate(char const *string);
static void OLD_render_debug_string_at_point_immediate(real_point3d const *point, char const *string, real_argb_color const *color);
static void render_debug_add_cache_entry(short type, ...);
static char const *render_debug_add_cache_string(char const *string);
static void render_debug_camera(void);
static void render_debug_player(void);
static void render_debug_structure(void);
static bool render_debug_lost_camera(void);
static void render_debug_bsp(void);
static void render_debug_structure_decals(void);
static void render_debug_vector_palette(void);
static void draw_debug_subcluster_callback(structure_cluster const *cluster, structure_cluster_data const *cluster_data, geometry_part const *part, long first_strip_index, long strip_length, long triangle_count, void *data);

/* ---------- globals */

bool debug_structure_automatic = true;
long debug_leaf0_index = NONE;
long debug_leaf1_index = NONE;
long debug_leaf_connection_index = NONE;
long debug_cluster_index = NONE;

bool debug_vector_palette = false;
bool debug_permanent_decals = false;
bool debug_input = false;
bool debug_bsp = false;
bool debug_structure_surface_references = false;
bool debug_subclusters = false;
bool debug_structure = false;
bool debug_player = false;
bool debug_tangent_space = false;
bool debug_camera = false;

static char render_debug_cache_strings[MAXIMUM_CACHE_STRING_LENGTH + 1];
static cache_entry render_debug_cache_entries[MAXIMUM_DEBUG_CACHE_COUNT];
static short render_debug_cache_time;
static short render_debug_cache_entry_count;
static short render_debug_cache_string_length;
static bool render_debug_cache_overflow_warned = false;
static bool render_debug_cache_string_overflow_warned = false;

/* ---------- public code */

void OLD_render_debug_point2d(bool immediate, real_plane3d const *plane, short projection_axis, bool projection_sign, real_point2d const *point, real size, real_argb_color const *color, real offset)
{
	real_point3d q;

	match_assert(THIS_FILE, 236, plane);
	match_assert(THIS_FILE, 237, point);
	match_assert(THIS_FILE, 238, color);

	project_point2d(point, plane, projection_axis, projection_sign, &q);
	q.n[projection_axis] += projection_sign ? offset : -offset;
	OLD_render_debug_point(immediate, &q, size, color);
}

void OLD_render_debug_line2d(bool immediate, real_plane3d const *plane, short projection_axis, bool projection_sign, real_point2d const *p0, real_point2d const *p1, real_argb_color const *color, real offset)
{
	real_point3d q0;
	real_point3d q1;

	match_assert(THIS_FILE, 259, plane);
	match_assert(THIS_FILE, 260, p0);
	match_assert(THIS_FILE, 261, p1);
	match_assert(THIS_FILE, 262, color);

	project_point2d(p0, plane, projection_axis, projection_sign, &q0);
	project_point2d(p1, plane, projection_axis, projection_sign, &q1);
	q0.n[projection_axis] += projection_sign ? offset : -offset;
	q1.n[projection_axis] += projection_sign ? offset : -offset;
	OLD_render_debug_line(immediate, &q0, &q1, color);
}

void OLD_render_debug_vector2d(bool immediate, real_plane3d const *plane, short projection_axis, bool projection_sign, real_point2d const *point, real_vector2d const *vector, real size, real_argb_color const *color, real offset)
{
	real_point2d point1;

	match_assert(THIS_FILE, 286, plane);
	match_assert(THIS_FILE, 287, point);
	match_assert(THIS_FILE, 288, vector);
	match_assert(THIS_FILE, 289, color);

	point_from_line2d(point, vector, size, &point1);
	OLD_render_debug_line2d(immediate, plane, projection_axis, projection_sign, point, &point1, color, offset);
}

void OLD_render_debug_circle(bool immediate, real_plane3d const *plane, short projection_axis, bool projection_sign, real_point2d const *center, real radius, real_argb_color const *color, real offset)
{
	match_assert(THIS_FILE, 307, plane);
	match_assert(THIS_FILE, 308, center);
	match_assert(THIS_FILE, 309, color);

	if (immediate)
	{
		real_point2d points[CIRCLE_DIVISIONS + 1];
		short segment_index;

		build_circle_points(radius, points);

		for (segment_index = 0; segment_index < CIRCLE_DIVISIONS; segment_index++)
		{
			real_point2d const *p0 = &points[segment_index];
			real_point2d const *p1 = &points[segment_index + 1];
			real_point2d q0;
			real_point2d q1;

			set_real_point2d(&q0, center->x + p0->x, center->y + p0->y);
			set_real_point2d(&q1, center->x + p1->x, center->y + p1->y);

			OLD_render_debug_line2d(true, plane, projection_axis, projection_sign, &q0, &q1, color, offset);
		}
	}
	else
	{
		render_debug_add_cache_entry(_cache_entry_type_circle, plane, projection_axis, projection_sign, center, radius, color);
	}
}

static void build_circle_points(real radius, real_point2d *points)
{
	real const angle = 2.0f * _pi / CIRCLE_DIVISIONS;
	real sine_angle = sine(angle);
	real cosine_angle = cosine(angle);
	short point_index;

	set_real_point2d(&points[0], radius, 0.0f);

	for (point_index = 0; point_index + 1 < CIRCLE_DIVISIONS; point_index++)
	{
		rotate_vector2d((real_vector2d const *)&points[point_index], sine_angle, cosine_angle, (real_vector2d *)&points[point_index + 1]);
	}

	points[CIRCLE_DIVISIONS] = points[0];
}

void OLD_render_debug_point(bool immediate, real_point3d const *point, real size, real_argb_color const *color)
{
	match_assert(THIS_FILE, 344, point);
	match_assert(THIS_FILE, 345, color);

	if (immediate)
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
			OLD_render_debug_line(true, &points[line_index], &points[line_index + 1], color);
		}
	}
	else
	{
		render_debug_add_cache_entry(_cache_entry_type_point, point, size, color);
	}
}

void OLD_render_debug_line(bool immediate, real_point3d const *point0, real_point3d const *point1, real_argb_color const *color)
{
	match_assert(THIS_FILE, 380, point0);
	match_assert(THIS_FILE, 381, point1);
	match_assert(THIS_FILE, 382, color);

	if (immediate)
	{
		render_debug_line(point0, point1, color);
	}
	else
	{
		render_debug_add_cache_entry(_cache_entry_type_line, point0, point1, color);
	}
}

void OLD_render_debug_line_shaded(bool immediate, real_point3d const *point0, real_point3d const *point1, real_argb_color const *color0, real_argb_color const *color1)
{
	match_assert(THIS_FILE, 404, point0);
	match_assert(THIS_FILE, 405, point1);
	match_assert(THIS_FILE, 406, color0);
	match_assert(THIS_FILE, 407, color1);

	if (immediate)
	{
		render_debug_line_shaded(point0, point1, color0, color1);
	}
	else
	{
		match_vassert(THIS_FILE, 416, false, "can't add shaded line to debug cache");
	}
}

void OLD_render_debug_line_unclipped(bool immediate, real_point3d const *point0, real_point3d const *point1, real_argb_color const *color)
{
	real_point3d points[2];
	real_vector3d camera_vectors[2];
	real distance;

	match_assert(THIS_FILE, 432, point0);
	match_assert(THIS_FILE, 433, point1);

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

	OLD_render_debug_line(immediate, &points[0], &points[1], color);
}

void OLD_render_debug_vector(bool immediate, real_point3d const *point, real_vector3d const *vector, real size, real_argb_color const *color)
{
	real_point3d point1;

	match_assert(THIS_FILE, 465, point);
	match_assert(THIS_FILE, 466, vector);
	match_assert(THIS_FILE, 467, color);

	point_from_line3d(point, vector, size, &point1);
	OLD_render_debug_line(immediate, point, &point1, color);
}

void OLD_render_debug_tick(bool immediate, real_point3d const *point, real_vector3d const *tick_vector, real tick_size, real_argb_color const *color)
{
	real_point3d q0;
	real_point3d q1;

	point_from_line3d(point, tick_vector, tick_size, &q0);
	point_from_line3d(point, tick_vector, -tick_size, &q1);
	OLD_render_debug_line(immediate, &q0, &q1, color);
}

void OLD_render_debug_line_offset(bool immediate, real_point3d const *p0, real_point3d const *p1, real_argb_color const *color, real offset)
{
	real_point3d q0;
	real_point3d q1;

	point_from_line3d(p0, global_up3d, offset, &q0);
	point_from_line3d(p1, global_up3d, offset, &q1);
	OLD_render_debug_line(immediate, &q0, &q1, color);
}

void OLD_render_debug_vectors(bool immediate, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, real size)
{
	real_matrix4x3 matrix;

	matrix4x3_from_point_and_vectors(&matrix, position, forward, up);
	OLD_render_debug_matrix(immediate, &matrix, size);
}

void OLD_render_debug_quaternion(bool immediate, real_point3d const *position, real_quaternion const *rotation, real size)
{
	real_matrix4x3 matrix;

	matrix4x3_from_point_and_quaternion(&matrix, position, rotation);
	OLD_render_debug_matrix(immediate, &matrix, size);
}

void OLD_render_debug_matrix(bool immediate, real_matrix4x3 const *matrix, real size)
{
	OLD_render_debug_vector(immediate, &matrix->position, &matrix->forward, size * matrix->scale, global_real_argb_red);
	OLD_render_debug_vector(immediate, &matrix->position, &matrix->left, size * matrix->scale, global_real_argb_green);
	OLD_render_debug_vector(immediate, &matrix->position, &matrix->up, size * matrix->scale, global_real_argb_blue);
}

void OLD_render_debug_triangle(bool immediate, real_point3d const *point0, real_point3d const *point1, real_point3d const *point2, real_argb_color const *color)
{
	match_assert(THIS_FILE, 557, immediate);
	match_assert(THIS_FILE, 558, point0);
	match_assert(THIS_FILE, 559, point1);
	match_assert(THIS_FILE, 560, point2);
	match_assert(THIS_FILE, 561, color);

	if (immediate)
	{
		render_debug_triangle(point0, point1, point2, color);
	}
	else
	{
		match_vassert(THIS_FILE, 570, false, "can't add triangle to debug cache");
	}
}

void OLD_render_debug_quadrilateral(bool immediate, real_point3d const *point0, real_point3d const *point1, real_point3d const *point2, real_point3d const *point3, real_argb_color const *color)
{
	match_assert(THIS_FILE, 584, point0);
	match_assert(THIS_FILE, 585, point1);
	match_assert(THIS_FILE, 586, point2);
	match_assert(THIS_FILE, 587, point3);
	match_assert(THIS_FILE, 588, color);

	OLD_render_debug_triangle(immediate, point0, point1, point2, color);
	OLD_render_debug_triangle(immediate, point0, point2, point3, color);
}

void OLD_render_debug_sphere(bool immediate, real_point3d const *center, real radius, real_argb_color const *color)
{
	match_assert(THIS_FILE, 602, center);
	match_assert(THIS_FILE, 603, color);

	if (immediate)
	{
		if (render_sphere_visible(center, radius))
		{
			real_point2d points[CIRCLE_DIVISIONS + 1];
			short segment_index;

			build_circle_points(radius, points);

			for (segment_index = 0; segment_index < CIRCLE_DIVISIONS; segment_index++)
			{
				real_point2d const *p0 = &points[segment_index];
				real_point2d const *p1 = &points[segment_index + 1];
				real_point3d q0;
				real_point3d q1;

				set_real_point3d(&q0, center->x + p0->x, center->y + p0->y, center->z);
				set_real_point3d(&q1, center->x + p1->x, center->y + p1->y, center->z);
				OLD_render_debug_line(immediate, &q0, &q1, color);

				set_real_point3d(&q0, center->x + p0->y, center->y, center->z + p0->x);
				set_real_point3d(&q1, center->x + p1->y, center->y, center->z + p1->x);
				OLD_render_debug_line(immediate, &q0, &q1, color);

				set_real_point3d(&q0, center->x, center->y + p0->x, center->z + p0->y);
				set_real_point3d(&q1, center->x, center->y + p1->x, center->z + p1->y);
				OLD_render_debug_line(immediate, &q0, &q1, color);
			}
		}
	}
	else
	{
		render_debug_add_cache_entry(_cache_entry_type_sphere, center, radius, color);
	}
}

void OLD_render_debug_cylinder(bool immediate, real_point3d const *base, real_vector3d const *height, real width, real_argb_color const *color)
{
	match_assert(THIS_FILE, 729, base);
	match_assert(THIS_FILE, 730, height);
	match_assert(THIS_FILE, 731, color);

	if (immediate)
	{
		real_point3d bottom_ring_points[CIRCLE_DIVISIONS + 1];
		real_point3d top_ring_points[CIRCLE_DIVISIONS + 1];
		short segment_index;

		build_pill_points(base, height, width, top_ring_points, bottom_ring_points, NULL, NULL, NULL, NULL);

		for (segment_index = 0; segment_index < CIRCLE_DIVISIONS; segment_index++)
		{
			OLD_render_debug_line(immediate, &bottom_ring_points[segment_index], &bottom_ring_points[segment_index + 1], color);
			OLD_render_debug_line(immediate, &top_ring_points[segment_index], &top_ring_points[segment_index + 1], color);
		}

		for (segment_index = 0; segment_index < CIRCLE_DIVISIONS; segment_index += QUARTER_CIRCLE_DIVISIONS)
		{
			OLD_render_debug_line(immediate, &bottom_ring_points[segment_index], &top_ring_points[segment_index], color);
		}

		for (segment_index = 0; segment_index < HALF_CIRCLE_DIVISIONS; segment_index += QUARTER_CIRCLE_DIVISIONS)
		{
			OLD_render_debug_line(immediate, &bottom_ring_points[segment_index], &bottom_ring_points[segment_index + HALF_CIRCLE_DIVISIONS], color);
			OLD_render_debug_line(immediate, &top_ring_points[segment_index], &top_ring_points[segment_index + HALF_CIRCLE_DIVISIONS], color);
		}
	}
	else
	{
		render_debug_add_cache_entry(_cache_entry_type_cylinder, base, height, width, color);
	}
}

static void build_pill_points(real_point3d const *base, real_vector3d const *height, real width, real_point3d *xy_top_points, real_point3d *xy_bottom_points, real_point3d *yz_top_points, real_point3d *yz_bottom_points, real_point3d *zx_top_points, real_point3d *zx_bottom_points)
{
	real_matrix4x3 matrix;
	real height_magnitude = build_height_matrix(base, height, &matrix);

	real_point2d circle_points[CIRCLE_DIVISIONS + 1];
	build_circle_points(width, circle_points);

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
	real height_magnitude;

	matrix->scale = 1.0f;
	matrix->up = *height;
	perpendicular3d(&matrix->up, &matrix->left);
	height_magnitude = normalize3d(&matrix->up);
	normalize3d(&matrix->left);
	cross_product3d(&matrix->left, &matrix->up, &matrix->forward);
	matrix->position = *base;

	return height_magnitude;
}

void OLD_render_debug_pill(bool immediate, real_point3d const *base, real_vector3d const *height, real width, real_argb_color const *color)
{
	match_assert(THIS_FILE, 777, base);
	match_assert(THIS_FILE, 778, height);
	match_assert(THIS_FILE, 779, color);

	if (immediate)
	{
		real_point3d xy_top_points[NUMBER_OF_CIRCLE_POINTS];
		real_point3d xy_bottom_points[NUMBER_OF_CIRCLE_POINTS];
		real_point3d yz_top_points[NUMBER_OF_HALF_CIRCLE_POINTS];
		real_point3d yz_bottom_points[NUMBER_OF_HALF_CIRCLE_POINTS];
		real_point3d zx_top_points[NUMBER_OF_HALF_CIRCLE_POINTS];
		real_point3d zx_bottom_points[NUMBER_OF_HALF_CIRCLE_POINTS];
		short segment_index;

		build_pill_points(base, height, width, xy_top_points, xy_bottom_points, yz_top_points, yz_bottom_points, zx_top_points, zx_bottom_points);

		for (segment_index = 0; segment_index < CIRCLE_DIVISIONS; segment_index++)
		{
			OLD_render_debug_line(immediate, &xy_top_points[segment_index], &xy_top_points[segment_index + 1], color);
			OLD_render_debug_line(immediate, &xy_bottom_points[segment_index], &xy_bottom_points[segment_index + 1], color);
		}

		for (segment_index = 0; segment_index < CIRCLE_DIVISIONS; segment_index += QUARTER_CIRCLE_DIVISIONS)
		{
			OLD_render_debug_line(immediate, &xy_top_points[segment_index], &xy_bottom_points[segment_index], color);
		}

		for (segment_index = 0; segment_index < HALF_CIRCLE_DIVISIONS; segment_index++)
		{
			OLD_render_debug_line(immediate, &yz_top_points[segment_index], &yz_top_points[segment_index + 1], color);
			OLD_render_debug_line(immediate, &yz_bottom_points[segment_index], &yz_bottom_points[segment_index + 1], color);
			OLD_render_debug_line(immediate, &zx_top_points[segment_index], &zx_top_points[segment_index + 1], color);
			OLD_render_debug_line(immediate, &zx_bottom_points[segment_index], &zx_bottom_points[segment_index + 1], color);
		}
	}
	else
	{
		render_debug_add_cache_entry(_cache_entry_type_pill, base, height, width, color);
	}
}

void OLD_render_debug_box2d_outline(bool immediate, real_rectangle2d const *bounds, real_argb_color const *color)
{
	match_assert(THIS_FILE, 829, bounds);
	match_assert(THIS_FILE, 830, color);

	if (immediate)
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
		OLD_render_debug_polygon_edges(box_points, NUMBEROF(box_points), color);
	}
	else
	{
		match_vassert(THIS_FILE, 849, false, "can't add box2d to debug cache");
	}
}

void OLD_render_debug_box(bool immediate, real_rectangle3d const *bounds, real_argb_color const *color)
{
	match_assert(THIS_FILE, 860, bounds);
	match_assert(THIS_FILE, 861, color);

	if (immediate)
	{
		real_point3d faces[k_faces_per_cube_count][4];
		rectangle3d_build_faces(bounds, k_faces_per_cube_count, faces);

		for (long face_index = 0; face_index < k_faces_per_cube_count; face_index++)
		{
			OLD_render_debug_quadrilateral(true, &faces[face_index][0], &faces[face_index][1], &faces[face_index][2], &faces[face_index][3], color);
		}
	}
	else
	{
		render_debug_add_cache_entry(_cache_entry_type_box, bounds, color);
	}
}

void OLD_render_debug_box_oriented(bool immediate, real_rectangle3d const *bounds, real_matrix4x3 const *matrix, real_argb_color const *color)
{
	real_point3d faces[k_faces_per_cube_count][4];
	rectangle3d_build_faces(bounds, k_faces_per_cube_count, faces);
	matrix4x3_transform_points(matrix, k_faces_per_cube_count * 4, faces[0], faces[0]);

	for (long face_index = 0; face_index < k_faces_per_cube_count; face_index++)
	{
		OLD_render_debug_quadrilateral(immediate, &faces[face_index][0], &faces[face_index][1], &faces[face_index][2], &faces[face_index][3], color);
	}
}

void OLD_render_debug_box_outline(bool immediate, real_rectangle3d const *bounds, real_argb_color const *color)
{
	match_assert(THIS_FILE, 907, bounds);
	match_assert(THIS_FILE, 908, color);

	if (immediate)
	{
		real_point3d edges[k_box_edge_count][2];
		rectangle3d_build_edges(bounds, k_box_edge_count, edges);

		for (long edge_index = 0; edge_index < k_box_edge_count; edge_index++)
		{
			OLD_render_debug_line(true, &edges[edge_index][0], &edges[edge_index][1], color);
		}
	}
	else
	{
		render_debug_add_cache_entry(_cache_entry_type_box_outline, bounds, color);
	}
}

void OLD_render_debug_box_outline_oriented(bool immediate, real_rectangle3d const *bounds, real_matrix4x3 const *matrix, real_argb_color const *color)
{
	match_assert(THIS_FILE, 940, bounds);
	match_assert(THIS_FILE, 941, matrix);
	match_assert(THIS_FILE, 942, color);

	real_point3d edges[k_box_edge_count][2];
	rectangle3d_build_edges(bounds, k_box_edge_count, edges);

	for (long edge_index = 0; edge_index < k_box_edge_count; edge_index++)
	{
		matrix4x3_transform_point(matrix, &edges[edge_index][0], &edges[edge_index][0]);
		matrix4x3_transform_point(matrix, &edges[edge_index][1], &edges[edge_index][1]);

		OLD_render_debug_line(immediate, &edges[edge_index][0], &edges[edge_index][1], color);
	}
}

void OLD_render_debug_box_outline_unclipped(bool immediate, real_rectangle3d const *bounds, real_argb_color const *color)
{
	long distance = 0;

	match_assert(THIS_FILE, 966, bounds);

	real_point3d corners[k_box_corner_count];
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

	real_vector3d camera_vectors[k_box_corner_count];
	long corner_index;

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

	OLD_render_debug_line(immediate, &corners[0], &corners[1], color);
	OLD_render_debug_line(immediate, &corners[1], &corners[3], color);
	OLD_render_debug_line(immediate, &corners[3], &corners[2], color);
	OLD_render_debug_line(immediate, &corners[2], &corners[0], color);

	OLD_render_debug_line(immediate, &corners[4], &corners[5], color);
	OLD_render_debug_line(immediate, &corners[5], &corners[7], color);
	OLD_render_debug_line(immediate, &corners[7], &corners[6], color);
	OLD_render_debug_line(immediate, &corners[6], &corners[4], color);

	OLD_render_debug_line(immediate, &corners[0], &corners[4], color);
	OLD_render_debug_line(immediate, &corners[1], &corners[5], color);
	OLD_render_debug_line(immediate, &corners[2], &corners[6], color);
	OLD_render_debug_line(immediate, &corners[3], &corners[7], color);
}

void OLD_render_debug_polygon(real_point3d const *points, short point_count, real_argb_color const *color)
{
	short point_index;

	if (point_count > 1)
	{
		match_assert(THIS_FILE, 1019, points);
		match_assert(THIS_FILE, 1020, color);

		for (point_index = 1; point_index < point_count - 1; point_index++)
		{
			OLD_render_debug_triangle(true, &points[0], &points[point_index], &points[point_index + 1], color);
		}
	}
}

void OLD_render_debug_polygon_edges(real_point3d const *points, short point_count, real_argb_color const *color)
{
	short point_index;

	if (point_count > 1)
	{
		match_assert(THIS_FILE, 1040, points);
		match_assert(THIS_FILE, 1041, color);

		if (point_count > 2)
		{
			OLD_render_debug_line(true, &points[point_count - 1], &points[0], color);

			for (point_index = 1; point_index < point_count; point_index++)
			{
				OLD_render_debug_line(true, &points[point_index - 1], &points[point_index], color);
			}
		}
	}
}

void OLD_render_debug_k_graph(real_point3d const *points, short point_count, real_argb_color const *color)
{
	match_assert(THIS_FILE, 1065, points);
	match_assert(THIS_FILE, 1066, color);

	if (point_count > 2)
	{
		short point_index;
		short other_point_index;

		for (point_index = 0; point_index < point_count; point_index++)
		{
			for (other_point_index = point_index + 1; other_point_index < point_count; other_point_index++)
			{
				OLD_render_debug_line(true, &points[point_index], &points[other_point_index], color);
			}
		}
	}
}

void OLD_render_debug_string(char const *string)
{
	match_assert(THIS_FILE, 1083, string);

	render_debug_add_cache_entry(_cache_entry_type_string, string);
}

void OLD_render_debug_string_at_point(real_point3d const *point, char const *string, real_argb_color const *color)
{
	match_assert(THIS_FILE, 1112, point);
	match_assert(THIS_FILE, 1113, string);
	match_assert(THIS_FILE, 1114, color);

	render_debug_add_cache_entry(_cache_entry_type_string_at_point, string, point, color);
}

void render_debug(void)
{
	geometry_cache_debug_render();
	texture_cache_debug_render();
	sound_cache_debug_render();
	sound_debug_render();
	file_activity_debug_render();

	if (game_in_progress())
	{
		render_debug_camera_projection();
		render_debug_objects();
		render_debug_object_damage();
		render_debug_scripting();
		render_debug_trigger_volumes();
#ifdef DEBUG
		render_debug_recording();
#endif
		render_debug_detail_objects();
		render_debug_obstacle_path();
		render_debug_fog_planes();
		render_debug_decals();
		render_debug_player();
		render_debug_camera();
		render_debug_structure();
		render_debug_bsp();
		render_debug_input();
		render_debug_structure_decals();
		render_debug_vector_palette();
#ifdef DEBUG
		ai_debug_render();
#endif
		ai_profile_render();
		collision_debug_render();
		collision_log_render();
		players_debug_render();
#ifdef DEBUG
		havok_debug_render();
#endif
	}

	render_debug_cache_geometry();
}

/* ---------- private code */

static void render_debug_cache_geometry(void)
{
	short entry_index;

	for (entry_index = 0; entry_index < render_debug_cache_entry_count; entry_index++)
	{
		cache_entry *entry = &render_debug_cache_entries[entry_index];

		switch (entry->type)
		{
		case _cache_entry_type_circle:
			OLD_render_debug_circle(true, &entry->circle.plane, entry->circle.projection_axis, entry->circle.projection_sign, &entry->circle.center, entry->circle.radius, &entry->circle.color, entry->circle.offset);
			break;
		case _cache_entry_type_point:
			OLD_render_debug_point(true, &entry->point.point, entry->point.size, &entry->point.color);
			break;
		case _cache_entry_type_line:
			OLD_render_debug_line(true, &entry->line.point0, &entry->line.point1, &entry->line.color);
			break;
		case _cache_entry_type_sphere:
			OLD_render_debug_sphere(true, &entry->sphere.center, entry->sphere.radius, &entry->sphere.color);
			break;
		case _cache_entry_type_cylinder:
			OLD_render_debug_cylinder(true, &entry->cylinder.base, &entry->cylinder.height, entry->cylinder.width, &entry->cylinder.color);
			break;
		case _cache_entry_type_pill:
			OLD_render_debug_pill(true, &entry->pill.base, &entry->pill.height, entry->pill.width, &entry->pill.color);
			break;
		case _cache_entry_type_box:
			OLD_render_debug_box(true, &entry->box.bounds, &entry->box.color);
			break;
		case _cache_entry_type_box_outline:
			OLD_render_debug_box_outline(true, &entry->box.bounds, &entry->box.color);
			break;
		case _cache_entry_type_string:
			draw_string_set_tab_stops(entry->string.tab_stops, entry->string.tab_stop_count);
			OLD_render_debug_string_immediate(entry->string.string);
			break;
		case _cache_entry_type_string_at_point:
			OLD_render_debug_string_at_point_immediate(&entry->string_at_point.point, entry->string_at_point.string, &entry->string_at_point.color);
			break;
		default:
			match_vassert(THIS_FILE, 1222, false, NULL);
		}
	}

	if (render_debug_cache_time != (short)game_time_get() - 1)
	{
		render_debug_cache_time = (short)game_time_get();
		render_debug_cache_entry_count = 0;
		render_debug_cache_string_length = 0;
		render_debug_cache_strings[0] = '\0';
	}
}

static void OLD_render_debug_string_immediate(char const *string)
{
	match_assert(THIS_FILE, 1093, string);

	interface_set_bitmap_text_draw_mode(_interface_font_system, _text_style_plain, _text_justification_left, 0, _interface_color_table_dialog, 0);
	rasterizer_debug_immediate_end();
	rasterizer_draw_string(NULL, NULL, NULL, 0, string);
	rasterizer_debug_immediate_begin();
}

static void OLD_render_debug_string_at_point_immediate(real_point3d const *point, char const *string, real_argb_color const *color)
{
	real_point2d screen_point;

	match_assert(THIS_FILE, 1128, point);
	match_assert(THIS_FILE, 1129, string);
	match_assert(THIS_FILE, 1130, color);

	if (render_camera_world_to_screen(&render.camera, &render.projection, point, &screen_point))
	{
		rectangle2d bounds;

		bounds.x0 = (short)(screen_point.x - render.camera.viewport_bounds.x0);
		bounds.y0 = (short)(screen_point.y - render.camera.viewport_bounds.y0);
		bounds.x1 = SHORT_MAX;
		bounds.y1 = SHORT_MAX;
		interface_set_bitmap_text_draw_mode(_interface_font_system, _text_style_plain, _text_justification_left, 0, _interface_color_table_dialog, 0);
		draw_string_set_color(color);
		rasterizer_draw_string(&bounds, NULL, NULL, 0, string);
	}
}

static void render_debug_add_cache_entry(short type, ...)
{
	if (render_debug_cache_time != (short)game_time_get())
	{
		render_debug_cache_time = (short)game_time_get();
		render_debug_cache_entry_count = 0;
		render_debug_cache_string_length = 0;
		render_debug_cache_strings[0] = '\0';
	}

	if (render_debug_cache_entry_count < MAXIMUM_DEBUG_CACHE_COUNT)
	{
		va_list arguments;
		cache_entry *entry = &render_debug_cache_entries[render_debug_cache_entry_count++];

		entry->type = type;
		va_start(arguments, type);

		switch (type)
		{
		case _cache_entry_type_circle:
			entry->circle.plane = *va_arg(arguments, real_plane3d const *);
			entry->circle.projection_axis = va_arg(arguments, short);
			entry->circle.projection_sign = va_arg(arguments, long) != 0;
			entry->circle.center = *va_arg(arguments, real_point2d const *);
			entry->circle.radius = (real)va_arg(arguments, double);
			entry->circle.color = *va_arg(arguments, real_argb_color const *);
			entry->circle.offset = (real)va_arg(arguments, double);
			break;
		case _cache_entry_type_point:
			entry->point.point = *va_arg(arguments, real_point3d const *);
			entry->point.size = (real)va_arg(arguments, double);
			entry->point.color = *va_arg(arguments, real_argb_color const *);
			break;
		case _cache_entry_type_line:
			entry->line.point0 = *va_arg(arguments, real_point3d const *);
			entry->line.point1 = *va_arg(arguments, real_point3d const *);
			entry->line.color = *va_arg(arguments, real_argb_color const *);
			break;
		case _cache_entry_type_sphere:
			entry->sphere.center = *va_arg(arguments, real_point3d const *);
			entry->sphere.radius = (real)va_arg(arguments, double);
			entry->sphere.color = *va_arg(arguments, real_argb_color const *);
			break;
		case _cache_entry_type_cylinder:
			entry->cylinder.base = *va_arg(arguments, real_point3d const *);
			entry->cylinder.height = *va_arg(arguments, real_vector3d const *);
			entry->cylinder.width = (real)va_arg(arguments, double);
			entry->cylinder.color = *va_arg(arguments, real_argb_color const *);
			break;
		case _cache_entry_type_pill:
			entry->pill.base = *va_arg(arguments, real_point3d const *);
			entry->pill.height = *va_arg(arguments, real_vector3d const *);
			entry->pill.width = (real)va_arg(arguments, double);
			entry->pill.color = *va_arg(arguments, real_argb_color const *);
			break;
		case _cache_entry_type_box:
		case _cache_entry_type_box_outline:
			entry->box.bounds = *va_arg(arguments, real_rectangle3d const *);
			entry->box.color = *va_arg(arguments, real_argb_color const *);
			break;
		case _cache_entry_type_string:
		{
			char const *string = render_debug_add_cache_string(va_arg(arguments, char const *));

			if (string)
			{
				entry->string.tab_stop_count = MIN(font_drawing_globals.tab_stop_count, MAXIMUM_NUMBER_OF_TAB_STOPS);
				if (entry->string.tab_stop_count > 0)
				{
					csmemcpy(entry->string.tab_stops, font_drawing_globals.tab_stops, entry->string.tab_stop_count * sizeof(short));
				}
				entry->string.string = string;
			}
			else
			{
				render_debug_cache_entry_count -= 1;
			}
			break;
		}
		case _cache_entry_type_string_at_point:
		{
			char const *string = render_debug_add_cache_string(va_arg(arguments, char const *));

			if (string)
			{
				entry->string_at_point.string = string;
				entry->string_at_point.point = *va_arg(arguments, real_point3d const *);
				entry->string_at_point.color = *va_arg(arguments, real_argb_color const *);
			}
			else
			{
				render_debug_cache_entry_count -= 1;
			}
			break;
		}
		}

		va_end(arguments);
	}
	else if (!render_debug_cache_overflow_warned)
	{
		error(_error_silent, "render debug cache overflow.");
		render_debug_cache_overflow_warned = true;
	}
}

static char const *render_debug_add_cache_string(char const *string)
{
	short search_index;
	char *cache_string = NULL;

	for (search_index = 0; search_index < render_debug_cache_string_length; search_index++)
	{
		if (!strcmp(string, &render_debug_cache_strings[search_index]))
		{
			cache_string = &render_debug_cache_strings[search_index];
			break;
		}
	}

	if (!cache_string)
	{
		if (render_debug_cache_string_length < MAXIMUM_CACHE_STRING_LENGTH)
		{
			cache_string = &render_debug_cache_strings[render_debug_cache_string_length];
			strncpy(cache_string, string, MAXIMUM_CACHE_STRING_LENGTH - render_debug_cache_string_length);
			render_debug_cache_strings[MAXIMUM_CACHE_STRING_LENGTH] = '\0';
			render_debug_cache_string_length += strlen(string) + 1;
			render_debug_cache_string_length = MIN(render_debug_cache_string_length, MAXIMUM_CACHE_STRING_LENGTH);
		}
		else if (!render_debug_cache_string_overflow_warned)
		{
			error(_error_silent, "render debug cache string overflow");
			render_debug_cache_string_overflow_warned = true;
		}
	}

	return cache_string;
}

static void render_debug_camera(void)
{
	if (debug_render_freeze)
	{
		visibility_volume const *volume = &render_visibility.projection.volume;

		OLD_render_debug_line(true, &volume->world_vertices[_pyramid_top_left], &volume->world_vertices[_pyramid_bottom_left], global_real_argb_yellow);
		OLD_render_debug_line(true, &volume->world_vertices[_pyramid_bottom_left], &volume->world_vertices[_pyramid_bottom_right], global_real_argb_yellow);
		OLD_render_debug_line(true, &volume->world_vertices[_pyramid_bottom_right], &volume->world_vertices[_pyramid_top_right], global_real_argb_yellow);
		OLD_render_debug_line(true, &volume->world_vertices[_pyramid_top_right], &volume->world_vertices[_pyramid_top_left], global_real_argb_yellow);
		OLD_render_debug_line(true, &volume->world_vertices[_pyramid_top_left], &volume->world_vertices[_pyramid_tip], global_real_argb_yellow);
		OLD_render_debug_line(true, &volume->world_vertices[_pyramid_bottom_left], &volume->world_vertices[_pyramid_tip], global_real_argb_yellow);
		OLD_render_debug_line(true, &volume->world_vertices[_pyramid_top_right], &volume->world_vertices[_pyramid_tip], global_real_argb_yellow);
		OLD_render_debug_line(true, &volume->world_vertices[_pyramid_bottom_right], &volume->world_vertices[_pyramid_tip], global_real_argb_yellow);
	}

	if (debug_camera || debug_tangent_space)
	{
		location camera_location;
		real_vector3d collision_vector;
		collision_result collision;
		char textstring[2048];

		scenario_location_from_point(&camera_location, &render.camera.position);
		_snprintf(textstring, sizeof(textstring), "point(%01.2f,%01.2f,%01.2f) leaf(#%d [%d]) cluster(#%d [%d])",
			render.camera.position.x, render.camera.position.y, render.camera.position.z,
			camera_location.leaf_index, render.leaf_index,
			camera_location.cluster_index, render.camera_cluster_index);

		scale_vector3d(global_down3d, DEBUG_CAMERA_GROUND_DISTANCE, &collision_vector);

		if (collision_test_vector(
			FLAG(_collision_test_front_facing_surfaces_bit) | FLAG(_collision_test_structure_bit),
			&render.camera.position, &collision_vector, NONE, &collision))
		{
			_snprintf(&textstring[strlen(textstring)], sizeof(textstring) - strlen(textstring),
				"|nground_point(%01.2f,%01.2f,%01.2f) facing(%01.2f) surface(#%d)|nheight(%01.2f)",
				collision.point.x, collision.point.y, collision.point.z,
				arctangent(render.camera.forward.j, render.camera.forward.i) * RADIANS_TO_DEGREES,
				collision.surface_index,
				render.camera.position.z - collision.point.z);
		}

		OLD_render_debug_string(textstring);
	}
}

static void render_debug_player(void)
{
	if (debug_player && render.user_index != NONE)
	{
		long unit_index = players_user_is_active(render.user_index) ? player_get(player_index_from_user_index(render.user_index))->unit_index : NONE;
		biped_datum *biped = biped_try_and_get(unit_index);

		if (biped)
		{
			if (biped->biped.elevator_object_index != NONE)
			{
				OLD_render_debug_string("riding an elevator");
			}

			if (biped->object.parent_object_index != NONE && biped->unit.parent_seat_index != NONE)
			{
				unit_index = biped->object.parent_object_index;
			}
		}

		{
			vehicle_datum *vehicle = vehicle_try_and_get(unit_index);

			if (vehicle)
			{
				char string[1025];

				sprintf(string, "speed %5f|nslide %5f|nturn  %5f%s", vehicle->vehicle.speed, vehicle->vehicle.slide, vehicle->vehicle.turn, vehicle->vehicle.stuck_mass_point_flags ? "|nstuck!" : "");
				OLD_render_debug_string(string);
			}
		}
	}
}

static void render_debug_structure(void)
{
	bool lost_camera = render_debug_lost_camera();

	if (debug_structure_surface_references)
	{
		structure_bsp const *structure = global_structure_bsp_get();
		long leaf_index;

		for (leaf_index = 0; leaf_index < structure->leaves.count; leaf_index++)
		{
			structure_leaf const *leaf = TAG_BLOCK_GET_ELEMENT(&structure->leaves, leaf_index, structure_leaf);
			structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, leaf->cluster_index, structure_cluster);

			if (structure_bsp_cluster_data_available(cluster))
			{
				structure_cluster_data const *cluster_data = structure_bsp_cluster_get_cached_data(cluster);
				long surface_reference_index;

				for (surface_reference_index = 0; surface_reference_index < leaf->surface_reference_count; surface_reference_index++)
				{
					structure_surface_reference const *reference = TAG_BLOCK_GET_ELEMENT(&structure->surface_references, leaf->first_surface_reference_index + surface_reference_index, structure_surface_reference);
					word const *indices = TAG_BLOCK_GET_ELEMENT(&cluster_data->geometry.strip_indices, reference->strip_index, word);
					bool triangle_valid = false;
					real_point3d triangle[3];
					long vertex_index;

					if (cluster_data->geometry.raw_vertices.count > 0)
					{
						for (vertex_index = 0; vertex_index < 3; vertex_index++)
						{
							triangle[vertex_index] = TAG_BLOCK_GET_ELEMENT(&cluster_data->geometry.raw_vertices, indices[vertex_index], geometry_vertex)->position;
						}

						triangle_valid = true;
					}
					else
					{
						triangle_valid = true;

						for (vertex_index = 0; vertex_index < 3; vertex_index++)
						{
							triangle_valid = triangle_valid && rasterizer_debug_get_cluster_vertex_position(cluster, cluster_data, indices[vertex_index], &triangle[vertex_index]);
						}
					}

					if (triangle_valid)
					{
						real_argb_color color;

						OLD_render_debug_triangle(true, &triangle[0], &triangle[1], &triangle[2], render_debug_unique_color(leaf_index, &color));
					}
				}
			}
		}
	}

	if (debug_structure || (debug_structure_automatic && lost_camera))
	{
		collision_bsp const *bsp = global_collision_bsp_get();
		long edge_index;

		for (edge_index = 0; edge_index < bsp->edges.count; edge_index++)
		{
			small_collision_edge const *edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, edge_index, small_collision_edge);
			small_collision_vertex const *v0 = TAG_BLOCK_GET_ELEMENT(&bsp->vertices, edge->vertex_indices[0], small_collision_vertex);
			small_collision_vertex const *v1 = TAG_BLOCK_GET_ELEMENT(&bsp->vertices, edge->vertex_indices[1], small_collision_vertex);

			OLD_render_debug_line_unclipped(true, &v0->point, &v1->point, global_real_argb_green);
		}
	}

	if (debug_subclusters)
	{
		structure_bsp const *structure = global_structure_bsp_get();
		long visible_cluster_index;

		for (visible_cluster_index = 0; visible_cluster_index < render_visibility.cluster_count; visible_cluster_index++)
		{
			long cluster_index = render_visibility.cluster_indices[visible_cluster_index];
			long base_subcluster_index = render_visibility.cluster_first_subcluster_indices[visible_cluster_index];
			structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);
			long subcluster_index;

			for (subcluster_index = 0; subcluster_index < cluster->subclusters.count; subcluster_index++)
			{
				structure_subcluster const *subcluster = TAG_BLOCK_GET_ELEMENT(&cluster->subclusters, subcluster_index, structure_subcluster);
				bool visible = BIT_VECTOR_TEST_FLAG(render_visibility.subcluster_bitvector, base_subcluster_index + subcluster_index);
				real_argb_color color;

				OLD_render_debug_box_outline(true, &subcluster->bounds, visible ? render_debug_unique_color(cluster_index * 1001 + subcluster_index, &color) : global_real_argb_white);
			}
		}
	}

#ifndef _XBOX
	{
		structure_bsp const *structure = global_structure_bsp_get();

		if (debug_leaf0_index >= 0 && debug_leaf0_index < structure->leaf_map.leaves.count &&
			debug_leaf1_index >= 0 && debug_leaf1_index < structure->leaf_map.leaves.count)
		{
			render_debug_leaf_path(&structure->leaf_map, debug_leaf0_index, debug_leaf1_index);
		}
		else if (debug_leaf0_index >= 0 && debug_leaf0_index < structure->leaf_map.leaves.count)
		{
			render_debug_leaf(&structure->leaf_map, debug_leaf0_index, false, false, true, true);
		}
		else if (debug_leaf1_index >= 0 && debug_leaf1_index < structure->leaf_map.leaves.count)
		{
			render_debug_leaf(&structure->leaf_map, debug_leaf1_index, true, true, false, false);
		}

		if (debug_leaf_connection_index >= 0 && debug_leaf_connection_index < structure->leaf_map.connections.count)
		{
			render_debug_leaf_connection(&structure->leaf_map, debug_leaf_connection_index, true, true);
		}

		if (debug_cluster_index >= 0 && debug_cluster_index < structure->clusters.count)
		{
			long leaf_index;

			for (leaf_index = 0; leaf_index < structure->leaf_map.leaves.count; leaf_index++)
			{
				structure_leaf const *leaf = TAG_BLOCK_GET_ELEMENT(&structure->leaves, leaf_index, structure_leaf);

				if (leaf->cluster_index == debug_cluster_index)
				{
					render_debug_leaf(&structure->leaf_map, leaf_index, true, false, true, true);
				}
			}
		}
	}
#endif // !_XBOX
}

static bool render_debug_lost_camera(void)
{
	bool result = false;

	if (render.lost_camera || render_visibility.cluster_count == 0)
	{
		result = true;
	}

	return result;
}

static void render_debug_bsp(void)
{
	if (debug_bsp)
	{
		long plane_indices[MAXIMUM_BSP3D_DEPTH];
		short plane_count = 0;

		{
			bsp3d const *bsp = global_bsp3d_get();
			long child_index = 0;
			char textstring[2048];
			char *text_position = textstring;

			text_position += sprintf(text_position, " node plane|n");

			do
			{
				small_bsp3d_node const *node = TAG_BLOCK_GET_ELEMENT(&bsp->nodes, child_index & k_small_bsp3d_child_index_mask, small_bsp3d_node);
				real_plane3d const *plane = TAG_BLOCK_GET_ELEMENT(&bsp->planes, node->plane_index, real_plane3d);
				bool above = plane3d_distance_to_point(plane, &render.camera.position) >= 0.0f;

				match_assert(THIS_FILE, 1873, plane_count<MAXIMUM_BSP3D_DEPTH);
				plane_indices[plane_count++] = node->plane_index;
				text_position += sprintf(text_position, "%5d %5d %c|n", child_index & k_small_bsp3d_child_index_mask, node->plane_index, above ? '+' : '-');
				child_index = node->child_indices[above];
			}
			while (!(child_index & k_small_bsp3d_leaf_flag));

			if (child_index != NONE)
			{
				text_position += sprintf(text_position, " leaf %5d", child_index & k_small_bsp3d_child_index_mask);
			}
			else
			{
				text_position += sprintf(text_position, "solid");
			}

			OLD_render_debug_string(textstring);
		}

		if (input_key_is_down(_key_b))
		{
#ifdef _XBOX
			FILE *file = fopen("d:\\debug_bsp.txt", "w");
#else // _XBOX
			FILE *file = fopen("debug_bsp.txt", "w");
#endif // _XBOX

			if (file)
			{
				short plane_index;

				fprintf(file, "%d\n", plane_count);

				for (plane_index = 0; plane_index < plane_count; plane_index++)
				{
					fprintf(file, "%d\n", plane_indices[plane_index]);
				}

				fclose(file);
			}
		}
	}
}

static void render_debug_input(void)
{
	if (debug_input)
	{
		char temp[512];
		short tab_stops[] = { 200, 400, 550 };

		draw_string_set_tab_stops(tab_stops, NUMBEROF(tab_stops));
		input_get_raw_data_string(temp, sizeof(temp) - 1);
		OLD_render_debug_string(temp);
	}
}

static void render_debug_structure_decals(void)
{
	if (debug_permanent_decals)
	{
		structure_bsp const *structure = global_structure_bsp_get();
		long structure_decal_index;

		for (structure_decal_index = 0; structure_decal_index < structure->runtime_decals.count; structure_decal_index++)
		{
			collision_result collision;
			structure_runtime_decal const *decal = TAG_BLOCK_GET_ELEMENT(&structure->runtime_decals, structure_decal_index, structure_runtime_decal);
			long decal_definition_index = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->decal_palette, decal->palette_index, scenario_decal_palette_entry)->reference.index;
			long cluster_index = scenario_cluster_index_from_leaf_index(scenario_leaf_index_from_point(&decal->position));
			structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);
			real_vector3d direction;

			{
				real_euler_angles2d angles;

				angles.yaw = decal->yaw * DECAL_YAW_SCALE;
				angles.pitch = decal->pitch * DECAL_PITCH_SCALE;
				vector3d_from_euler_angles2d(&direction, &angles);
			}

			if (collision_test_vector(_collision_test_environment_flags, &decal->position, &direction, NONE, &collision))
			{
				if (cluster->first_runtime_decal_index != NONE && structure_decal_index - cluster->first_runtime_decal_index < cluster->runtime_decal_count)
				{
					OLD_render_debug_sphere(true, &collision.point, DEBUG_DECAL_SPHERE_RADIUS, global_real_argb_yellow);
				}
				else
				{
					OLD_render_debug_sphere(true, &collision.point, DEBUG_DECAL_SPHERE_RADIUS, global_real_argb_orange);
				}
			}
			else
			{
				OLD_render_debug_sphere(true, &decal->position, DEBUG_DECAL_SPHERE_RADIUS, global_real_argb_red);
			}

			OLD_render_debug_string_at_point(&decal->position, tag_name_strip_path(tag_get_name(decal_definition_index)), global_real_argb_green);
		}
	}
}

static void render_debug_vector_palette(void)
{
	if (debug_vector_palette)
	{
		real_point3d palette_center = *global_origin3d;
		long index;

		if (render.user_index != NONE)
		{
			long unit_index = players_user_is_active(render.user_index) ? player_get(player_index_from_user_index(render.user_index))->unit_index : NONE;

			if (unit_index != NONE)
			{
				unit_datum const *unit = unit_get(unit_index);

				point_from_line3d(&unit->object.position, &unit->object.forward, 1.0f, &palette_center);
			}
		}

		for (index = 0; index < NUMBER_OF_ENTRIES_IN_PALETTE; index++)
		{
			real_vector3d normal;
			real_point3d endpoint;
			real_argb_color color;

			normal.i = 2.0f * (PIXEL32_RED(global_vector_palette[index]) / 255.0f) - 1.0f;
			normal.j = 2.0f * (PIXEL32_GREEN(global_vector_palette[index]) / 255.0f) - 1.0f;
			normal.k = 2.0f * (PIXEL32_BLUE(global_vector_palette[index]) / 255.0f) - 1.0f;
			normalize3d(&normal);

			color.alpha = 1.0f;
			color.red = PIXEL32_RED(global_vector_palette[index]) / 255.0f;
			color.green = PIXEL32_GREEN(global_vector_palette[index]) / 255.0f;
			color.blue = PIXEL32_BLUE(global_vector_palette[index]) / 255.0f;

			point_from_line3d(&palette_center, &normal, 1.0f, &endpoint);
			OLD_render_debug_point(true, &endpoint, DEBUG_VECTOR_PALETTE_POINT_RADIUS, &color);
		}
	}
}

void render_debug_draw_subcluster(structure_cluster const *cluster, structure_cluster_data const *cluster_data, long subcluster_index, real_argb_color const *color, bool outline)
{
	structure_subcluster const *subcluster = TAG_BLOCK_GET_ELEMENT(&cluster->subclusters, subcluster_index, structure_subcluster);
	unsigned long visible_flags[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_STRIP_SECTIONS_PER_CLUSTER)];
	s_render_debug_subcluster_data user_data;
	long subcluster_strip_section_index;
	long part_index;

	csmemset(visible_flags, 0, sizeof(visible_flags));

	for (subcluster_strip_section_index = 0; subcluster_strip_section_index < subcluster->strip_section_reference_count; subcluster_strip_section_index++)
	{
		structure_strip_section_reference const *reference = TAG_BLOCK_GET_ELEMENT(&cluster_data->strip_section_references, subcluster->first_strip_section_reference_index + subcluster_strip_section_index, structure_strip_section_reference);

		BIT_VECTOR_SET_FLAG(visible_flags, reference->strip_section_index, true);
	}

	user_data.cluster = cluster;
	user_data.color = color;
	user_data.outline = outline;

	for (part_index = 0; part_index < cluster_data->geometry.parts.count; part_index++)
	{
		geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&cluster_data->geometry.parts, part_index, geometry_part);

		structure_material_enumerate_strip_sections(cluster, cluster_data, part, (long const *)visible_flags, draw_debug_subcluster_callback, &user_data);
	}
}

static void draw_debug_subcluster_callback(structure_cluster const *cluster, structure_cluster_data const *cluster_data, geometry_part const *part, long first_strip_index, long strip_length, long triangle_count, void *data)
{
	s_render_debug_subcluster_data const *draw_data = (s_render_debug_subcluster_data const *)data;
	word const *strip = (word const *)cluster_data->geometry.strip_indices.address;
	long polygon_count = strip_length - 2;
	word const *part_indices = &strip[first_strip_index];
	long strip_index;
	bool is_degenerate;

	for (strip_index = 0; strip_index < polygon_count; strip_index++)
	{
		bool flipped = ((strip_index + first_strip_index) & 1) != (part->strip_start_index & 1);
		word triangle[3];

		triangle[0] = part_indices[strip_index + (flipped ? 1 : 0)];
		triangle[1] = part_indices[strip_index + (flipped ? 0 : 1)];
		triangle[2] = part_indices[strip_index + 2];
		is_degenerate = triangle[0] == triangle[1] || triangle[1] == triangle[2] || triangle[2] == triangle[0];

		if (!is_degenerate)
		{
			real_point3d triangle_points[3];
			bool valid = rasterizer_debug_get_cluster_vertex_position(cluster, cluster_data, triangle[0], &triangle_points[0]);

			valid = valid && rasterizer_debug_get_cluster_vertex_position(cluster, cluster_data, triangle[1], &triangle_points[1]);
			valid = valid && rasterizer_debug_get_cluster_vertex_position(cluster, cluster_data, triangle[2], &triangle_points[2]);

			if (valid && draw_data->outline)
			{
				OLD_render_debug_line(true, &triangle_points[0], &triangle_points[1], draw_data->color);
				OLD_render_debug_line(true, &triangle_points[0], &triangle_points[2], draw_data->color);
				OLD_render_debug_line(true, &triangle_points[1], &triangle_points[2], draw_data->color);
			}
			else if (valid)
			{
				OLD_render_debug_triangle(true, &triangle_points[0], &triangle_points[1], &triangle_points[2], draw_data->color);
			}
		}
	}
}
