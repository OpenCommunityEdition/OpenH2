#ifndef __WDP_H__
#define __WDP_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct bitmap_data;

/* ---------- prototypes */

/* Windows digital photo, as the compression of bitmaps in map files. In these programs only its frame is left, the pixels go through zlib.
   Messages of cache_file_builder.cpp name wdp_initialize and wdp_set_encoder_options, the other names are ours. All results are HRESULTs. */

long wdp_initialize(void);
void wdp_dispose(void);
long wdp_set_encoder_options(char color_compression_quality, char alpha_compression_quality, char overlap, char color_subsampling);
long wdp_compress_bitmap(bitmap_data *bitmap, long buffer_size, void *buffer, long *compressed_size);
long wdp_decompress_bitmap(bitmap_data *bitmap, bool allocate_pixels);

#endif // __WDP_H__
