"""Exercise TU glyph decoding and pixel cache completion on x86."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUGlyphs(unittest.TestCase):
    def test_glyphs(self):
        group = "text/font_group.cpp"
        header = "text/font_group.h"
        cache = "text/font_cache.cpp"
        source = "\n".join((
            r"""
#include <assert.h>
#include <string.h>
#define OPENH2_NATIVE
#define NONE (-1)
#define match_assert(file, line, expression) assert(expression)
#define match_unreachable(file, line) assert(false)
#define csmemset memset
typedef unsigned short word;
typedef unsigned char byte;
""",
            section(header, "enum\n{\n\tk_font_version", "\n};"),
            section(header, "struct s_font_character\n", "\n};"),
            section(group, "enum\n{\n\tk_font_pixel_color_mask", "_pack_single_extra_2_0\n};"),
            section(group, "static word decode_pixel(word pen_color, byte quantized_pixel)\n{"),
            section(group, "long font_unpack_character_pixels("),
            section(cache, "static void font_character_make_valid(s_font_character *font_character)\n{"),
            r"""
typedef long e_character_data_index;
template<typename T, long N> struct c_static_array
{
	T elements[N];
	long get_count() const { return N; }
	T *get_elements() { return elements; }
};
enum { _character_data_index_none = NONE, _font_cache_block_bit, _font_cache_load_bit, _async_priority_blocking_render, _yield_for_font_cache };
struct c_font_cache_flags
{
	bool block = false;
	void clear() { block = false; }
	void set(long bit, bool on) { if (bit == _font_cache_block_bit) block = on; }
	bool test(long bit) const { assert(bit == _font_cache_block_bit); return block; }
};
struct s_character_datum { s_font_character character; long pixels_index; };
static s_character_datum entry;
static s_character_datum *character_get(long) { return &entry; }
struct s_font_pixel_datum { bool ready; long bytes_read, character_data_index, async_task_id; };
static s_font_pixel_datum block = {true};
#define DATUM_GET(data, index, type) (&::block)
static void async_task_change_priority(long, long) { assert(false); }
static void async_yield_until_done_attributed(bool *, bool, long) { assert(false); }
static struct { long pixel_cache; } font_cache_globals;
static void lruv_block_delete(long, long) { entry.pixels_index = NONE; }
static byte packed[k_font_maximum_packed_byte_count];
static void *font_pixel_get_address(long index) { assert(index != NONE); return packed; }
""",
            section(cache, "static void *pixel_data_get(long pixels_index, bool block)\n{"),
            r"""
static void pixel_data_touch(long index) { assert(index != NONE); }
static bool pixel_data_create(long, bool) { assert(false); return false; }
""",
            section(cache, "static bool font_cache_load_internal_pixels(e_character_data_index character_data_index, c_font_cache_flags flags)\n{"),
            section(cache, "bool font_cache_get_pixels("),
            r"""
int main()
{
	c_static_array<word, 4096> buffer;
	auto &glyph = entry.character;
	auto read = [&]() { return font_cache_get_pixels(0, &buffer); };
	auto reject = [&]() {
		buffer.elements[0] = 0x1234;
		assert(!read() && buffer.elements[0] == 0x1234);
	};
	entry.pixels_index = NONE;
	glyph.character_width = 5;
	glyph.bitmap_height = 10;
	font_character_make_valid(&glyph);
	assert(glyph.character_width == 5 && glyph.packed_size == 0);
	assert(font_cache_load_internal_pixels(0, {}));
	reject();
	entry.pixels_index = 1;
	glyph.bitmap_width = 64;
	glyph.bitmap_height = 64;
	memset(packed, 1, sizeof(packed));
	block.bytes_read = glyph.packed_size = sizeof(packed);
	block.ready = false;
	assert(!font_cache_load_internal_pixels(0, {}) && entry.pixels_index == 1);
	block.ready = true;
	assert(read() && buffer.elements[4095] == k_font_pixel_color_mask);
	glyph.bitmap_height++;
	reject();
	glyph.bitmap_height--;
	packed[0] = 2;
	reject();
	packed[0] = 1;
	packed[4095] = 0;
	reject();
	block.bytes_read = glyph.packed_size = 3;
	packed[0] = 0;
	packed[1] = 0xAB;
	packed[2] = 0xCD;
	glyph.bitmap_width = glyph.bitmap_height = 1;
	block.bytes_read--;
	reject();
	assert(entry.pixels_index == NONE);
	entry.pixels_index = 1;
	block.bytes_read++;
	assert(read() && buffer.elements[0] == 0xABCD);
}
""",
        ))
        run_probe(source)
