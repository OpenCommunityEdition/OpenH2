"""Exercise TU low detail cache loading with isolated I/O and physical pages."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUTextureCache(unittest.TestCase):
    def test_low_detail(self):
        texture = "cache/xbox_texture_cache.cpp"
        cache = "cache/cache_files.cpp"
        files = "cache/cache_files_windows.cpp"
        source = "\n".join((
            r"""
#include <assert.h>
#include <limits.h>
#include <stddef.h>
#define NONE (-1)
#define OPENH2_NATIVE
#define INVALID_ASYNC_TASK_ID NONE
#define match_assert(...) ((void)0)
#define BITMAP_GROUP_TAG 0
#define TAG_BLOCK_GET_ELEMENT(...) nullptr
#define _physical_memory_malloc(stage, name, size, flags, file, line) allocate(size)
enum { _async_category_cache_file_texture, _async_priority_blocking_render, _yield_for_texture_cache };
struct tag_iterator {};
static void tag_iterator_new(tag_iterator *, long) {}
static long tag_iterator_next(tag_iterator *) { return NONE; }
struct bitmap_data {};
struct bitmap_group { struct { long count; } bitmaps; };
static bitmap_group *bitmap_group_get(long) { assert(false); return nullptr; }
""",
            section("cseries/cseries.h", "#define UNSIGNED_SHORT_MAX ", "\n"),
            section("cseries/cseries.h", "enum\n{\n\tk_unsigned_short_max", "\n};"),
            section(texture, "enum\n{\n\tk_maximum_cached_textures", "\n};"),
            section(files, "enum\n{\n\tCACHE_FILE_PAGE_SIZE", "\n};"),
            section(files, "long cache_file_round_up_read_size(long size)\n{"),
            section("cache/physical_memory_map.h", "inline long physical_memory_round_up_allocation_size("),
            section("cache/cache_files.h", "enum e_shared_resource_database_type", "\n};"),
            "enum {",
            section(cache, "k_cache_file_shared_type_first_bit =", "0xC0000000"),
            "};",
            section(cache, "static unsigned long cache_file_offset_get_bits(unsigned long offset)\n{"),
            section(cache, "e_shared_resource_database_type cache_file_offset_get_shared_type("),
            r"""
struct s_cache_file_header
{
	long size, low_detail_texture_offset, low_detail_texture_byte_count;
	char unused[2048 - 3 * sizeof(long)];
};
static s_cache_file_header header = {3072, 2048, 513};
static auto *cache_files_get_header() { return &header; }
#include "cache/cache_file_reads.h"
static struct { bool low_detail_cache_available; void *low_detail_cache_base_address; } xbox_texture_cache_globals;
static long remaining = 8192;
static long physical_memory_get_remaining() { return remaining; }
static long allocations, releases, transfers, returned;
static bool fail;
static char storage[k_physical_memory_page_size];
static void *allocate(long size)
{
	assert(size == sizeof(storage));
	allocations++;
	return fail ? nullptr : storage;
}
static void physical_memory_free(void *p) { assert(p == storage); releases++; }
static long cache_file_read_ex(long, long offset, long size, void *buffer, long volatile *bytes,
	bool volatile *done, long, long)
{
	assert(offset == 2048 && size == 1024 && buffer == storage && !*done);
	transfers++;
	if (returned == NONE)
		return INVALID_ASYNC_TASK_ID;
	*bytes = returned;
	return 0;
}
static void async_yield_until_done_attributed(bool volatile *done, bool, long)
{
	assert(!xbox_texture_cache_globals.low_detail_cache_available);
	*done = true;
}
""",
            section(texture, "static void texture_cache_purge_low_detail_textures(void)\n{"),
            section(texture, "static void texture_cache_load_low_detail_textures(void)\n{"),
            r"""
int main()
{
	auto &cache = xbox_texture_cache_globals;
	auto unavailable = [&]
	{
		texture_cache_load_low_detail_textures();
		assert(!cache.low_detail_cache_available && !cache.low_detail_cache_base_address);
	};
	header.low_detail_texture_byte_count = -1;
	unavailable();
	header.low_detail_texture_byte_count = LONG_MAX;
	unavailable();
	header.low_detail_texture_byte_count = 513;
	header.size--;
	unavailable();
	header.size++;
	remaining--;
	unavailable();
	remaining++;
	assert(!allocations && !transfers);
	fail = true;
	unavailable();
	fail = false;
	returned = NONE;
	unavailable();
	returned = 513;
	unavailable();
	assert(releases == 2 && transfers == 2);
	returned = 1024;
	texture_cache_load_low_detail_textures();
	assert(cache.low_detail_cache_available && cache.low_detail_cache_base_address == storage);
	texture_cache_purge_low_detail_textures();
	assert(!cache.low_detail_cache_available && !cache.low_detail_cache_base_address && releases == 3);
}
""",
        ))
        run_probe(source, includes=[Path(__file__).resolve().parents[1] / "include"])
