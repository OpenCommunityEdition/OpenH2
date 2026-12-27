#define CSERIES_ASSERT_ACTION_LOOP
#include "cseries/cseries.h"
#include "cache/cache_file_compress_windows.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\cache\\cache_file_compress_windows.cpp"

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

extern "C" int inflateInit2_(z_stream_s *stream, int window_bits, char const *version, int stream_size);
extern "C" int inflateEnd(z_stream_s *stream);
extern "C" int inflate(z_stream_s *stream, int flush);

extern void *blam_zlib_malloc(void *context, unsigned int count, unsigned int size);
extern void blam_zlib_free(void *context, void *pointer);

extern long (*g_cache_file_decompress_block)(void const *, long, void *, long);

long cache_file_decompress_block(void const *src_buffer, long src_size, void *dst_buffer, long dst_size)
{
	match_assert(THIS_FILE, 10, src_buffer && dst_buffer);
	if (g_cache_file_decompress_block)
	{
		return g_cache_file_decompress_block(src_buffer, src_size, dst_buffer, dst_size);
	}

	z_stream_s stream;
	csmemset(&stream, 0, sizeof(stream));
	stream.zalloc = blam_zlib_malloc;
	stream.zfree = blam_zlib_free;

	int error_code = inflateInit2_(&stream, 10, "1.2.3", sizeof(stream));
	match_assert(THIS_FILE, 24, error_code == Z_OK);

	stream.avail_out = dst_size;
	stream.next_out = (byte *)dst_buffer;
	stream.avail_in = src_size;
	stream.next_in = (byte const *)src_buffer;

	error_code = inflate(&stream, Z_FINISH);
	long decompressed_size = stream.total_out;
	match_assert(THIS_FILE, 35, error_code == Z_STREAM_END);

	inflateEnd(&stream);
	match_assert(THIS_FILE, 38, decompressed_size > 0);

	return decompressed_size;
}
