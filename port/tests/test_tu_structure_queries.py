"""Check TU structure queries with synthetic BSP links and query seeds."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUStructureQueries(unittest.TestCase):
    def test_queries(self):
        path = "structures/structures.cpp"
        header = "structures/structure_bsp_definitions.h"
        source = "\n".join((
            r"""
#include <cassert>
#define OPENH2_NATIVE
#define MIN(a,b) ((a)<(b)?(a):(b))
#define NONE (-1)
#define TAG_BLOCK_GET_ELEMENT(b,i,type) (assert((i)>=0 && (i)<(b)->count), (type *)(b)->address+(i))
using real = float;
struct real_point3d {};
struct real_vector3d {};
struct tag_block { long count; void *address; };
struct structure_cluster { tag_block portal_indices; };
struct cluster_portal { short cluster_indices[2]; real_point3d centroid; real bounding_radius; };
struct structure_bsp { tag_block clusters, cluster_portals, instanced_geometry_instances; };
static structure_bsp *global_structure_bsp;
static structure_bsp *global_structure_bsp_get() { assert(global_structure_bsp); return global_structure_bsp; }
static bool sphere_intersects_cone3d(...) { return true; }
static bool sphere_intersects_cluster_portal(...) { return true; }
""",
            section("cseries/cseries.h", "#define VALID_INDEX(", "\n"),
            section(header, "enum\n{\n\tMAXIMUM_CLUSTERS_PER_STRUCTURE", "\n};"),
            section(header, "enum\n{\n\tk_maximum_instance_geometry_instances_per_structure_bsp", "\n};"),
            section(path, "static struct\n{\n\tbool initialized;", "} structure_globals;"),
            section(path, "static bool structure_cluster_index_valid("),
            section(path, "static bool structure_instanced_geometry_index_valid("),
            section(path, "void structure_cluster_marker_begin(void)\n{",
                    "\tstructure_globals.instanced_geometry_marker_initialized = false;\n}"),
            section(path, "static short structure_clusters_in_sphere_recursive(short cluster_index,", ";"),
            section(path, "short structure_clusters_in_sphere(short cluster_index,",
                    "\n}\n\nshort structure_clusters_in_cone(").rsplit("\nshort structure_clusters_in_cone(", 1)[0],
            section(path, "short structure_clusters_in_cone("),
            r"""
#define csmemcpy std::memcpy
#define profile_enter(section) ((void)0)
#include <cstring>
struct visibility_projection {};
struct s_visibility_region
{
	short projection_count;
	visibility_projection projections[1];
	long cluster_count, volume_count;
	void *clusters, *volumes;
};
static long accepted;
""",
            section("visibility/visibility_portal_traversal.cpp", "void visibility_build_region_from_projections(",
                    "if (initial_cluster_index != NONE)"),
            r"""
		accepted = initial_cluster_index;
}

static long seed(long index)
{
	int storage;
	s_visibility_region region = {0, {}, 1, 1, &storage, &storage};
	accepted = NONE;
	visibility_build_region_from_projections(1, region.projections, index, false, false, &region);
	assert(region.projection_count == 1 && !region.cluster_count && !region.volume_count);
	return accepted;
}

using hkShapeKey = unsigned long;
struct hkCdBody { hkShapeKey key; hkShapeKey getShapeKey() const { return key; } };
struct hkShapeRayCastOutput {};
struct c_instanced_geometry_ray_hit_collector { void addRayHit(hkCdBody const &, hkShapeRayCastOutput const &); };
""",
            section("physics/collision_instanced_geometry.cpp", "inline long instance_index_from_key("),
            section("physics/collision_instanced_geometry.cpp", "void c_instanced_geometry_ray_hit_collector::addRayHit(",
                    "if (structure_instanced_geometry_mark(instance_index))"),
            "    assert(instance_index == 1);\n}",
            r"""
int main()
{
	short links[] = {0, 0};
	cluster_portal portal = {{0, 1}};
	structure_cluster clusters[] = {{{2, links}}, {{1, links}}};
	structure_bsp bsp = {{2, clusters}, {1, &portal}, {2, nullptr}};
	real_point3d point;
	real_vector3d direction;
	short out[2], count;
	auto cone = [&](short start) {
		return structure_clusters_in_cone(start, &point, &direction, 1, 0, 1, 1, out, &count);
	};
	assert(!cone(0) && count == 0 && seed(0) == NONE);
	global_structure_bsp = &bsp;
	assert(cone(0) == 1 && count == 2 && out[0] == 0);
	assert(!cone(2) && !count && !structure_globals.cluster_marker_initialized);
	assert(!cone(NONE) && !count);
	assert(seed(1) == 1 && seed(2) == NONE && seed(NONE) == NONE);
	assert(structure_clusters_in_sphere(1, &point, 1, 2, out, &count) == 2 && out[1] == 0);
	assert(!structure_clusters_in_sphere(2, &point, 0, 2, out, &count) && !count);

	structure_cluster_marker_begin();
	assert(!structure_cluster_mark(2) && !structure_cluster_unmarked(NONE));
	assert(structure_cluster_mark(1) && !structure_cluster_mark(1));
	structure_cluster_marker_end();
	structure_instanced_geometry_marker_begin();
	assert(!structure_instanced_geometry_mark(2) && !structure_instanced_geometry_unmarked(NONE));
	c_instanced_geometry_ray_hit_collector collector;
	collector.addRayHit({65537}, {});
	assert(structure_instanced_geometry_unmarked(1));
	collector.addRayHit({1}, {});
	assert(!structure_instanced_geometry_unmarked(1));
	structure_instanced_geometry_marker_end();
	bsp.clusters.count = MAXIMUM_CLUSTERS_PER_STRUCTURE + 1;
	assert(!cone(0) && count == 0 && seed(0) == NONE);
	bsp.clusters.count = 2;
	structure_cluster single = {};
	structure_bsp smaller = {{1, &single}, {}, {1, nullptr}};
	global_structure_bsp = &smaller;
	assert(!cone(1) && count == 0 && seed(1) == NONE);
	assert(cone(0) == 1 && count == 1);
	structure_instanced_geometry_marker_begin();
	assert(!structure_instanced_geometry_mark(1) && structure_instanced_geometry_mark(0));
	structure_instanced_geometry_marker_end();
	global_structure_bsp = &bsp;
	assert(cone(1) == 1 && count == 2 && out[0] == 1);
	global_structure_bsp = nullptr;
	assert(!cone(1) && !count && seed(1) == NONE);
	structure_instanced_geometry_marker_begin();
	assert(!structure_instanced_geometry_mark(0));
	structure_instanced_geometry_marker_end();
}
""",
        ))
        for checks in ("#define DEBUG\n#define match_assert(f,l,x) assert(x)", "#define match_assert(...) ((void)0)"):
            with self.subTest(checks=checks):
                run_probe(checks + "\n" + source)
