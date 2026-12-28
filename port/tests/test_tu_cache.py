"""Compile the TU Debug cache and string ID callers on desktop x86 without an SDK."""

import struct
import sys
import tempfile
import unittest
from pathlib import Path

PORT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(PORT / "tools"))
from check_x86 import run_probe, tu_section as section
from retail_inventory import SECTOR


# TU slot order is multiplayer shared, campaign shared, menu, multiplayer, then two campaign maps.
# These six dependency patterns are also used by the generated disc.
BAD_CHECKSUM_SLOTS = ("011001", "101110", "110111", "111011", "111101", "111110")


def cached_header(path, header):
    # The copy caller fills the path before publishing a header to the utility drive.
    name = ("d:\\" + path.replace("/", "\\")).encode("ascii")
    return header[:32] + name.ljust(256, b"\0") + header[288:]


def header_source():
    header = "cache/cache_files.h"
    cache = "cache/cache_files.cpp"
    windows = "cache/cache_files_windows.cpp"
    strings = "tag_files/tag_groups.cpp"
    return "\n".join((
        r"""
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#define NONE (-1)
#define NUMBEROF(a) (sizeof(a)/sizeof((a)[0]))
#define match_halt(file, line) assert(false)
#define match_assert(file, line, test) assert(test)
#define match_vassert(file, line, test, message) assert(test)
typedef unsigned char byte;

/* Only storage and accessors used by the header checks. */
template<long N> struct c_static_string
{
	char data[N];
	char const *get_string() const { return data; }
	operator char const *() const { return data; }
};
template<class T, long N> struct c_static_array { T data[N]; };
enum { _error_log };
static long errors;
static void error(int, char const *, ...) { ++errors; }
""",
        section("shell/shell.h", "#define BUILD_NUMBER", '\n#define BUILD_CONFIGURATION "debug"'),
        section("shell/shell.cpp", "struct s_compatible_build\n", "\n};"),
        section("shell/shell.cpp", "static s_compatible_build const k_compatible_builds", "\n};"),
        section("shell/shell.cpp", "bool shell_build_string_is_compatible("),
        section("scenario/scenario.h", "enum e_scenario_type\n", "\n};"),
        section("cseries/cseries.h", "enum e_language\n", "\n};"),
        section("tag_files/files.h", "struct s_file_last_modification_date\n", "\n};"),
        "void get_current_file_time(s_file_last_modification_date *date) { *date = {}; }",
        section(header, "enum\n{\n\tk_cache_file_header_signature", "\n};"),
        section(header, "enum e_shared_resource_database_type\n", "\n};"),
        section(header, "struct s_cache_file_header\n", "\n};"),
        section(cache, "enum\n{\n\tk_cache_file_structure_bsp_header_signature", "static bool const k_tracked_build = true;"),
        section(windows, "enum\n{\n\tCACHE_FILE_PAGE_SIZE", "\n};"),
        section(windows, "enum\n{\n\tk_cache_file_single_player_maximum_size", "\n};"),
        section(windows, "long cache_file_get_maximum_size("),
        section(windows, "long cache_file_round_up_read_size("),
        '#ifdef OPENH2_NATIVE\n#include "cache/cache_file_reads.h"\n#endif',
        section(cache, "bool cache_file_header_verify("),
        section(cache, "bool cache_file_header_verify_and_version("),
        section(strings, "enum\n{\n\tSTRING_ID_INDEX_BITS", "\n};"),
        section(strings, "static char g_string_id_storage[", "static long g_string_id_buffers_offset;"),
        r"""
static_assert(sizeof(void *) == 4 && sizeof(s_cache_file_header) == 2048);
static_assert(offsetof(s_cache_file_header, size) == 0x8);
static_assert(offsetof(s_cache_file_header, tags_offset) == 0x10);
static_assert(offsetof(s_cache_file_header, path) == 0x20);
static_assert(offsetof(s_cache_file_header, build_number) == 0x120);
static_assert(offsetof(s_cache_file_header, scenario_type) == 0x140);
static_assert(offsetof(s_cache_file_header, checksum) == 0x144);
static_assert(offsetof(s_cache_file_header, string_id_count) == 0x164);
static_assert(offsetof(s_cache_file_header, shared_map_usage) == 0x174);
static_assert(offsetof(s_cache_file_header, name) == 0x198);
static_assert(offsetof(s_cache_file_header, tag_path) == 0x1BC);
static_assert(offsetof(s_cache_file_header, debug_tag_name_count) == 0x2C0);

""",
    ))


