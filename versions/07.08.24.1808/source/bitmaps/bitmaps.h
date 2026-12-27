#ifndef __BITMAPS_H__
#define __BITMAPS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"

/* ---------- constants */

#define BITMAPS_H "e:\\h2v\\main\\source\\bitmaps\\bitmaps.h"

enum
{
	k_bitmap_signature = 'bitm'
};

enum
{
#ifdef TAG_BUILD
	k_maximum_bitmap_width = 2048,
	k_maximum_bitmap_height = 2048,
#else
	k_maximum_bitmap_width = 30000,
	k_maximum_bitmap_height = 30000,
#endif
	k_maximum_bitmap_depth = 256
};

enum
{
	k_compressed_block_dimension = 4,
	k_compressed_block_pixel_count = k_compressed_block_dimension * k_compressed_block_dimension
};

enum e_bitmap_type
{
	_bitmap_type_2d = 0,
	_bitmap_type_3d,
	_bitmap_type_cube_map,
	k_bitmap_type_count
};

enum e_bitmap_format
{
	_bitmap_format_a8 = 0,
	_bitmap_format_y8,
	_bitmap_format_ay8,
	_bitmap_format_a8y8,
	_bitmap_format_unused1,
	_bitmap_format_unused2,
	_bitmap_format_r5g6b5,
	_bitmap_format_unused3,
	_bitmap_format_a1r5g5b5,
	_bitmap_format_a4r4g4b4,
	_bitmap_format_x8r8g8b8,
	_bitmap_format_a8r8g8b8,
	_bitmap_format_unused4,
	_bitmap_format_unused5,
	_bitmap_format_dxt1,
	_bitmap_format_dxt3,
	_bitmap_format_dxt5,
	_bitmap_format_p8_bump,
	_bitmap_format_p8,
	_bitmap_format_argbfp32,
	_bitmap_format_rgbfp32,
	_bitmap_format_rgbfp16,
	_bitmap_format_v8u8,
	_bitmap_format_g8b8,
	k_bitmap_format_count,

	k_bitmap_first_compressed_format = _bitmap_format_dxt1,
	k_bitmap_last_compressed_format = _bitmap_format_dxt5
};

enum
{
	_bitmap_has_power_of_two_dimensions_bit = 0,
	_bitmap_compressed_bit,
	_bitmap_palettized_bit,
	_bitmap_swizzled_bit,
	_bitmap_linear_bit,
	_bitmap_format_v16u16_bit,
	_bitmap_mipmap_debug_level_bit,

	/* Blocks until the texture is there although the low detail one is available. */
	_bitmap_prefer_stutter_bit,

	_bitmap_free_on_delete_bit,
	_bitmap_cached_bit,

	/* Waits in the queue of predicted textures of the texture cache. */
	_bitmap_predicted_bit,

	/* The caller sets base_address. */
	_bitmap_preallocated_bit,

	/* Set together with _bitmap_swizzled_bit when the pixels are written for the game. The name is a guess. */
	_bitmap_swizzled_by_tool_bit,

	/* New since 2004, only counted here. */
	_bitmap_unknown13_bit,

	k_bitmap_flag_count
};

enum e_bitmap_usage
{
	_bitmap_usage_additive = 0,
	_bitmap_usage_multiplicative,
	_bitmap_usage_detail,
	_bitmap_usage_vector,
	k_bitmap_usage_count
};

enum e_bitmap_cache_usage
{
	_bitmap_cache_usage_default = 0,
	_bitmap_cache_usage_environment,
	_bitmap_cache_usage_environment_bump,
	_bitmap_cache_usage_environment_lightmap,
	_bitmap_cache_usage_scenery,
	_bitmap_cache_usage_scenery_bump,
	_bitmap_cache_usage_weapon,
	_bitmap_cache_usage_weapon_bump,
	_bitmap_cache_usage_vehicle,
	_bitmap_cache_usage_vehicle_bump,
	_bitmap_cache_usage_biped,
	_bitmap_cache_usage_biped_bump,
	_bitmap_cache_usage_object,
	_bitmap_cache_usage_object_bump,
	_bitmap_cache_usage_effect,
	_bitmap_cache_usage_hud,
	_bitmap_cache_usage_ui,
	_bitmap_cache_usage_sky,
	_bitmap_cache_usage_first_person,
	_bitmap_cache_usage_rasterizer,
	k_bitmap_cache_usage_count
};

