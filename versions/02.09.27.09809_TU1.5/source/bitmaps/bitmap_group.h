#ifndef __BITMAP_GROUP_H__
#define __BITMAP_GROUP_H__
#pragma once

/* ---------- headers */

#include "cache/cache_files.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"
#include "tag_files/tag_group_tags.h"

/* ---------- constants */

/* What the pixels of a bitmap group are for. */
enum e_bitmap_group_usage
{
	_bitmap_group_usage_alpha_blend = 0,
	_bitmap_group_usage_default,
	_bitmap_group_usage_height_map,
	_bitmap_group_usage_detail_map,
	_bitmap_group_usage_light_map,
	_bitmap_group_usage_vector_map,
	_bitmap_group_usage_height_map_blue_255,
	_bitmap_group_usage_embm,
	_bitmap_group_usage_height_map_a8l8,
	_bitmap_group_usage_height_map_g8b8,
	_bitmap_group_usage_height_map_g8b8_with_alpha,
	k_bitmap_group_usage_count
};

enum e_bitmap_group_type
{
	_bitmap_group_type_2d_textures = 0,
	_bitmap_group_type_3d_textures,
	_bitmap_group_type_cube_maps,
	_bitmap_group_type_sprites,
	_bitmap_group_type_interface_bitmaps,
	k_bitmap_group_type_count
};

/* ---------- macros */

#define bitmap_group_get(index) ((struct bitmap_group *)tag_get(BITMAP_GROUP_TAG, index))

/* ---------- types */

struct bitmap_group_sprite
{
	short bitmap_index;
	short bitmap_pad;
	long unused;
	real_rectangle2d bounds;
	real_point2d registration_point;
};

struct bitmap_group_sequence
{
	char name[32];
	short first_bitmap_index;
	short bitmap_count;
	long unused[4];
	tag_block sprites; /* bitmap_group_sprite */
};

struct bitmap_group
{
	short type;
	short format;
	short usage;
	word flags;
	real detail_fade;
	real sharpen_amount;
	real bump_height;
	short sprite_budget_size;
	short sprite_budget_count;
	short import_width;
	short import_height;
	tag_data import_bitmap;
	tag_data pixel_data;
	real smoothing_filter_size;
	real alpha_bias;
	short mipmap_count;
	short sprite_usage;
	short sprite_spacing;
	short force_format;
	tag_block sequences; /* bitmap_group_sequence */
	tag_block bitmaps; /* bitmap_data */
};

/* ---------- forward declarations */

struct bitmap_data;

/* ---------- prototypes */

bitmap_data *bitmap_group_try_and_get_bitmap(long bitmap_group_index, short bitmap_index);
real_rectangle2d const *bitmap_group_get_bounding_rect_from_sequence(long bitmap_group_index, short sequence_index, short frame_index);
long bitmap_group_get_bitmap_index_from_sequence(long bitmap_group_index, short sequence_index, short frame_index);
bitmap_data *bitmap_group_get_bitmap_from_sequence(long bitmap_group_index, short sequence_index, short frame_index);

#endif // __BITMAP_GROUP_H__
