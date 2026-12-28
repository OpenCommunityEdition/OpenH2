"""Exercise TU visibility conversion with isolated section and query data."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUVisibilityKeys(unittest.TestCase):
    def test_keys(self):
        render = "render/render_section_visibility.cpp"
        geometry = "geometry/geometry_definitions_new.cpp"
        run_probe("\n".join((
            r"""
#include <assert.h>
#include <stdexcept>
#define OPENH2_NATIVE
#define match_assert(...) ((void)0)
#define TEST_BIT(value, bit) false
#define SET_BIT(value, bit, enabled) ((value) = (enabled))
#define BIT_VECTOR_SET_FLAG(bits, bit, value) ((bits)[(bit) >> 5] |= 1UL << ((bit) & 31))
typedef unsigned short word;
typedef unsigned long hkShapeKey;
template<typename T> struct hkArray
{
	long count;
	T keys[4];
	long getSize() { return count; }
	T operator[](long i) { assert(i >= 0 && i < count); return keys[i]; }
};
""",
            section("cseries/cseries.h", "#define SHORT_MAX ", "\n"),
            section("tag_files/tag_groups.h", "struct tag_block\n", "\n};"),
            section("tag_files/tag_groups.h", "#ifdef DEBUG\n#define TAG_BLOCK_GET_ELEMENT", "\n#endif"),
            r"""
struct geometry_part { short first_subpart_index, subpart_count; };
struct geometry_section { tag_block parts, subparts, mopp_reorder_table; };
struct geometry_section_info { word total_subpart_count; };
struct s_render_visible_section { bool flags; unsigned long *subpart_visible_bitvector; };
static unsigned long bits;
static s_render_visible_section visible = {false, &bits};
static geometry_section data;
static geometry_section_info info = {4};
static auto *render_visible_geometry_get_section(short) { return &visible; }
static auto *render_visible_geometry_get_geometry_section(short, bool, bool) { return &data; }
static auto *render_visible_geometry_get_geometry_section_info(short, bool) { return &info; }
""",
            section(geometry, "word *geometry_section_get_mopp_subpart_order_element("),
            section(geometry, "word *geometry_section_get_mopp_subpart_reorder_element("),
            section(geometry, "word *geometry_section_get_mopp_part_order_element("),
            section(geometry, "word *geometry_section_get_mopp_part_reorder_element("),
            section(render, "static void check_visibility_keys("),
            *(section(render, "static void convert_" + name + "_keys_to_subparts(long array_index, bool optimized, "
                      "hkArray<hkShapeKey> &hits, hkArray<hkShapeKey> &partial_hits)\n{")
              for name in ("part", "subpart")),
            r"""
int main()
{
	geometry_part parts[] = {{0, 1}, {1, 3}};
	word table[] = {1, 0, 2, 3, 1, 0, 2, 3, 1, 0, 1, 0};
	data = {{2, parts}, {4, nullptr}, {12, table}};
	hkArray<hkShapeKey> hits = {2, {1, 0}}, partial = {0};
	auto reject = [&](auto convert, bool optimized = true)
	{
		try { convert(0, optimized, hits, partial); assert(false); }
		catch (std::runtime_error const &) { assert(!bits && !visible.flags); }
	};
	auto part = convert_part_keys_to_subparts;
	auto subpart = convert_subpart_keys_to_subparts;
	partial.count = -1;
	reject(part);
	partial.count = 0;
	hits.count--;
	reject(part);
	hits.count++;
	info.total_subpart_count--;
	reject(subpart);
	info.total_subpart_count++;
	data.mopp_reorder_table.count--;
	reject(part);
	data.mopp_reorder_table.count++;
	table[5] = 3;
	reject(subpart);
	table[5] = 0;
	table[1] = 4;
	reject(subpart);
	table[1] = 0;
	table[4] = 4;
	reject(subpart);
	table[4] = 1;
	parts[1].subpart_count++;
	reject(part);
	parts[1].subpart_count--;
	partial = {1, {4}};
	reject(subpart);
	partial = {1, {3}};
	subpart(0, true, hits, partial);
	assert(bits == 11 && visible.flags);
	bits = visible.flags = 0;
	partial.count = 0;
	hits.keys[0] = 65537;
	reject(part, false);
	hits.keys[0] = 1;
	part(0, true, hits, partial);
	assert(bits == 15 && visible.flags);
}
""",
        )))
