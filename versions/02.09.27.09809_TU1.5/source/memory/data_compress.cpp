/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/byte_swapping.h"
#include "memory/data_compress.h"
#include "memory/memory_pool.h"
#include "zlib/blam_zlib_memory.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\memory\\data_compress.cpp"

/* ---------- types */

struct compressed_header
{
	unsigned long size;
};

/* ---------- public code */

unsigned long data_decompressed_size(void const *compressed_buffer, unsigned long compressed_size)
{
	unsigned long size = 0;

#ifdef OPENH2_NATIVE
	/* port: the size field may start at an unaligned address. */
	if (compressed_buffer && compressed_size >= sizeof(compressed_header))
	{
		compressed_header header;
		csmemcpy(&header, compressed_buffer, sizeof(header));
		size = SWAP4(header.size);
	}
#else
	if (compressed_size >= sizeof(compressed_header))
	{
		compressed_header const *header = (compressed_header const *)compressed_buffer;

		size = SWAP4(header->size);
	}
#endif

	return size;
}

bool runtime_data_compress(void const *uncompressed_buffer, unsigned long uncompressed_size, void *compressed_buffer, unsigned long *compressed_size, unsigned long maximum_compressed_size, e_zlib_compression_level compression_level, unsigned long scratch_size, void *scratch_buffer)
{
	bool success = false;

	match_assert(THIS_FILE, 99, scratch_size>=k_data_compression_scratch_size);
	match_assert(THIS_FILE, 100, scratch_buffer);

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
	s_memory_pool *zlib_pool;

#ifdef OPENH2_NATIVE
	/* port: validate both buffers before allocating the pool or calling zlib. */
	if (!decompressed_size)
		return false;
	*decompressed_size = 0;
	if (!compressed_buffer || compressed_size <= sizeof(compressed_header) || !decompressed_buffer ||
		!scratch_buffer || scratch_size < k_data_decompression_scratch_size || scratch_size > LONG_MAX)
		return false;

	unsigned long expected_size = data_decompressed_size(compressed_buffer, compressed_size);
	if (expected_size > maximum_decompressed_size)
		return false;
#endif

	match_assert(THIS_FILE, 144, scratch_size>=k_data_decompression_scratch_size);
	match_assert(THIS_FILE, 145, scratch_buffer);

	zlib_pool = fixed_memory_pool_new("zlib pool", scratch_buffer, scratch_size);

	if (zlib_pool)
	{
		s_blam_zlib_memory zlib_memory;

		blam_zlib_initialize(zlib_pool, &zlib_memory);

#ifdef OPENH2_NATIVE
		/* port: exclude the header and publish only a complete result. */
		unsigned long actual_size = expected_size;
		if (uncompress2((byte *)decompressed_buffer, &actual_size,
			(byte const *)compressed_buffer + sizeof(compressed_header), compressed_size - sizeof(compressed_header),
			blam_zlib_malloc, blam_zlib_free, &zlib_memory) == Z_OK && actual_size == expected_size)
		{
			*decompressed_size = actual_size;
			success = true;
		}
#else
		*decompressed_size = data_decompressed_size(compressed_buffer, compressed_size);

		if (uncompress2((byte *)decompressed_buffer, decompressed_size, (byte const *)compressed_buffer + sizeof(compressed_header), compressed_size, blam_zlib_malloc, blam_zlib_free, &zlib_memory) == Z_OK)
		{
			success = true;
		}
#endif

		blam_zlib_dispose(&zlib_memory);
		fixed_memory_pool_free(zlib_pool);
	}

	return success;
}
