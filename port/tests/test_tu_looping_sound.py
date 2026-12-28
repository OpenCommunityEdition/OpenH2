"""Check the TU looping sound inputs with isolated map storage."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TULoopingSound(unittest.TestCase):
    def test_loop_state(self):
        loop = "sound/looping_sound_manager.cpp"
        types = "sound/sound_definitions.h"
        source = "\n".join((
            r"""
#include <assert.h>
#include <stdexcept>
#define NONE (-1)
typedef unsigned char byte;
typedef long string_id;
typedef float real, real_decibel;
""",
            section("tag_files/tag_groups.h", "struct tag_block\n", "\n};"),
            section("tag_files/tag_groups.h", "struct tag_reference\n", "\n};"),
            section(types, "enum\n{\n\tMAXIMUM_PITCH_RANGES_PER_SOUND", "\n};"),
            section(types, "struct looping_sound_track\n", "tag_block details;\n};"),
            section(loop, "enum\n{\n\tk_maximum_looping_sounds", "\n};"),
            r"""
static struct
{
	looping_sound_track tracks[k_maximum_tracks_per_looping_sound];
	looping_sound_detail details[k_maximum_details_per_looping_sound];
} map;
struct s_cache_file_header { long total_tags_size, tag_data_size; };
static s_cache_file_header header = {sizeof(map), sizeof(map)};
static auto *cache_files_get_header() { return &header; }
static auto *cache_file_globals_get_tags_header() { return &map; }
#include "cache/cache_file_tag_blocks.h"
""",
            section(loop, "static void looping_sound_check_definition("),
            section(loop, "static void looping_sound_check_pitch_range("),
            r"""
int main()
{
	looping_sound_definition definition = {};
	auto validate = [&]() {
		try { looping_sound_check_definition(&definition); }
		catch (std::runtime_error const &) { return false; }
		return true;
	};
	assert(validate());
	definition.tracks = {k_maximum_tracks_per_looping_sound, map.tracks};
	definition.details = {k_maximum_details_per_looping_sound, map.details};
	assert(validate());
	definition.tracks.count++;
	assert(!validate());
	definition.tracks.count--;
	definition.details.count++;
	assert(!validate());
	definition.details.count--;
	assert(validate());
	auto check = [](long count, long index) {
		try { looping_sound_check_pitch_range(count, index); }
		catch (std::runtime_error const &) { return false; }
		return true;
	};
	long limit = MAXIMUM_PITCH_RANGES_PER_SOUND;
	assert(check(limit, NONE) && check(limit, limit - 1));
	assert(!check(limit, limit) && !check(limit + 1, 0));
	assert(!check(-1, NONE) && !check(1, -2));
	assert(check(1, 0));
}
""",
        ))
        run_probe(source, includes=[Path(__file__).resolve().parents[1] / "include"])
