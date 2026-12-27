#ifndef __RENDER_SPRITE_H__
#define __RENDER_SPRITE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"

/* ---------- constants */

enum
{
	_build_sprites_screen_space_bit = 0,
	NUMBER_OF_BUILD_SPRITES_FLAGS
};

enum
{
	_build_sprite_viewer_space_bit = 0,
	_build_sprite_u_mirror_bit,
	_build_sprite_v_mirror_bit,
	NUMBER_OF_BUILD_SPRITE_FLAGS
};

enum
{
	_build_sprite_normal = 0,
	_build_sprite_parallel,
	_build_sprite_perpendicular,
	NUMBER_OF_BUILD_SPRITE_ORIENTATIONS
};

enum
{
	_build_sprite_rotational_viewer_space_bit = 0,
	_build_sprite_rotational_sideways_rotation_animates_bit,
	NUMBER_OF_BUILD_SPRITE_ROTATIONAL_FLAGS
};

enum
{
	MAXIMUM_NUMBER_OF_BUILD_SPRITE_BITMAPS = 8
};

/* ---------- forward declarations */

struct bitmap_data;
union real_argb_color;
struct shader_effect;

#ifdef TAG_BUILD
struct enum_definition;
#endif

/* ---------- types */

/* The vertex shader turns the corner around the origin. */
struct dynamic_unlit_billboarded_vertex
{
	real_point2d corner;
	long unused08[2];
	real_vector3d direction;
	real unknown1c;
	real_point2d texcoord;
	real_point3d origin;
	real scale;
	real rotation;
	long unused3c[2];
	unsigned long color;
};

/* The sprites that share a bitmap. */
struct build_sprite_group
{
	dynamic_unlit_billboarded_vertex *vertices;
	short sprite_count;
	word pad;
	long bitmap_group_index;
	long bitmap_index;
};

struct build_sprite_data
{
	long bitmap_group_index;
	short maximum_sprite_count;
	word pad06;
	shader_effect const *shader;
	short sprite_count;
	word pad0e;
	unsigned long flags;
	real_point3d centroid;
	short group_count;
	word pad22;
	build_sprite_group groups[MAXIMUM_NUMBER_OF_BUILD_SPRITE_BITMAPS];
};

/* ---------- prototypes */

void build_sprite_prepare_for_window(void);

/* Everything between begin and end is built once for every bitmap, until the submission is done. */
void build_sprites_submission_begin(build_sprite_data *data);
bool build_sprites_submission_get_done(build_sprite_data *data);

void build_sprites_begin(build_sprite_data *data, short maximum_sprite_count, long bitmap_group_index, shader_effect const *shader, unsigned long flags);
void build_sprites_end(build_sprite_data *data);
void build_sprite(build_sprite_data *data, short mode, short sequence_index, short sprite_index, real_point3d const *untransformed_origin, real_vector3d const *untransformed_direction, real rotation, real scale, real_argb_color const *color, real fade, unsigned long flags);
real build_sprite_compute_vertex_fade(short fade_mode, real_point3d const *viewer_point, real_vector3d const *viewer_normal);
void build_sprite_rotational(build_sprite_data *data, unsigned long flags, short first_sequence_index, short sprite_index, real_point3d const *untransformed_origin, real_vector3d const *untransformed_axis_of_rotation, real rotation, real scale, real_argb_color const *color, real fade);

/* ---------- globals */

extern bool debug_sprites;

#ifdef TAG_BUILD
extern enum_definition global_sprite_render_orientations_enum;
#endif

#endif // __RENDER_SPRITE_H__
