/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/byte_swapping.h"
#include "memory/data_compress.h"
#include "zlib/zlib.h"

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

unsigned long data_decompressed_size(void *compressed_buffer, unsigned long compressed_size)
{
	unsigned long size = 0;

	if (compressed_size >= sizeof(compressed_header))
	{
		compressed_header *header = (compressed_header *)compressed_buffer;

		size = SWAP4(header->size);
	}

	return size;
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
