#ifndef __DATA_COMPRESS_H__
#define __DATA_COMPRESS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

byte data_compress(void *uncompressed_buffer, unsigned long uncompressed_size, void *compressed_buffer, unsigned long *compressed_size, unsigned long maximum_compressed_size);
unsigned long data_decompressed_size(void *compressed_buffer, unsigned long compressed_size);
byte data_decompress(void *compressed_buffer, unsigned long compressed_size, void *decompressed_buffer, unsigned long *decompressed_size, unsigned long maximum_decompressed_size);

#endif // __DATA_COMPRESS_H__