def probe_source():
    return "\n".join((
        header_source(),
        r"""
static long reads;
static long failed_read;
static bool exact_fit;

static bool cache_file_blocking_read(long tag_index, long offset, long size, void *buffer)
{
	++reads;
	assert(tag_index == NONE);
	if (exact_fit)
	{
		if (reads == 1)
			assert(offset == 2048 && size == sizeof(g_string_id_index_buffer) && buffer == g_string_id_index_buffer);
		else
			assert(reads == 2 && offset == 2048 + sizeof(g_string_id_index_buffer) &&
				size == sizeof(g_string_id_storage) && buffer == g_string_id_storage);
	}
	else if (reads == 1)
		assert(offset == 2048 && size == 512 && buffer == g_string_id_index_buffer);
	else
		assert(reads == 2 && offset == 2560 && size == 1024 && buffer == g_string_id_storage);
	return reads != failed_read;
}
""",
        section("tag_files/tag_groups.cpp", "bool string_id_load_strings("),
        r"""
int main(int argc, char **argv)
{
	if (argc != 2)
		return 1;
#ifdef _WIN32
	FILE *file;
	if (fopen_s(&file, argv[1], "rb"))
		return 1;
#else
	FILE *file = fopen(argv[1], "rb");
#endif
	if (!file)
		return 1;

	s_cache_file_header header;
	while (fread(&header, sizeof(header), 1, file) == 1)
	{
		errors = 0;
		bool valid = cache_file_header_verify_and_version(&header, "test", false);
		assert(errors == !valid);
		printf("%d\n", valid);
	}
	if (ferror(file) || fclose(file))
		return 1;

	header = {};
	header.size = 3584;
	header.string_id_buffers_offset = 2048;
	header.string_id_count = 128;
	header.string_id_data_count = 513;
	header.string_id_index_offset = 2048;
	header.string_id_data_offset = 2560;
	for (failed_read = 0; failed_read <= 2; ++failed_read)
	{
		reads = 0;
		bool loaded = string_id_load_strings(&header);
#ifdef OPENH2_NATIVE
		assert(loaded == (failed_read == 0));
		assert(g_string_id_count == (loaded ? header.string_id_count : 0));
		assert(g_string_id_buffers_offset == (loaded ? header.string_id_buffers_offset : 0));
#else
		/* TU returns the index read result even when string data fails. */
		assert(loaded == (failed_read != 1));
#endif
		assert(reads == (failed_read == 1 ? 1 : 2));
	}
#ifdef OPENH2_NATIVE
	failed_read = 0;
	reads = 0;
	s_cache_file_header invalid = header;
	invalid.size--;
	assert(!string_id_load_strings(&invalid));
	invalid = header;
	invalid.string_id_count = k_maximum_string_ids + 1;
	assert(!string_id_load_strings(&invalid));
	invalid = header;
	invalid.string_id_data_count = -1;
	assert(!string_id_load_strings(&invalid));
	invalid = header;
	invalid.string_id_index_offset++;
	assert(!string_id_load_strings(&invalid));
	assert(reads == 0);

	g_string_id_index_buffer[0] = header.string_id_data_count;
	assert(!string_id_load_strings(&header) && !g_string_id_count);
	reads = 0;
	g_string_id_index_buffer[0]--;
	g_string_id_storage[header.string_id_data_count - 1] = 'x';
	assert(!string_id_load_strings(&header) && !g_string_id_count);
	reads = 0;
	g_string_id_storage[header.string_id_data_count - 1] = 0;
	assert(string_id_load_strings(&header) && g_string_id_count == header.string_id_count);

	exact_fit = true;
	reads = 0;
	header.string_id_count = k_maximum_string_ids;
	header.string_id_data_count = k_maximum_string_id_storage;
	header.string_id_data_offset = 2048 + sizeof(g_string_id_index_buffer);
	header.size = header.string_id_data_offset + sizeof(g_string_id_storage);
	assert(string_id_load_strings(&header) && reads == 2 && g_string_id_count == k_maximum_string_ids);
#endif
	return 0;
}
""",
    ))


def check_headers(headers, native=False):
    headers = tuple(headers)
    with tempfile.TemporaryDirectory() as folder:
        path = Path(folder) / "headers.bin"
        if any(len(header) != SECTOR for header in headers):
            raise ValueError("Expected complete cache headers")
        path.write_bytes(b"".join(headers))
        source = ("#define OPENH2_NATIVE\n" if native else "") + probe_source()
        return run_probe(source, str(path), includes=(PORT / "include",)).splitlines()


