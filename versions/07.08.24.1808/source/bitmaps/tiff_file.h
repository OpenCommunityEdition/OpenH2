#ifndef __TIFF_FILE_H__
#define __TIFF_FILE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct bitmap_data;
union rectangle2d;
struct s_file_reference;

/* ---------- prototypes */

bool tiff_get_bounds(s_file_reference const *file, unsigned long *width, unsigned long *height);
char const *tiff_export(s_file_reference const *file, bitmap_data *in_bitmap);
char const *tiff_import(s_file_reference const *file, bitmap_data **bitmap_reference, rectangle2d const *bounds, short desired_encoding);
char const *tiff_export_raw(s_file_reference const *file, bitmap_data *bitmap);
char const *tiff_export_begin_tiled(s_file_reference const *file, long image_width, long image_height, long tile_width, long tile_height, void **handle);
char const *tiff_export_add_tile(void *handle, bitmap_data *bitmap, long x, long y);
char const *tiff_export_end_tiled(void *handle);

#endif // __TIFF_FILE_H__
