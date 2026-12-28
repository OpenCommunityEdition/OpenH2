"""Check TU bitmap allocation with a bounded recording allocator."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


def bitmap_source():
    source = "bitmaps/bitmaps.cpp"
    header = "bitmaps/bitmaps.h"
    return "\n".join((
        r"""
#include <assert.h>
#include <limits.h>
#include <stdexcept>
#include <string.h>
#define OPENH2_NATIVE
#define NONE (-1)
#define FALSE false
#define match_assert(...) ((void)0)
#define error(...) ((void)0)
#define MAX(a,b) ((a) > (b) ? (a) : (b))
#define FLAG(bit) (1UL << (bit))
#define TEST_BIT(value, bit) (((value) & FLAG(bit)) != 0)
#define SET_BIT(value, bit, enabled) ((value) |= FLAG(bit))
#define VALID_BITS(value, count) (((value) >> (count)) == 0)
#define csmemset memset
typedef unsigned short word;
""",
        section("cseries/cseries.h", "#define CHAR_BITS ", "\n"),
        section("math/integer_math.cpp", "short floor_log2(unsigned long k)\n{"),
        section("math/real_math.h", "static long const k_faces_per_cube_count", ";"),
        section(header, "enum\n{\n\tBITMAP_SIGNATURE", "k_bitmap_flag_count\n};"),
        section(source, "#define BITMAP_BLOCK_PADDING(", "\n\n"),
        r"""
struct bitmap_data
{
	unsigned long signature;
	short width, height;
	char depth;
	short type, format;
	word flags;
	short mipmap_count;
	void *base_address, *hardware_format;
};
""",
        *(section(source, "static bool bitmap_format_type_valid_" + name + "(short format, short type, short " + name + ")\n{")
          for name in ("width", "height", "depth")),
        section(source, "short bitmap_format_get_bits_per_pixel("),
        section(source, "bool bitmap_format_is_compressed("),
        section(source, "bool bitmap_verify("),
        *(section(source, "short bitmap_mipmap_get_" + name + "(") for name in ("width", "height", "depth")),
        section(source, "long bitmap_mipmap_get_pixel_count("),
        section(source, "long bitmap_get_pixel_count("),
        section(source, "long bitmap_get_pixel_data_size("),
    ))


class TUBitmaps(unittest.TestCase):
    def test_pixels(self):
        source = "bitmaps/bitmaps.cpp"
        run_probe("\n".join((
            bitmap_source(),
            r"""
static bitmap_data descriptor;
static long allocated, releases;
static bool fail;
static void *allocate(long size)
{
	allocated = size;
	return fail ? nullptr : &allocated;
}
#define match_malloc(file, line, size) ((line) == 216 || (line) == 283 || (line) == 342 ? (void *)&descriptor : allocate(size))
#define match_free(file, line, p) (assert((p) == &descriptor), ++releases)
""",
            section(source, "static void bitmap_new_pixels("),
            section(source, "bitmap_data *bitmap_2d_new("),
            section(source, "bitmap_data *bitmap_3d_new("),
            section(source, "bitmap_data *bitmap_cube_map_new("),
            r"""
template<typename F> void rejected(F call)
{
	try { call(); assert(false); } catch (std::runtime_error const &) {}
}

int main()
{
	auto rgba = _bitmap_format_a8r8g8b8;
	rejected([&] { bitmap_2d_new(30000, 30000, 0, rgba, 0); });
	rejected([&] { bitmap_3d_new(16384, 16384, 64, 0, rgba, 0); });
	rejected([&] { bitmap_cube_map_new(16384, 0, rgba, 0); });
	rejected([&] { bitmap_2d_new(4096, 3500, 1, _bitmap_format_argbfp32, 0); });
	rejected([&] { bitmap_2d_new(4, 4, 3, rgba, 0); });
	rejected([&] { bitmap_3d_new(4, 4, CHAR_MAX + 1, 0, rgba, 0); });
	rejected([&] { bitmap_2d_new(4, 4, 0, rgba, FLAG(_bitmap_compressed_bit)); });
	assert(bitmap_2d_new(4, 4, 0, rgba, FLAG(_bitmap_preallocated_bit)) && !descriptor.base_address);
	assert(!allocated && releases == 6);
	fail = true;
	rejected([&] { bitmap_2d_new(4, 4, 0, rgba, 0); });
	assert(releases == 7);
	fail = false;
	assert(bitmap_2d_new(4, 4, 2, _bitmap_format_dxt1, 0) && allocated == 24);
	assert(bitmap_3d_new(4, 2, 2, 1, rgba, 0) && allocated == 72);
	assert(bitmap_cube_map_new(4, 1, rgba, 0) && allocated == 480);
}
""",
        )))
