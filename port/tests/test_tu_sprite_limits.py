"""Exercise TU liquid and light volume selection before widget state changes."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUSprites(unittest.TestCase):
    def test_sprites(self):
        liquid = "rasterizer/rasterizer_liquid.cpp"
        volume = "rasterizer/rasterizer_light_volumes.cpp"
        definitions = "objects/widgets/liquid_definitions.h"
        source = "\n".join((
            r"""
#include <assert.h>
#include <math.h>
#include <stdexcept>
#define OPENH2_NATIVE
#define match_assert(file, line, condition) assert(condition)
#define IN_RANGE(x, a, b) ((x) >= (a) && (x) <= (b))
typedef float real;
typedef unsigned short word;
typedef unsigned char byte;
typedef long string_id;
""",
            section("tag_files/tag_groups.h", "struct tag_block\n", "\n};"),
            section("tag_files/tag_groups.h", "struct tag_reference\n", "\n};"),
            section("tag_files/tag_groups.h", "#ifdef DEBUG\n#define TAG_BLOCK_GET_ELEMENT", "\n#endif"),
            "struct c_function_definition { tag_block data; };",
            section(definitions, "enum\n{\n\tk_maximum_arcs_per_liquid", "\n};"),
            section(definitions, "struct s_liquid_core\n", "\n\ttag_block arcs;\n};"),
            section("objects/widgets/liquid.h", "struct s_liquid_state\n", "\n};"),
            section("effects/light_volume_definitions.h", "struct s_light_volume_aspect\n", "\n\ttag_block volumes;\n};"),
            section(liquid, "enum\n{\n\tk_maximum_sprites_per_liquid_arc", "\n};"),
            section(volume, "enum\n{\n\tk_maximum_light_volume_sprites", "\n};"),
            r"""
static struct
{
	s_liquid_arc arcs[k_maximum_arcs_per_liquid];
	s_light_volume volumes[2];
	s_light_volume_runtime_offset offsets[k_maximum_light_volume_sprites];
} tags;
struct s_cache_file_header { long total_tags_size, tag_data_size; };
static s_cache_file_header header = {sizeof(tags), sizeof(tags)};
static auto *cache_files_get_header() { return &header; }
static auto *cache_file_globals_get_tags_header() { return &tags; }
#include "cache/cache_file_tag_blocks.h"
static s_liquid_state default_liquid_state;
static bool default_liquid_state_initialized;
static void rasterizer_liquid_state_initialize(s_liquid_state *) { assert(false); }
""",
            section(liquid, "void rasterizer_liquid_check_definition("),
            section(liquid, "void rasterizer_liquid_state_update("),
            section(volume, "static void rasterizer_light_volume_check_definition("),
            r"""
template<typename F> static bool accepted(F check)
{
	try { check(); }
	catch (std::runtime_error const &) { return false; }
	return true;
}
int main()
{
	liquid_definition definition = {};
	definition.arcs = {k_maximum_arcs_per_liquid, tags.arcs};
	auto check = [&] { rasterizer_liquid_check_definition(&definition); };
	auto &arc = tags.arcs[k_maximum_arcs_per_liquid - 1];
	arc.sprite_count = -1;
	assert(!accepted(check));
	arc.sprite_count = 7;
	assert(!accepted(check));
	arc.sprite_count = 6;
	definition.arcs.count++;
	assert(!accepted(check));
	definition.arcs.count--;
	assert(accepted(check));
	s_liquid_state state = {};
	arc.octave_frequencies[7] = 1;
	rasterizer_liquid_state_update(&state, &arc, 0.25f);
	assert(state.octave_phases[7] == 0.25f && state.time == 0.25f);

	light_volume_definition light = {};
	light.volumes = {2, tags.volumes};
	auto check_light = [&] { rasterizer_light_volume_check_definition(&light); };
	auto &volume = tags.volumes[1];
	volume.sprite_count = k_maximum_light_volume_sprites + 1;
	assert(!accepted(check_light));
	volume.sprite_count--;
	volume.runtime_offsets = {volume.sprite_count, tags.offsets + 1};
	assert(!accepted(check_light));
	volume.runtime_offsets.address = tags.offsets;
	assert(accepted(check_light));
}
""",
        ))
        run_probe(source, includes=[Path(__file__).resolve().parents[1] / "include"])
