"""Exercise TU fog queues, mixing and colour parsing with isolated map storage."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUFog(unittest.TestCase):
    def test_fog(self):
        fog = "scenario/scenario_fog.cpp"
        series = "cseries/cseries.h"
        colors = "white grey black red green blue yellow cyan magenta pink lightblue orange purple aqua darkgreen salmon violet"
        source = "\n".join((
            r"""
#define _CRT_SECURE_NO_WARNINGS
#include <assert.h>
#include <initializer_list>
#include <ctype.h>
#include <stddef.h>
#include <stdexcept>
#include <stdlib.h>
#include <string.h>
#define OPENH2_NATIVE
#define NONE (-1)
#define NUMBEROF(a) (sizeof(a) / sizeof((a)[0]))
#define match_assert(file, line, condition) assert(condition)
#define match_vassert(file, line, condition, message) assert(condition)
#define IN_RANGE(x, a, b) ((x) >= (a) && (x) <= (b))
#define PIN(x, a, b) ((x) < (a) ? (a) : MIN(x, b))
#define MIN(x, b) ((x) < (b) ? (x) : (b))
#define csmemset memset
#define FLAG(bit) (1UL << (bit))
#define error(...) ((void)0)
enum { LONG_BITS = 32, LONG_BITS_BITS = 5, UNSIGNED_CHAR_MAX = 255, MAXIMUM_STRING_SIZE = 1024 };
typedef float real;
typedef long string_id;
typedef unsigned char byte;
typedef unsigned short word;
""",
            section(series, "#define VALID_INDEX(", "\n"),
            section(series, "#define BIT_VECTOR_SIZE_IN_LONGS(", "\n\n"),
            section("tag_files/tag_groups.h", "struct tag_reference\n", "\n};"),
            section("tag_files/tag_groups.h", "struct tag_block\n", "\n};"),
            section("tag_files/tag_groups.h", "#ifdef DEBUG\n#define TAG_BLOCK_GET_ELEMENT", "\n#endif"),
            section("math/color_math.h", "union real_rgb_color\n", "\n};"),
            section("math/color_math.h", "union real_argb_color\n", "\n};"),
            section("scenario/scenario_fog.h", "struct s_scenario_patchy_fog\n", "\n\tword pad;\n};"),
            section(fog, "enum\n{\n\tMAXIMUM_FOG_CLUSTERS", "\n\tlong size;\n};"),
            r"""
struct structure_cluster { tag_block portal_indices; long scenario_atmospheric_fog_index; };
struct cluster_portal { short cluster_indices[2]; };
struct real_point3d {};
static struct { tag_block clusters, cluster_portals; } bsp;
static auto *global_structure_bsp = &bsp;
static struct { tag_block atmospheric_fog_palette, interpolators; } scenario;
static auto *global_scenario = &scenario;
static struct
{
	s_scenario_atmospheric_fog_palette_entry fog[2];
	s_scenario_atmospheric_fog_mixer mixers[MAXIMUM_ATMOSPHERIC_FOG_MIXERS];
} tags;
struct s_cache_file_header { long total_tags_size, tag_data_size; };
static s_cache_file_header header = {sizeof(tags),sizeof(tags)};
static auto *cache_files_get_header() { return &header; }
static auto *cache_file_globals_get_tags_header() { return &tags; }
#include "cache/cache_file_tag_blocks.h"
static real structure_distance_to_portal(decltype(&bsp), cluster_portal const *, real_point3d const *) { return 1; }
static real scenario_interpolator_get_current_value(long) { return 0.5f; }
static real_argb_color named = {{1,0,0,0}};
""",
            *(f"static auto *global_real_argb_{name} = &named;" for name in colors.split()),
            section("cseries/cseries.cpp", "char *strncpy_debug("),
            section("cseries/cseries.cpp", "char *csstrnzcpy("),
            section(fog, "static bool fog_get_value_from_string(char const *value_string, real *result)\n{"),
            section(fog, "static bool fog_get_color_from_string(char const *color_string, real_argb_color *result)\n{"),
            section(fog, "static s_scenario_atmospheric_fog_palette_entry const *scenario_get_atmospheric_fog(long atmospheric_fog_index)\n{"),
            section(fog, "static void fog_mix_real_values(byte const *source_a_ptr,", "long structure_size);"),
            section(fog, "static long fog_build_cluster_queue(long cluster_index, real_point3d const *camera_position, long cluster_queue_length, s_fog_cluster_queue_entry *cluster_queue)\n{", "\n}\n\nstatic real fog_override_amount_get(").rsplit("\n", 1)[0],
            r"""
template<typename F> static bool rejected(F work)
{
	try { work(); }
	catch (std::runtime_error const &) { return true; }
	return false;
}
int main()
{
	real_argb_color color;
	assert(fog_get_color_from_string("black", &color) && color.alpha == 1);
	assert(!fog_get_color_from_string(nullptr, &color) && color.alpha == 0);
	for (auto s : {"", "1234.1.1", "1.123.1", "1.1.123"})
		assert(!fog_get_color_from_string(s, &color) && color.alpha == 0);
	short link = 0;
	structure_cluster clusters[] = {{{1,&link},0}, {{1,&link},0}};
	cluster_portal portal = {{0,1}};
	bsp = {{2,clusters},{1,&portal}};
	s_fog_cluster_queue_entry queue[2];
	assert(rejected([&] { fog_build_cluster_queue(2, nullptr, 2, queue); }));
	assert(rejected([&] { fog_build_cluster_queue(0, nullptr, 1, queue); }));
	assert(fog_build_cluster_queue(0, nullptr, 2, queue) == 2 && queue[1].cluster_index == 1);

	scenario.atmospheric_fog_palette = {2,tags.fog};
	scenario.interpolators.count = 1;
	tags.fog[1].maximum_density = 1;
	for (auto &mixer : tags.mixers)
		mixer.runtime_atmospheric_fog_source_index = 1;
	tags.fog[0].mixers = {MAXIMUM_ATMOSPHERIC_FOG_MIXERS,tags.mixers};
	s_scenario_atmospheric_fog_palette_entry output[2] = {};
	auto mix = [&](long capacity) { return fog_build_remixed_fog_array(queue, 2, output, capacity); };
	tags.fog[0].mixers.count++;
	assert(rejected([&] { mix(2); }) && queue[0].remixed_fog_index == NONE);
	tags.fog[0].mixers.count--;
	assert(rejected([&] { mix(1); }) && queue[1].remixed_fog_index == NONE);
	assert(fog_build_cluster_queue(0, nullptr, 2, queue) == 2);
	assert(mix(2) == 2 && queue[1].remixed_fog_index == 1 && output[1].maximum_density == 0.75f);
}
""",
        ))
        run_probe(source, includes=[Path(__file__).resolve().parents[1] / "include"])