def tag_sections_source():
    cache = "cache/cache_files.cpp"
    header = "cache/cache_files.h"
    return "\n".join((
        "#define OPENH2_NATIVE",
        header_source(),
        section("cseries/cseries.h", "#define UNSIGNED_SHORT_MAX ", "\n"),
        section("cseries/cseries.h", "enum\n{\n\tk_unsigned_short_max", "\n};"),
        section("memory/data.h", "#define DATUM_INDEX_TO_ABSOLUTE_INDEX(", "\n"),
        section("tag_files/tag_group_tags.h", "#define SCENARIO_GROUP_TAG ", "\n"),
        section("tag_files/tag_group_tags.h", "#define GAME_GLOBALS_DEFINITION_TAG ", "\n"),
        section(header, "struct s_cache_file_tag_group\n", "\n};"),
        section(header, "struct cache_file_tag_instance\n", "\n};"),
        section(header, "struct cache_file_tags_header\n", "\n};"),
        "struct s_cache_file_structure_bsp_header;",
        section(cache, "static struct\n{\n\tbool tags_loaded;", "} g_cache_file_globals;"),
        section(cache, "static bool cache_file_tag_sections_valid("),
        # Only the size and alignment of each TU root are needed here.
        "struct alignas(4) scenario { byte data[992]; };",
        "struct alignas(4) s_game_globals { byte data[644]; };",
        section(cache, "static bool cache_file_tags_header_valid("),
    ))


def header_cases():
    header = bytearray(SECTOR)
    struct.pack_into("<4sii", header, 0, b"daeh", 8, SECTOR)
    header[0x120:0x12E] = b"02.09.27.09809"
    header[-4:] = b"toof"
    yield bytes(header), True
    for offset, field, valid in (
        (0, b"!", False), (SECTOR - 4, b"!", False), (4, b"\7", False),
        (8, struct.pack("<i", -1), False), (8, bytes(4), True),
        (0x120, b"1", False), (0x140, b"\xff\xff", False), (0x140, b"\5", False),
        (0x198, b"x" * 31, True), (0x198, b"x" * 32, False),
    ):
        changed = header.copy()
        changed[offset:offset + len(field)] = field
        yield bytes(changed), valid
    for kind, maximum in enumerate((0x11800000, 0x5000000, 0x5000000, 0xB400000, 0x20800000)):
        struct.pack_into("<h", header, 0x140, kind)
        for size in (maximum, maximum + 1):
            struct.pack_into("<i", header, 8, size)
            yield bytes(header), size == maximum


