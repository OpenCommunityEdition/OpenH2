"""Check TU language pack loading with isolated cache reads and level memory."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TULanguagePack(unittest.TestCase):
    def test_load_data(self):
        group = "text/text_group.cpp"
        source = "\n".join((
            r"""
#include <assert.h>
#include <stdexcept>
#include <string.h>
#define OPENH2_NATIVE
#define NONE (-1)
#define THIS_FILE __FILE__
typedef unsigned char byte;
typedef long string_id;
enum { _memory_stage_level_initialize, CACHE_FILE_PAGE_SIZE = 512 };
template<long> class c_static_wchar_string;
""",
            section("text/unicode.h", "struct utf8\n", "\n};"),
            section("text/text_group.h", "struct s_string_reference\n", "bool m_data_loaded;\n};")
            .replace("private:", "public:"),
            section("cseries/cseries.h", "enum\n{\n\tk_unsigned_short_max", "\n};").replace("UNSIGNED_SHORT_MAX", "65535"),
            section("cache/physical_memory_map.h", "inline long physical_memory_round_up_allocation_size("),
            section("cache/cache_files_windows.cpp", "long cache_file_round_up_read_size(long size)\n{"),
            r"""
struct s_cache_file_header { byte pad[8]; long size; byte unused[2036]; };
static s_cache_file_header header = {{}, 3072};
#include "cache/cache_file_reads.h"
static auto *cache_files_get_header() { return &header; }
static byte file[3072];
static long remaining = 8192, allocations, fail_allocation = NONE, fail_offset = NONE;
static long physical_memory_get_remaining() { return remaining; }
static void cache_files_enable_write_range(void *, long) {}
static void *_physical_memory_malloc(long, const char *, long size, long, const char *, long)
{
	long amount = physical_memory_round_up_allocation_size(size);
	assert(amount > 0 && amount <= remaining);
	if (allocations == fail_allocation)
		return NULL;
	allocations++;
	return new byte[amount];
}
static void physical_memory_free(void *p) { assert(p && allocations); allocations--; delete[] (byte *)p; }
static bool cache_file_blocking_read(long, long offset, long size, void *out)
{
	assert(offset >= 0 && offset + size <= header.size);
	if (fail_offset == offset)
		return false;
	memcpy(out, file + offset, size);
	return true;
}
""",
            section(group, "c_language_pack::c_language_pack()"),
            section(group, "bool c_language_pack::unload_data("),
            section(group, "static bool language_pack_transfer_valid("),
            section(group, "bool c_language_pack::load_data("),
            r"""
int main()
{
	c_language_pack pack;
	assert(pack.load_data() && !pack.m_data_loaded && !allocations);
	auto reject = [&] {
		try { pack.load_data(); assert(false); }
		catch (std::runtime_error const &) {}
		assert(!pack.m_data_loaded && !pack.m_string_references && !pack.m_string_data && !allocations);
	};
	pack.m_num_of_strings = 0x7FFFFFFF;
	pack.m_string_reference_cache_offset = 2048;
	pack.m_string_data_cache_offset = 2560;
	pack.m_string_data_size = 2;
	reject();
	pack.m_num_of_strings = 1;
	remaining--;
	reject();
	remaining++;
	header.size--;
	reject();
	header.size++;
	fail_allocation = 0;
	reject();
	fail_allocation = 1;
	reject();
	fail_allocation = NONE;
	fail_offset = 2048;
	reject();
	fail_offset = 2560;
	reject();
	fail_offset = NONE;
	s_string_reference reference = {1, 2};
	memcpy(file + 2048, &reference, sizeof(reference));
	reject();
	reference.offset = 0;
	memcpy(file + 2048, &reference, sizeof(reference));
	file[2561] = 1;
	reject();
	file[2560] = 'A';
	file[2561] = 0;
	assert(pack.load_data() && pack.m_data_loaded && allocations == 2);
	assert(pack.m_string_data[0].character == 'A' && pack.m_string_references[0].id == 1);
	assert(pack.unload_data() && !pack.m_data_loaded && !allocations);
}
""",
        ))
        run_probe(source, includes=[Path(__file__).resolve().parents[1] / "include"])
