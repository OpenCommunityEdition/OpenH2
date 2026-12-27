#ifndef __BITMAP_EXTRACT_H__
#define __BITMAP_EXTRACT_H__
#pragma once

/* ---------- forward declarations */

struct bitmap_data;
struct bitmap_group;

/* ---------- prototypes */

bitmap_data *extract_build_debug_plate(bitmap_data const *bitmap, bool alpha_to_rgb, bool include_mipmaps, bool border, long flags);
#ifdef TAG_BUILD
void extract_pixels_from_mipmap(bitmap_data const *source_bitmap, bitmap_data *destination_bitmap, short source_mipmap_index);
#endif
bitmap_data *bitmap_convert_to_a8r8g8b8(bitmap_data const *source_bitmap, short mipmap_index);
bool bitmaps_extract(bitmap_group *group, char const *debug_plate_name);
bool bitmaps_extract_from_plate(bitmap_data const *plate, bitmap_group *group, char const *debug_plate_name);

#endif // __BITMAP_EXTRACT_H__
