"""Check geometry transfer bounds with TU cache page sizes and shared offsets."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUGeometryReads(unittest.TestCase):
    def test_reads(self):
        geometry = "cache/xbox_geometry_cache.cpp"
        cache = "cache/cache_files.cpp"
        files = "cache/cache_files_windows.cpp"
        run_probe("\n".join((
            r"""
#include <assert.h>
#include <limits.h>
#define OPENH2_NATIVE
#define NONE (-1)
#define MEG (1024 * 1024)
#define FLAG(bit) (1 << (bit))
#define match_assert(...) ((void)0)
""",
            section("cseries/cseries.h", "inline unsigned long align_up(unsigned long value, long alignment_bits)\n{"),
            section(geometry, "enum\n{\n\tk_maximum_geometry_blocks", "\n};"),
            section(files, "enum\n{\n\tCACHE_FILE_PAGE_SIZE", "\n};"),
            section(files, "long cache_file_round_up_read_size(long size)\n{"),
            section("cache/cache_files.h", "enum e_shared_resource_database_type", "\n};"),
            "enum {",
            section(cache, "k_cache_file_shared_type_first_bit =", "0xC0000000"),
            "};",
            section(cache, "static unsigned long cache_file_offset_set_bits(unsigned long offset, unsigned long bits)\n{"),
            section(cache, "long cache_file_offset_set_shared_type("),
            section(cache, "long cache_file_offset_make_not_shared("),
            r"""
enum { _geometry_block_cached_bit };
struct geometry_block_info
{
	long geometry_block_offset, geometry_block_size;
	struct { bool cached; bool test(long bit) const { return bit == _geometry_block_cached_bit && cached; } } flags;
};
static struct { bool cache, cache_base_address; long cache_size; } xbox_geometry_cache_globals;
""",
            section(geometry, "static bool geometry_cache_can_load_block(geometry_block_info *block_info)\n{"),
            r"""
int main()
{
	assert(align_up(0, k_geometry_cache_page_size_bits) == 0);
	assert(align_up(k_geometry_cache_page_size, k_geometry_cache_page_size_bits) == k_geometry_cache_page_size);
	assert(align_up(k_geometry_cache_page_size + 1, k_geometry_cache_page_size_bits) == 2 * k_geometry_cache_page_size);
	geometry_block_info info = {};
	auto fits = [&](long size)
	{
		info.geometry_block_size = size;
		return geometry_cache_can_load_block(&info);
	};
	assert(!geometry_cache_can_load_block(nullptr));
	info.flags.cached = true;
	assert(!fits(1));
	long capacities[] = {k_geometry_cache_small_size, k_geometry_cache_large_size};
	for (long capacity : capacities)
	{
		xbox_geometry_cache_globals = {true, true, capacity};
		long limit = capacity - 2 * k_geometry_cache_page_size;
		info.geometry_block_offset = 0;
		info.flags.cached = false;
		assert(!fits(1));
		info.flags.cached = true;
		assert(fits(1));
		info.geometry_block_offset = NONE;
		assert(!fits(1));
		info.geometry_block_offset = 1;
		assert(!fits(1));
		info.geometry_block_offset = cache_file_offset_set_shared_type(CACHE_FILE_PAGE_SIZE, _shared_resource_database_type_single_player);
		assert(info.geometry_block_offset < 0);
		assert(!fits(-1) && !fits(0) && !fits(LONG_MAX) && !fits(limit + 1));
		assert(fits(1) && fits(limit - 1) && fits(limit));
	}
}
""",
        )))
