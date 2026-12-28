"""Check TU collision surface assembly and feature publication on x86."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


def surface_source():
    header = "physics/collision_bsp_definitions.h"
    tags = "tag_files/tag_groups.h"
    return "\n".join((
        r"""
#include <assert.h>
#define OPENH2_NATIVE
#ifdef DEBUG
#define match_assert(file, line, condition) assert(condition)
#define match_vassert(file, line, condition, message) assert(condition)
#else
#define match_assert(file, line, condition) ((void)0)
#define match_vassert(file, line, condition, message) ((void)0)
#endif
typedef unsigned char byte;
typedef unsigned short word;
typedef float real;
""",
        section(tags, "struct tag_block\n", "\n};"),
        section(tags, "#ifdef DEBUG\n#define TAG_BLOCK_GET_ELEMENT", "\n#endif"),
        section("tag_files/tag_groups.cpp", "void *tag_block_get_element_with_size("),
        section("math/real_math.h", "union real_point3d\n", "\n};"),
        section(header, "enum\n{\n\tMAXIMUM_VERTICES_PER_COLLISION_SURFACE", "\n};"),
        *(section(header, "struct " + name + "\n", "\n};") for name in (
            "bsp3d", "bsp2d", "collision_bsp", "collision_surface", "collision_edge", "collision_vertex")),
        section("physics/collision_bsp.cpp", "short collision_surface_polygon("),
        r"""
/* Observe the untransformed feature before the prism is built. */
struct real_matrix4x3 {};
struct real_plane3d {};
struct collision_feature_list { short count; };
static void bsp3d_get_plane_from_designator(bsp3d const *, short, real_plane3d *) {}
static void matrix4x3_transform_point(...) { assert(false); }
static void matrix4x3_transform_plane(...) { assert(false); }
static void collision_features_from_polygon(short count, real_point3d const *points, real_plane3d const *,
	real, real, long, unsigned long, long, byte, byte, short, collision_feature_list *features)
{
	for (short i = 0; i < count; ++i)
		assert(points[i].x == i);
	features->count = count;
}
""",
        section("physics/collision_features.cpp", "void collision_features_from_surface("),
        r"""
int main()
{
	constexpr long count = MAXIMUM_VERTICES_PER_COLLISION_SURFACE;
	collision_surface surface = {};
	collision_edge edges[count] = {};
	collision_vertex vertices[count] = {};
	collision_bsp bsp = {};
	bsp.surfaces = {1, &surface};
	bsp.edges = {count, edges};
	bsp.vertices = {count, vertices};
	for (long i = 0; i < count; ++i)
	{
		long side = i % 2;
		edges[i].surface_indices[!side] = -1;
		edges[i].vertex_indices[side] = i;
		edges[i].edge_indices[side] = (i + 1) % count;
		vertices[i].point.x = (real)i;
	}
	auto check = [&]()
	{
		collision_feature_list features = {-1};
		collision_features_from_surface(&bsp, 0, nullptr, 0, 0, 0, 0, &features);
		return features.count;
	};
	assert(check() == count);
	bsp.vertices.count--;
	assert(check() == -1);
	bsp.vertices.count++;
	assert(check() == count);
}
""",
    ))


class TUCollision(unittest.TestCase):
    def test_surface(self):
        source = surface_source()
        for debug in (False, True):
            with self.subTest(debug=debug):
                run_probe(("#define DEBUG\n" if debug else "") + source)
