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
#ifdef TAG_BUILD
	,
	NUMBER_OF_BITMAP_GROUP_USAGES = k_bitmap_group_usage_count
#endif
};

enum e_bitmap_group_type
{
	_bitmap_group_type_2d_textures = 0,
	_bitmap_group_type_3d_textures,
	_bitmap_group_type_cube_maps,
	_bitmap_group_type_sprites,
	_bitmap_group_type_interface_bitmaps,
	k_bitmap_group_type_count
#ifdef TAG_BUILD
	,
	NUMBER_OF_BITMAP_GROUP_TYPES = k_bitmap_group_type_count
#endif
};

#ifdef TAG_BUILD

enum
{
	_bitmap_group_format_compressed_color_key_transparency = 0,
	_bitmap_group_format_compressed_explicit_alpha,
	_bitmap_group_format_compressed_interpolated_alpha,
	_bitmap_group_format_16bit_color,
	_bitmap_group_format_32bit_color,
	_bitmap_group_format_monochrome,
	NUMBER_OF_BITMAP_GROUP_FORMATS
};

enum
{
	_bitmap_group_diffusion_dither_bit = 0,
	_bitmap_group_disable_vector_compression_bit,
	_bitmap_group_uniform_sprite_sequences_bit,
	_bitmap_group_extract_sprites_filthy_bug_fix_bit,
	_bitmap_group_use_sharp_bump_filter_bit,
	_bitmap_group_unused_bit,
	_bitmap_group_use_clamped_bump_filter_bit,
	_bitmap_group_invert_detail_fade_bit,
	_bitmap_group_swap_vector_axes_bit,
	_bitmap_group_convert_from_signed_bit,
	_bitmap_group_convert_to_signed_bit,
	_bitmap_group_import_mipmap_chains_bit,
	_bitmap_group_intentionally_true_color_bit,
	k_bitmap_group_flag_count
};

enum
{
	_bitmap_group_sprite_budget_32 = 0,
	_bitmap_group_sprite_budget_64,
	_bitmap_group_sprite_budget_128,
	_bitmap_group_sprite_budget_256,
	_bitmap_group_sprite_budget_512,
	_bitmap_group_sprite_budget_1024,
	k_bitmap_group_sprite_budget_count
};

enum
{
	_bitmap_group_sprite_usage_blend_add_sub_max = 0,
	_bitmap_group_sprite_usage_mul_min,
	_bitmap_group_sprite_usage_double_multiply,
	k_bitmap_group_sprite_usage_count
};

enum
{
	_bitmap_group_force_format_default = 0,
	_bitmap_group_force_format_g8b8,
	_bitmap_group_force_format_dxt1,
	_bitmap_group_force_format_dxt3,
	_bitmap_group_force_format_dxt5,
	_bitmap_group_force_format_ay8,
	_bitmap_group_force_format_a4r4g4b4,
	k_bitmap_group_force_format_count
};

enum
{
	_bitmap_group_wdp_color_subsampling_400 = 0,
	_bitmap_group_wdp_color_subsampling_420,
	_bitmap_group_wdp_color_subsampling_422,
	_bitmap_group_wdp_color_subsampling_444,
	k_bitmap_group_wdp_color_subsampling_count
};

enum
{
	BITMAP_GROUP_VERSION = 7,
	BITMAP_GROUP_SHOW_BITMAP_CUSTOM_ID = 'bshw',

	MAXIMUM_BITMAPS_PER_BITMAP_GROUP = 65536,
	MAXIMUM_SEQUENCES_PER_BITMAP_GROUP = 256,
	MAXIMUM_SPRITES_PER_SEQUENCE = 64,
	MAXIMUM_BITMAP_PIXELS_SIZE = 1024 * MEG
};

#endif // TAG_BUILD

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

	/* how the pixels are compressed in the cache file */
	char wdp_color_compression_quality;
	char wdp_alpha_compression_quality;
	char wdp_overlap;
	char wdp_color_subsampling;
};

/* ---------- forward declarations */

struct bitmap_data;
#ifdef TAG_BUILD
struct tag_reference_definition;
#endif

/* ---------- prototypes */

bitmap_data *bitmap_group_try_and_get_bitmap(long bitmap_group_index, short bitmap_index);
real_rectangle2d const *bitmap_group_get_bounding_rect_from_sequence(long bitmap_group_index, short sequence_index, short frame_index);
long bitmap_group_get_bitmap_index_from_sequence(long bitmap_group_index, short sequence_index, short frame_index);
bitmap_data *bitmap_group_get_bitmap_from_sequence(long bitmap_group_index, short sequence_index, short frame_index);

#ifdef TAG_BUILD
short bitmap_group_add_bitmap(bitmap_group *group, short width, short height, short depth, long type, long format, short mipmap_count);
short bitmap_group_add_bitmap_without_pixels(bitmap_group *group, short width, short height, short depth, long type, long format, short mipmap_count);
bool bitmap_group_allocate_pixels(bitmap_group *group);
void bitmap_group_remove_bitmap(bitmap_group *group, long removed_bitmap_index);
void bitmap_group_insert_bitmap(bitmap_group *group, long inserted_bitmap_index, bitmap_data const *source_bitmap);

/* ---------- globals */

extern tag_reference_definition global_bitmap_reference;
extern tag_reference_definition global_bitmap_reference_optional;
extern bool bitmap_downsample;
#endif

#endif // __BITMAP_GROUP_H__
