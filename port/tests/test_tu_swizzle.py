"""Exercise TU swizzle writers with small isolated pixel arrays."""

import unittest

from test_tu_bitmaps import bitmap_source, run_probe, section


class TUSwizzle(unittest.TestCase):
    def test_swizzle(self):
        swizzle = "rasterizer/rasterizer_swizzle.cpp"
        run_probe("\n".join((
            bitmap_source(),
            r"""
#include <stdlib.h>
typedef unsigned char byte;
#define match_vassert(...) assert(false)
#define csmemcpy memcpy
static long fail_line;
#define match_malloc(file, line, size) ((line) == fail_line ? nullptr : malloc(size))
#define MIN(a,b) ((a) < (b) ? (a) : (b))
enum { D3DTEXTURE_ALIGNMENT = 8, D3DTEXTURE_PITCH_ALIGNMENT = 4 };
static void bitmap_downsample(bitmap_data *, long) { assert(false); }
#define match_free(file, line, buffer) free(buffer)
static long const k_cube_map_faces_count = k_faces_per_cube_count;
static void *bitmap_mipmap_address(bitmap_data const *bitmap, short level)
{
	assert(level == 0);
	return bitmap->base_address;
}
""",
            section("bitmaps/bitmaps.cpp", "long bitmap_mipmap_get_pixel_data_size("),
            section(swizzle, "static unsigned long ax;", "static unsigned long az;"),
            section(swizzle, "static bool swizzle_dimensions_valid("),
            section(swizzle, "static void compute_swizzle_masks(\n"),
            *(section(swizzle, "void rasterizer_xbox_bitmap_swizzle" + dim + "_" + kind + "(")
              for dim in ("2d", "3d") for kind in ("byte", "word", "long")),
            section(swizzle, "bool rasterizer_xbox_bitmap_valid(\n"),
            section(swizzle, "bool rasterizer_xbox_bitmap_swizzle(\n"),
            section("bitmaps/bitmaps.h", "enum e_texture_size\n{", "\n};"),
            *(section("bitmaps/bitmaps.cpp", "long bitmap_" + name + "(")
              for name in ("mipmap_get_row_pitch", "size_get_mipmap_pixel_size", "size_get_total_pixel_size")),
            *(section(swizzle, kind + " rasterizer_xbox_bitmap_" + name + "(\n")
              for kind, name in (("short", "size_get_max_mipmap_count"), ("short", "get_max_mipmap_count"),
                                 ("long", "size_get_pixel_data_size"), ("long", "get_pixel_data_size"),
                                 ("bool", "rebuild_hardware_format"))),
            section("bitmaps/bitmaps.cpp", "bool bitmap_write_pixels_to_buffer("),
            r"""
int main()
{
	byte pixels[] = {1, 2, 3, 4, 5, 6, 7, 8};
	byte expected[] = {1, 2, 5, 6, 3, 4, 7, 8};
	bitmap_data bitmap = {};
	bitmap.signature = BITMAP_SIGNATURE;
	bitmap.flags = FLAG(_bitmap_has_power_of_two_dimensions_bit);
	bitmap.width = 3;
	bitmap.height = 2;
	bitmap.depth = 1;
	bitmap.format = _bitmap_format_a8;
	bitmap.base_address = pixels;
	assert(!rasterizer_xbox_bitmap_swizzle(&bitmap));
	assert(pixels[2] == 3);
	byte buffer[8] = {};
	long size = 1;
	auto write = [&] { return bitmap_write_pixels_to_buffer(&bitmap, 0, sizeof(buffer), buffer, &size); };
	assert(!write() && !size);
	bitmap.flags = FLAG(_bitmap_linear_bit);
	assert(write() && size == 8 && buffer[0] == 1 && !buffer[3] && buffer[4] == 4);
	bitmap.flags = FLAG(_bitmap_has_power_of_two_dimensions_bit);
	bitmap.width = 4;
	fail_line = 393;
	assert(!write() && !size && !TEST_BIT(bitmap.flags, _bitmap_swizzled_bit));
	fail_line = 0;
	assert(write() && size == 8 && !memcmp(buffer, expected, sizeof(expected)));
	assert(rasterizer_xbox_bitmap_swizzle(&bitmap));
	assert(!memcmp(pixels, expected, sizeof(expected)));

	word words[16] = {1, 2, 3, 4, 5, 6, 7, 8};
	word copy[16] = {};
	try { rasterizer_xbox_bitmap_swizzle3d_word(copy, words, 2, 2, 3); assert(false); }
	catch (std::runtime_error const &) { assert(!copy[0]); }
	rasterizer_xbox_bitmap_swizzle3d_word(copy, words, 2, 2, 2);
	assert(!memcmp(copy, words, sizeof(copy)));
	bitmap.width = 3;
	bitmap.flags = FLAG(_bitmap_linear_bit);
	assert(rasterizer_xbox_bitmap_valid(&bitmap) && !rasterizer_xbox_bitmap_swizzle(&bitmap));
}
""",
        )))
