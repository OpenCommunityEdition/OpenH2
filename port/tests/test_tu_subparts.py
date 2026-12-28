"""Exercise TU visibility collection allocation and whole-section fallback."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUSubparts(unittest.TestCase):
    def test_subparts(self):
        source = "\n".join((
            r"""
#include <assert.h>
#include <limits.h>
#include <string.h>
#define OPENH2_NATIVE
#define match_assert(file, line, condition) assert(condition)
#define error(...) ((void)0)
#define csmemset memset
""",
            section("cseries/cseries.h", "#define LONG_BITS ", "\n"),
            section("cseries/cseries.h", "#define LONG_BITS_BITS ", "\n"),
            section("cseries/cseries.h", "#define NUMBEROF(", "\n"),
            section("cseries/cseries.h", "#define BIT_VECTOR_SIZE_IN_LONGS(", "\n"),
            section("visibility/visibility_collection.h", "enum\n{\n\tk_subpart_bitvector_size_in_bits", "\n};"),
            r"""
struct c_visibility_collection
{
	struct
	{
		unsigned long visible_subpart_bitvector[BIT_VECTOR_SIZE_IN_LONGS(k_subpart_bitvector_size_in_bits)];
		unsigned short visible_subpart_bitvector_count;
	} m_items;
	unsigned long *get_subpart_bitvector_space(long subpart_count);
};
""",
            section("visibility/visibility_collection.cpp", "unsigned long *c_visibility_collection::get_subpart_bitvector_space("),
            r"""
int main()
{
	c_visibility_collection collection = {};
	auto get = [&](long count) { return collection.get_subpart_bitvector_space(count); };
	auto &items = collection.m_items;
	auto bits = items.visible_subpart_bitvector;
	long limit = k_subpart_bitvector_size_in_bits - LONG_BITS;

	assert(!get(0) && !get(-1));
	assert(get(1) == bits);
	assert(!get(limit + 1) && !get(LONG_MAX));
	assert(items.visible_subpart_bitvector_count == 1 && !bits[0]);
	assert(get(limit - LONG_BITS) == bits + 1);
	assert(items.visible_subpart_bitvector_count == limit / LONG_BITS);
	assert(get(limit) == bits);
	assert(bits[0] == ULONG_MAX && bits[limit / LONG_BITS - 1] == ULONG_MAX);
	assert(!bits[limit / LONG_BITS] && items.visible_subpart_bitvector_count == limit / LONG_BITS);
}
""",
        ))
        run_probe(source)