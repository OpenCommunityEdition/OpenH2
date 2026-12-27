#include "memory/data_compress.h"
#include "memory/byte_swapping.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\memory\\data_compress.cpp"

struct compressed_header
{
	unsigned long size;
};

struct z_stream_s
{
	byte const *next_in;
	unsigned int avail_in;
	unsigned long total_in;
	byte *next_out;
	unsigned int avail_out;
	unsigned long total_out;
	char const *msg;
	void *state;
	void *(*zalloc)(void *, unsigned int, unsigned int);
	void (*zfree)(void *, void *);
	void *opaque;
	int data_type;
	unsigned long adler;
	unsigned long reserved;
};

static_assert(sizeof(z_stream_s) == 0x58, "z_stream_s");

enum
{
	Z_OK = 0,
	Z_STREAM_END = 1,
	Z_FINISH = 4
};

extern "C" int deflateInit_(z_stream_s *stream, int level, char const *version, int stream_size);
extern "C" int deflate(z_stream_s *stream, int flush);
extern "C" int deflateEnd(z_stream_s *stream);
extern "C" int inflateInit_(z_stream_s *stream, char const *version, int stream_size);
extern "C" int inflate(z_stream_s *stream, int flush);

extern void *blam_zlib_malloc(void *context, unsigned int count, unsigned int size);
extern void blam_zlib_free(void *context, void *pointer);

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
		compressed_header *header = (compressed_header *)compressed_buffer;
		header->size = SWAP4(uncompressed_size);
		*compressed_size = maximum_compressed_size - sizeof(compressed_header);

		z_stream_s stream;
		stream.next_in = (byte const *)uncompressed_buffer;
		stream.avail_in = uncompressed_size;
		stream.next_out = (byte *)compressed_buffer + sizeof(compressed_header);
		stream.avail_out = *compressed_size;
		stream.zalloc = blam_zlib_malloc;
		stream.zfree = blam_zlib_free;

		if (deflateInit_(&stream, compression_level, "1.2.3", sizeof(stream)) == Z_OK &&
			deflate(&stream, Z_FINISH) == Z_STREAM_END)
		{
			*compressed_size += sizeof(compressed_header);
			success = true;
		}

		deflateEnd(&stream);
	}

	return success;
}

bool runtime_data_decompress(void const *compressed_buffer, unsigned long compressed_size, void *decompressed_buffer, unsigned long *decompressed_size, unsigned long maximum_decompressed_size, unsigned long scratch_size, void *scratch_buffer)
{
	bool success = false;

	match_assert(THIS_FILE, 143, scratch_size>=k_data_decompression_scratch_size);
	match_assert(THIS_FILE, 144, scratch_buffer);

	z_stream_s stream;
	stream.next_in = (byte const *)compressed_buffer + sizeof(compressed_header);
	stream.avail_in = compressed_size;
	stream.next_out = (byte *)decompressed_buffer;
	stream.avail_out = *decompressed_size;
	stream.zalloc = blam_zlib_malloc;
	stream.zfree = blam_zlib_free;

	if (inflateInit_(&stream, "1.2.3", sizeof(stream)) == Z_OK &&
		inflate(&stream, Z_FINISH) == Z_STREAM_END)
	{
		success = true;
	}

	/* The original calls the same cleanup routine on both paths. */
	deflateEnd(&stream);

	return success;
}
