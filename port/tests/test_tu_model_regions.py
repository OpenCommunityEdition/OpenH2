"""Exercise TU model region selection with an isolated geometry cache."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUModelRegions(unittest.TestCase):
    def test_model_regions(self):
        lod = "render/render_lod_new.cpp"
        code = "\n".join((
            r"""
#include <assert.h>
#include <stdexcept>
#include <string.h>
#define OPENH2_NATIVE
#define NONE (-1)
#define match_assert(file, line, expression) assert(expression)
#define csmemset memset
typedef unsigned char byte;
typedef long string_id;
""",
            section("cseries/cseries.h", "#define VALID_INDEX(", "\n"),
            section("tag_files/tag_groups.h", "struct tag_block\n", "\n};"),
            section("tag_files/tag_groups.h", "struct tag_reference\n", "\n};"),
            section("tag_files/tag_groups.h", "#ifdef DEBUG\n#define TAG_BLOCK_GET_ELEMENT", "\n#endif"),
            section("models/render_model_definitions.h", "enum\n{\n\tMAXIMUM_NODES_PER_MODEL", "\n};"),
            section("models/model_definitions.h", "struct s_model_variant\n", "\n};"),
            section("models/model_definitions.h", "struct s_model_variant_region\n", "\n};"),
            r"""
struct render_model_region { long index; };
struct render_model_definition { tag_block regions; };
struct s_model_definition { tag_block runtime_regions, variants; };
struct object_datum { long definition_index; struct { long model_variant_index; } object; };
struct object_definition { struct { tag_reference model; } object; };
struct render_lod_info { short region_zsort_offset_enums[1][MAXIMUM_REGIONS_PER_MODEL]; };
static struct
{
	render_model_region regions[MAXIMUM_REGIONS_PER_MODEL];
	s_model_variant variant;
	s_model_variant_region region;
} map;
struct s_cache_file_header { long total_tags_size, tag_data_size; };
static s_cache_file_header header = {sizeof(map), sizeof(map)};
static auto *cache_files_get_header() { return &header; }
static auto *cache_file_globals_get_tags_header() { return &map; }
#include "cache/cache_file_tag_blocks.h"
static render_model_definition model = {{MAXIMUM_REGIONS_PER_MODEL, map.regions}};
static s_model_definition definition = {model.regions, {1, &map.variant}};
static object_datum instance;
static object_definition object;
static auto *object_get(long) { return &instance; }
static auto *object_definition_get(long) { return &object; }
static auto *model_definition_get(long) { return &definition; }
static auto *render_model_definition_get(long) { return &model; }
static char permutations[MAXIMUM_REGIONS_PER_MODEL];
static void object_get_region_information(long, long *count, char **desired, char **last, void *)
{
	*count = definition.runtime_regions.count;
	*desired = *last = permutations;
}
static char *render_object_get_render_state_last_permutations(long) { return permutations; }
static int attempts;
static bool render_lod_new_geometry_in_cache(long, char const *, char *, long, bool, byte *, bool *)
{
	++attempts;
	return true;
}
static void render_lod_new_set_last_level_of_detail_rendered(long, char) {}
""",
            section(lod, "static void render_lod_new_get_region_zsort_offsets(\n"),
            section(lod, "static bool render_lod_new_find_geometry(\n"),
            r"""
int main()
{
	render_lod_info info = {};
	short detail = 0;
	long count = 0;
	byte sections[MAXIMUM_REGIONS_PER_MODEL];
	bool previous = false;
	auto geometry = [&](bool first) {
		return render_lod_new_find_geometry(0, first, 0, &detail, NONE, sections, &count, &previous);
	};
	auto offsets = [&]() {
		try { render_lod_new_get_region_zsort_offsets(0, 1, 0, &info); }
		catch (std::runtime_error const &) { return false; }
		return true;
	};
	map.variant.regions = {1, &map.region};
	map.region.sort_offset = 4;
	assert(geometry(true) && geometry(false) && attempts == 2);
	assert(offsets() && info.region_zsort_offset_enums[0][MAXIMUM_REGIONS_PER_MODEL - 1] == 4);
	model.regions.count++;
	previous = true;
	assert(!geometry(true) && !previous);
	previous = true;
	assert(!geometry(false) && !previous && attempts == 2);
	model.regions.count--;
	definition.runtime_regions.count++;
	previous = true;
	assert(!offsets() && !geometry(false) && !previous && attempts == 2);
	definition.runtime_regions.count--;
	map.variant.runtime_variant_region_indices[0] = 1;
	assert(!offsets());
	map.variant.runtime_variant_region_indices[0] = NONE;
	assert(offsets() && !info.region_zsort_offset_enums[0][0]);
	assert(geometry(false) && attempts == 3);
}
""",
        ))
        run_probe(code, includes=[Path(__file__).resolve().parents[1] / "include"])
