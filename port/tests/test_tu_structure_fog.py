"""Check the TU structure overlay's fog lists in an isolated BSP transfer."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUStructureFog(unittest.TestCase):
    def test_overlay(self):
        path = "render/render_debug_structure.cpp"
        header = "structures/structure_bsp_definitions.h"
        draw = section(path, "void render_debug_structure_draw(void)",
                       "\t\tif (mode == _render_debug_structure_mode_fog_zone_floodfill")
        source = "\n".join((
            r"""
#include <cassert>
#include <cstring>
#define OPENH2_NATIVE
#define NONE -1
#define NUMBEROF(a) (sizeof(a)/sizeof(*(a)))
#define BIT_VECTOR_SIZE_IN_LONGS(n) (((n)+31)/32)
#define BIT_VECTOR_TEST_FLAG(a,i) ((a)[(i)/32] & (1UL<<((i)%32)))
#define BIT_VECTOR_SET_FLAG(a,i,v) ((a)[(i)/32] |= (1UL<<((i)%32)))
#define TAG_BLOCK_GET_ELEMENT(b,i,t) (static_cast<t *>((b)->address)+(i))
#define csmemset std::memset
using word = unsigned short;
enum { MAXIMUM_CLUSTERS_PER_STRUCTURE = 512, _render_debug_structure_mode_off = 0 };
""",
            section("cseries/cseries.h", "#define VALID_INDEX(", "\n"),
            section("tag_files/tag_groups.h", "struct tag_block\n", "\n};"),
            section(header, "enum\n{\n\tMAXIMUM_FOG_PLANES_PER_STRUCTURE", "\n};"),
            *(section(header, "struct s_structure_" + name + "\n", "\n};") for name in (
                "cluster_debug_info", "fog_plane_debug_info", "fog_zone_debug_info", "debug_info")),
            r"""
struct structure_bsp { tag_block debug_info, clusters, fog_planes; };
struct s_render_debug_structure_draw_info { long unused; };
static struct { long mode; } render_debug_structure_globals = {1};
static constexpr long limit = MAXIMUM_FOG_PLANES_PER_STRUCTURE;
static struct
{
	structure_bsp bsp;
	s_structure_debug_info info;
	s_structure_cluster_debug_info cluster;
	s_structure_fog_plane_debug_info planes[limit];
	s_structure_fog_zone_debug_info zones[limit+1];
	long zone;
	long indices[limit+1];
} data;
static auto *global_structure_bsp = &data.bsp;
static struct { tag_block structure_bsp_references; } scenario, *global_scenario = &scenario;
static long global_structure_bsp_index_get() { return 0; }
static long global_structure_bsp_tag_index_get() { assert(scenario.structure_bsp_references.count == 1); return 9; }
static long render_debug_get_cluster_index() { return 0; }
static bool cache_file_tag_contains(long tag, void const *address, long count, unsigned long size)
{
	unsigned long offset = (unsigned long)address - (unsigned long)&data;
	return tag == 9 && count > 0 && offset < sizeof(data) && (unsigned long)count <= (sizeof(data)-offset)/size;
}
static long draws, expected_zone;
""",
            section(path, "static s_structure_debug_info const *render_debug_structure_get_debug_info(void)\n{"),
            section(path, "template<typename T>\nstatic bool render_debug_structure_block_valid"),
            section(path, "static bool render_debug_structure_fog_valid("),
            draw[:draw.rindex("\t\tif (mode ==")],
            r"""
		assert(associated_fog_plane_count == limit && associated_visible_fog_plane_count == limit);
		assert(cluster_fog_plane_index == 0 && cluster_fog_zone_index == expected_zone);
		long first = expected_zone == NONE ? 1 : 0;
		assert(associated_fog_zone_count == limit-first);
		for (long i = 0; i < associated_fog_zone_count; i++)
			assert(associated_fog_zone_indices[i] == i+first);
		for (long i = 0; i < limit; i++)
			assert(associated_fog_plane_indices[i] == i && associated_visible_fog_plane_indices[i] == i);
		draws++;
	}
}
int main()
{
	data.bsp.debug_info = {1, &data.info};
	data.bsp.clusters.count = 1;
	data.bsp.fog_planes.count = limit;
	data.info.clusters = {1, &data.cluster};
	data.info.fog_planes = {limit, data.planes};
	data.info.fog_zones = {limit, data.zones};
	for (long i = 0; i < limit; i++)
		data.indices[i] = data.planes[i].fog_zone_index = i;
	data.cluster.fog_plane_indices = {limit+1, data.indices};
	data.cluster.visible_fog_plane_indices = {limit, data.indices};
	data.cluster.containing_fog_zone_indices = {limit, data.indices};
	render_debug_structure_draw();
	scenario.structure_bsp_references.count = 1;
	render_debug_structure_globals.mode = _render_debug_structure_mode_off;
	render_debug_structure_draw();
	assert(!draws);
	render_debug_structure_globals.mode = 1;
	render_debug_structure_draw();
	assert(draws == 1);
	data.info.fog_zones.count++;
	render_debug_structure_draw();
	data.info.fog_zones.count--;
	data.indices[limit] = limit;
	render_debug_structure_draw();
	data.cluster.fog_plane_indices.count--;
	data.cluster.visible_fog_plane_indices.count++;
	data.indices[limit] = -1;
	render_debug_structure_draw();
	data.indices[limit] = 0;
	data.cluster.containing_fog_zone_indices.count = -1;
	render_debug_structure_draw();
	data.cluster.containing_fog_zone_indices.count = limit;
	data.cluster.visible_fog_plane_indices.count++;
	render_debug_structure_draw();
	assert(draws == 1);
	data.cluster.visible_fog_plane_indices.count--;
	render_debug_structure_draw();
	assert(draws == 2);
	data.cluster.containing_fog_zone_indices = {1, &data.zone};
	data.zone = limit;
	render_debug_structure_draw();
	data.zone = NONE;
	data.planes[0].fog_zone_index = -2;
	render_debug_structure_draw();
	assert(draws == 2);
	data.planes[0].fog_zone_index = expected_zone = NONE;
	render_debug_structure_draw();
	data.planes[0].fog_zone_index = expected_zone = 0;
	render_debug_structure_draw();
	assert(draws == 4);
}
""",
        ))
        for checks in ("#define DEBUG\n#define match_assert(f,l,x) assert(x)", "#define match_assert(...) ((void)0)"):
            with self.subTest(checks=checks):
                run_probe(checks + "\n" + source)
