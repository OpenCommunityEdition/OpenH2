/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/byte_swapping.h"
#include "memory/data_compress.h"
#include "memory/memory_pool.h"
#include "zlib/blam_zlib_memory.h"

/* ---------- constants */

#define THIS_FILE "..\\memory\\data_compress.cpp"

/* ---------- types */

struct compressed_header
{
	unsigned long size;
};

/* ---------- public code */

byte data_compress(void *uncompressed_buffer, unsigned long uncompressed_size, void *compressed_buffer, unsigned long *compressed_size, unsigned long maximum_compressed_size)
{
	byte success = false;

	if (maximum_compressed_size >= sizeof(compressed_header))
	{
		compressed_header *header = (compressed_header *)compressed_buffer;

		header->size = SWAP4(uncompressed_size);
		*compressed_size = maximum_compressed_size - sizeof(compressed_header);

		if (compress2((byte *)compressed_buffer + sizeof(compressed_header), compressed_size, (byte *)uncompressed_buffer, uncompressed_size, Z_BEST_COMPRESSION) == Z_OK)
		{
			*compressed_size += sizeof(compressed_header);
			success = true;
		}
	}

	return success;
}

byte data_decompress(void *compressed_buffer, unsigned long compressed_size, void *decompressed_buffer, unsigned long *decompressed_size, unsigned long maximum_decompressed_size)
{
	byte success = false;

	*decompressed_size = data_decompressed_size(compressed_buffer, compressed_size);

	if (uncompress((byte *)decompressed_buffer, decompressed_size, (byte *)compressed_buffer + sizeof(compressed_header), compressed_size) == Z_OK)
	{
		success = true;
	}

	return success;
}

unsigned long data_decompressed_size(void const *compressed_buffer, unsigned long compressed_size)
{
	unsigned long size = 0;

	if (compressed_size >= sizeof(compressed_header))
	{
		compressed_header const *header = (compressed_header const *)compressed_buffer;

		size = SWAP4(header->size);
	}

	return size;
}

bool runtime_data_compress(void const *uncompressed_buffer, unsigned long uncompressed_size, void *compressed_buffer, unsigned long *compressed_size, unsigned long maximum_compressed_size, e_zlib_compression_level compression_level, unsigned long scratch_size, void *scratch_buffer)
{
	bool success = false;

	match_assert(THIS_FILE, 98, scratch_size>=k_data_compression_scratch_size);
	match_assert(THIS_FILE, 99, scratch_buffer);

	if (maximum_compressed_size >= sizeof(compressed_header))
	{
		s_memory_pool *zlib_pool = fixed_memory_pool_new("zlib pool", scratch_buffer, scratch_size);

		if (zlib_pool)
		{
			s_blam_zlib_memory zlib_memory;
			compressed_header *header;

			blam_zlib_initialize(zlib_pool, &zlib_memory);

			header = (compressed_header *)compressed_buffer;
			header->size = SWAP4(uncompressed_size);

			*compressed_size = maximum_compressed_size - sizeof(compressed_header);

			if (compress3((byte *)compressed_buffer + sizeof(compressed_header), compressed_size, (byte const *)uncompressed_buffer, uncompressed_size, compression_level, blam_zlib_malloc, blam_zlib_free, &zlib_memory) == Z_OK)
			{
				*compressed_size += sizeof(compressed_header);
				success = true;
			}

			blam_zlib_dispose(&zlib_memory);
			fixed_memory_pool_free(zlib_pool);
		}
	}

	return success;
}

bool runtime_data_decompress(void const *compressed_buffer, unsigned long compressed_size, void *decompressed_buffer, unsigned long *decompressed_size, unsigned long maximum_decompressed_size, unsigned long scratch_size, void *scratch_buffer)
{
	bool success = false;

	match_assert(THIS_FILE, 143, scratch_size>=k_data_decompression_scratch_size);
	match_assert(THIS_FILE, 144, scratch_buffer);

	s_memory_pool *zlib_pool = fixed_memory_pool_new("zlib pool", scratch_buffer, scratch_size);

	if (zlib_pool)
	{
		s_blam_zlib_memory zlib_memory;

		blam_zlib_initialize(zlib_pool, &zlib_memory);

		*decompressed_size = data_decompressed_size(compressed_buffer, compressed_size);

		if (uncompress2((byte *)decompressed_buffer, decompressed_size, (byte const *)compressed_buffer + sizeof(compressed_header), compressed_size, blam_zlib_malloc, blam_zlib_free, &zlib_memory) == Z_OK)
		{
			success = true;
		}

		blam_zlib_dispose(&zlib_memory);
		fixed_memory_pool_free(zlib_pool);
	}

	return success;
}