/* Every size is stored on its own. They are the mipmaps from 0, 1 and 2 on. */
enum e_texture_size
{
	_texture_size_standard = 0,
	_texture_size_medium,
	_texture_size_low,
	k_texture_size_count,
	k_texture_size_first = _texture_size_standard
};

static real const k_texture_size_standard_mipmap_offset = 0.0f;
static real const k_texture_size_medium_mipmap_offset = 1.0f;
static real const k_texture_size_low_mipmap_offset = 2.0f;

enum e_cube_map_face
{
	_cube_map_positive_x = 0,
	_cube_map_negative_x,
	_cube_map_positive_y,
	_cube_map_negative_y,
	_cube_map_positive_z,
	_cube_map_negative_z,
	k_cube_map_faces_count
};

/* ---------- types */

/* Is turned into a D3DBaseTexture, of the same size, when it is first used: the value of 'initialized', which is where
   the texture's flags are, tells which of the two it is. */
struct s_low_detail_format
{
	long initialized;
	long pixels_offset;
	long pixels_size;
	short format;
	short width;
	short height;
	short depth;
};

/* rasterizer_globals.frame_index at two moments. The names are ours; packed because they lie at 0x5C. */
#pragma pack(push, 4)
struct s_bitmap_frame_indices
{
	__int64 hardware_format_created;
	__int64 last_used;
};
#pragma pack(pop)

#ifndef TAG_BUILD
/* The names are ours. */
struct s_bitmap_load_state
{
	bool volatile done;
	long task_id;
};
#endif

struct bitmap_data
{
	unsigned long signature;
	short width;
	short height;
	char depth;
	byte more_flags;
	short type;
	short format;
	word flags;
	point2d registration_point;
	short mipmap_count;

	/* In hundredths of a mipmap. */
	byte lod_bias;

	c_enum<e_bitmap_cache_usage, byte, _bitmap_cache_usage_default, k_bitmap_cache_usage_count> usage;
	long pixels_offset;
	long cache_pixels_offset[k_texture_size_count];
	long cache_block_index[k_texture_size_count];
	long pixels_size[k_texture_size_count];
	void *cache_base_address[k_texture_size_count];
	long tag_index;
	void *hardware_format;
	void *base_address;

	/* The low detail format is enough from this level of detail on. */
	real low_detail_lod;

	union
	{
		s_low_detail_format low_detail_format; // of 2004, for code that is not converted yet
		s_bitmap_frame_indices frame_indices;
	};

#ifdef TAG_BUILD
	/* Until when hardware_format can be used without touching the cache block. */
	long hardware_format_lruv_age;
#else
	/* while the pixels are read from the map file */
	s_bitmap_load_state *load_state;
#endif
};

/* ---------- forward declarations */

enum e_add_resource_result;
union real_point2d;
union real_vector3d;

/* ---------- prototypes */

