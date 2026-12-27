#ifndef __DATA_COMPRESS_H__
#define __DATA_COMPRESS_H__
#pragma once

/* ---------- constants */

enum
{
	k_data_compression_scratch_size = 300 * 1024,
	k_data_decompression_scratch_size = 64 * 1024
};

enum e_zlib_compression_level
{
	k_zlib_compression_fast = 1,
	k_zlib_compression_good = 3,
	k_zlib_compression_best = 9
};

/* ---------- prototypes */

byte data_compress(void *uncompressed_buffer, unsigned long uncompressed_size, void *compressed_buffer, unsigned long *compressed_size, unsigned long maximum_compressed_size);
unsigned long data_decompressed_size(void const *compressed_buffer, unsigned long compressed_size);
bool runtime_data_compress(void const *uncompressed_buffer, unsigned long uncompressed_size, void *compressed_buffer, unsigned long *compressed_size, unsigned long maximum_compressed_size, e_zlib_compression_level compression_level, unsigned long scratch_size, void *scratch_buffer);
bool runtime_data_decompress(void const *compressed_buffer, unsigned long compressed_size, void *decompressed_buffer, unsigned long *decompressed_size, unsigned long maximum_decompressed_size, unsigned long scratch_size, void *scratch_buffer);
byte data_decompress(void *compressed_buffer, unsigned long compressed_size, void *decompressed_buffer, unsigned long *decompressed_size, unsigned long maximum_decompressed_size);

#endif // __DATA_COMPRESS_H__