class TUCache(unittest.TestCase):
    def test_native_tag_lookup(self):
        cache = "cache/cache_files.cpp"
        source = "\n".join((
            "#include <stdexcept>",
            tag_sections_source(),
            section("cache/cache_files.h", "#if !defined(DEBUG) && !defined(OPENH2_NATIVE)", "\n#endif"),
            section("cache/cache_files.h", "#if defined(DEBUG) || defined(OPENH2_NATIVE)", "\n#endif"),
            section("memory/data.h", "#define DATUM_INDEX_TO_IDENTIFIER(", "\n"),
            r"""
static cache_file_tag_instance *global_tag_instances;
static s_cache_file_tag_group group = {SCENARIO_GROUP_TAG, {GAME_GLOBALS_DEFINITION_TAG, (unsigned long)NONE}};
static s_cache_file_tag_group const *cache_files_find_tag_group(unsigned long tag)
{
	return group.group_tag == tag ? &group : nullptr;
}
""",
            section(cache, "static cache_file_tag_instance *cache_file_tag_instance_try_and_get_unsafe(long tag_index)\n{"),
            section(cache, "static cache_file_tag_instance *cache_file_tag_instance_get(long tag_index)\n{"),
            section(cache, "void *tag_try_and_get_unsafe("),
            section(cache, "void *tag_get("),
            r"""
int main()
{
	long definition = 42;
	long index = 0x10000;
	cache_file_tag_instance instance = {SCENARIO_GROUP_TAG, index, &definition, sizeof(definition)};
	cache_file_tags_header tags = {};
	tags.tag_count = 1;
	tags.tag_instances = &instance;
	assert(!tag_try_and_get_unsafe(SCENARIO_GROUP_TAG, index));
	g_cache_file_globals.tags_header = &tags;
	global_tag_instances = tags.tag_instances;
	g_cache_file_globals.tags_loaded = true;
	assert(tag_get(SCENARIO_GROUP_TAG, index) == &definition);
	assert(tag_get(GAME_GLOBALS_DEFINITION_TAG, index) == &definition);
	assert(!tag_try_and_get_unsafe(SCENARIO_GROUP_TAG, index + 1));
	assert(!tag_try_and_get_unsafe(SCENARIO_GROUP_TAG, 0x20000));
	assert(!tag_try_and_get_unsafe(0, index));
	instance.tag_index = 0;
	assert(!tag_try_and_get_unsafe(SCENARIO_GROUP_TAG, 0));
	instance.tag_index = index;
	tags.tag_instances = nullptr;
	assert(!tag_try_and_get_unsafe(SCENARIO_GROUP_TAG, index));
	tags.tag_instances = &instance;
	instance.group_tag = 0;
	assert(!tag_try_and_get_unsafe(SCENARIO_GROUP_TAG, index));
	instance.group_tag = SCENARIO_GROUP_TAG;
	instance.base_address = nullptr;
	assert(cache_file_tag_instance_get(index) == &instance);
	try
	{
		tag_get(SCENARIO_GROUP_TAG, index);
		assert(false);
	}
	catch (std::runtime_error const &) {}
	instance.base_address = &definition;
	g_cache_file_globals.tags_loaded = false;
	try
	{
		cache_file_tag_instance_get(index);
		assert(false);
	}
	catch (std::runtime_error const &) {}
	g_cache_file_globals.tags_loaded = true;
	assert(tag_get(SCENARIO_GROUP_TAG, index) == &definition);
}
""",
        ))
        run_probe(source, includes=[PORT / "include"])

    def test_native_tag_sections(self):
        source = tag_sections_source() + r"""
int main()
{
	s_cache_file_header header = {};
	header.size = 5632;
	header.tags_offset = 2048;
	header.tags_header_size = 512;
	header.tag_data_size = 2048;
	header.total_tags_size = 4096;
	header.debug_tag_name_count = 2;
	header.debug_tag_name_data_size = 4;
	header.debug_tag_name_data_offset = 4608;
	header.debug_tag_name_index_offset = 5120;
	alignas(16) byte allocation[4096] = {};
	assert(cache_file_tag_sections_valid(&header, sizeof(allocation)));
	assert(!cache_file_tag_sections_valid(&header, sizeof(allocation) - 1));
	header.size--;
	assert(!cache_file_tag_sections_valid(&header, sizeof(allocation)));
	header.size++;
	header.tag_data_size++;
	assert(!cache_file_tag_sections_valid(&header, sizeof(allocation)));
	header.tag_data_size--;

	cache_file_tags_header *tags = (cache_file_tags_header *)allocation;
	tags->tag_groups = (s_cache_file_tag_group *)(tags + 1);
	tags->tag_group_count = 2;
	tags->tag_instances = (cache_file_tag_instance *)(tags->tag_groups + 2);
	tags->tag_count = header.debug_tag_name_count;
	tags->scenario_tag_index = 0x10000;
	tags->game_globals_tag_index = 0x20001;
	tags->tag_instances[0] = {SCENARIO_GROUP_TAG, tags->scenario_tag_index, allocation + 2048, sizeof(scenario)};
	tags->tag_instances[1] = {GAME_GLOBALS_DEFINITION_TAG, tags->game_globals_tag_index, allocation + sizeof(allocation) - sizeof(s_game_globals), sizeof(s_game_globals)};
	for (long index = 0; index < tags->tag_count; index++)
	{
		cache_file_tag_instance &instance = tags->tag_instances[index];
		instance.size--;
		assert(!cache_file_tags_header_valid(&header, tags));
		instance.size++;
		void *base = instance.base_address;
		instance.base_address = allocation + 2049;
		assert(!cache_file_tags_header_valid(&header, tags));
		instance.base_address = base;
	}
	assert(cache_file_tags_header_valid(&header, tags));
	tags->tag_instances[1].size++;
	assert(!cache_file_tags_header_valid(&header, tags));
	tags->tag_instances[1].size--;
	assert(cache_file_tags_header_valid(&header, tags));
}
"""
        run_probe(source, includes=(PORT / "include",))

    def test_tu_debug_header_and_string_reads(self):
        headers, expected = zip(*header_cases())
        for native in (False, True):
            with self.subTest(native=native):
                self.assertEqual(check_headers(headers, native), [str(int(valid)) for valid in expected])