char const *bitmap_type_get_string(short type);
char const *bitmap_format_get_string(short format);
short bitmap_format_get_bits_per_pixel(short format);
bool bitmap_format_is_compressed(short format);
unsigned long bitmap_format_to_a8r8g8b8(short format, void const *mipmap_address, long pixel_index);
unsigned long bitmap_2d_get_pixel(bitmap_data const *bitmap, real_point2d const *point, real lod);
void bitmap_cube_map_get_vector(bitmap_data const *bitmap, long face_index, long x, long y, real_vector3d *vector);
unsigned long bitmap_cube_map_get_pixel(bitmap_data const *bitmap, real_vector3d const *vector, real lod);
void bitmap_3d_slice_extract(bitmap_data const *source_bitmap, short source_mipmap_index, short source_slice_index, bitmap_data *slice_bitmap);
void bitmap_3d_slice_insert(bitmap_data const *slice_bitmap, bitmap_data *destination_bitmap, short destination_mipmap_index, short destination_slice_index);
void bitmap_cube_map_face_extract(bitmap_data const *source_bitmap, short source_mipmap_index, short source_face_index, bitmap_data *face_bitmap);
void bitmap_cube_map_face_insert(bitmap_data const *face_bitmap, bitmap_data *destination_bitmap, short destination_mipmap_index, short destination_face_index);
short bitmap_get_max_mipmap_count(bitmap_data const *bitmap);
long bitmap_get_pixel_count(bitmap_data const *bitmap);
short bitmap_mipmap_get_width(bitmap_data const *bitmap, short mipmap_index);
short bitmap_mipmap_get_height(bitmap_data const *bitmap, short mipmap_index);
short bitmap_mipmap_get_depth(bitmap_data const *bitmap, short mipmap_index);
long bitmap_mipmap_get_pixel_count(bitmap_data const *bitmap, short mipmap_index);
long bitmap_mipmap_get_pixel_data_size(bitmap_data const *bitmap, short mipmap_index);
long bitmap_size_get_mipmap_pixel_size(short width, short height, short depth, short bitmap_format, short row_byte_alignment, short mipmap_index);
long bitmap_size_get_total_pixel_size(short width, short height, short depth, short bitmap_format, short row_byte_alignment, short mipmap_count);
void bitmap_byte_swap_pixels(bitmap_data *bitmap);
bool bitmap_verify(bitmap_data const *bitmap, bool import);
e_add_resource_result bitmap_write_to_cache(bitmap_data *bitmap, void *context, void *scratch_space, long scratch_space_size, e_add_resource_result (*write_function)(void *context, void const *data, long size, long *offset));
bool bitmap_write_pixels_to_buffer(bitmap_data *bitmap, long mipmap_index, long buffer_size, void *buffer, long *pixels_size);
bitmap_data *bitmap_2d_new(short width, short height, short mipmap_count_excluding_highest, short format, word flags);
bitmap_data *bitmap_3d_new(short width, short height, short depth, short mipmap_count_excluding_highest, short format, word flags);
bitmap_data *bitmap_cube_map_new(short width, short mipmap_count_excluding_highest, short format, word flags);
void bitmap_rebuild(bitmap_data *bitmap);
void bitmap_changed(bitmap_data *bitmap);
void bitmap_delete(bitmap_data *bitmap);
void *bitmap_2d_address(bitmap_data const *bitmap, short x, short y, short mipmap_index);
void *bitmap_3d_address(bitmap_data const *bitmap, short x, short y, short z, short mipmap_index);
void *bitmap_cube_map_address(bitmap_data const *bitmap, short x, short y, short face_index, short mipmap_index);
void *bitmap_mipmap_address(bitmap_data const *bitmap, short mipmap_index);
long bitmap_get_pixel_data_size(bitmap_data const *bitmap);
long bitmap_mipmap_get_row_pitch(bitmap_data const *bitmap, short mipmap_index);
char const *bitmap_cache_usage_get_string(e_bitmap_cache_usage usage);

/* ---------- inline code */

/* Unlike the other operators of this kind, it returns the new value. */
inline e_texture_size operator++(e_texture_size &value, int)
{
	value = (e_texture_size)(value + 1);

	return value;
}

inline ENUM_POSTFIX_INCREMENT(e_bitmap_cache_usage)

inline real texture_size_get_mipmap_offset(e_texture_size texture_size)
{
	real mipmap_offset_table[k_texture_size_count] =
	{
		k_texture_size_standard_mipmap_offset,
		k_texture_size_medium_mipmap_offset,
		k_texture_size_low_mipmap_offset
	};

	match_assert(BITMAPS_H, 205, (texture_size >= k_texture_size_first) && (texture_size < k_texture_size_count));

	return mipmap_offset_table[texture_size];
}

inline bool low_detail_format_is_d3d(s_low_detail_format *low_detail_format)
{
	return low_detail_format->initialized > 0;
}

#endif // __BITMAPS_H__
