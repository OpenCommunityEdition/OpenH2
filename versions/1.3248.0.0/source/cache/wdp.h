#ifndef __WDP_H__
#define __WDP_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct bitmap_data;

/* ---------- prototypes */

long wdp_initialize(void);
void wdp_dispose(void);
long wdp_set_encoder_options(char color_compression_quality, char alpha_compression_quality, char overlap, char color_subsampling);
long wdp_compress_bitmap(bitmap_data *bitmap, long buffer_size, void *buffer, long *compressed_size);
long wdp_decompress_bitmap(bitmap_data *bitmap, bool allocate_pixels);

#endif // __WDP_H__
