#ifndef __BITMAP_UTILITIES_H__
#define __BITMAP_UTILITIES_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct bitmap_data;

/* ---------- prototypes */

void bitmap_fill(bitmap_data *bitmap, unsigned long fill_color);
void bitmap_fill_level(bitmap_data *bitmap, short mipmap_index, unsigned long fill_color);
void bitmap_fill_pixel16_level(bitmap_data *bitmap, short mipmap_index, word fill_color);
void bitmap_alpha_to_rgb(bitmap_data *bitmap);
bitmap_data *bitmap_clone(bitmap_data const *source_bitmap);
bitmap_data *bitmap_clone_sub_mipmap_chain(bitmap_data const *source_bitmap, long starting_source_level, long dest_level_count);
bitmap_data *bitmap_extract_mipmap(bitmap_data const *source_bitmap, short mipmap_index);
bitmap_data *bitmap_expand(bitmap_data const *source_bitmap, real source_offset_x, real source_offset_y, real source_size_x, real source_size_y, short destination_size_x, short destination_size_y);
void bitmap_add(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap);
void bitmap_convert_signed_components(bitmap_data *bitmap);
bitmap_data *bitmap_shrink(bitmap_data const *source_bitmap, short scale, short alpha_bias, real gamma, bool ignore_zero_alpha, bool signed_components);
void bitmap_fade(bitmap_data *bitmap, unsigned long fade_color, real fade_amount, bool signed_components);
void bitmap_smooth(bitmap_data *bitmap, real filter_size);
void bitmap_sharpen(bitmap_data *bitmap, real sharpen_amount);
void bitmap_alpha_bleed(bitmap_data *bitmap, short passes);
void bitmap_height_map(bitmap_data *bitmap, bool use_sharp_filter, bool clamp, real bump_height, long usage, bool swap_axes);
void bitmap_vector_map(bitmap_data *bitmap);
void bitmap_compress_to_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short destination_mipmap_index, unsigned long const *transparent_color);
void bitmap_uncompress_from_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short source_mipmap_index);

#endif // __BITMAP_UTILITIES_H__
