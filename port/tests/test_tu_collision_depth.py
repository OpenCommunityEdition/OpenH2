"""Exercise the TU sphere and pill queries on an isolated tree."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUCollisionDepth(unittest.TestCase):
    def test_queries(self):
        cpp = "physics/collision_bsp.cpp"
        h = "physics/collision_bsp.h"
        d = "physics/collision_bsp_definitions.h"
        source = "\n".join((
            r"""
#include <cassert>
#include <cstring>
#include <cstdio>
#define NUMBEROF(a) (sizeof(a)/sizeof(a[0]))
#include <cmath>
#include <stdexcept>
#define OPENH2_NATIVE
#define NONE (-1)
#define FLAG(i) (1UL<<(i))
#define MASK(i) (FLAG(i)-1)
#define FLOOR(n,l) ((n)<(l)?(l):(n))
#define PIN(n,l,h) ((n)<(l)?(l):(n)>(h)?(h):(n))
#define TAG_BLOCK_GET_ELEMENT(b,i,t) (assert((i)>=0&&(i)<(b)->count),(t *)(b)->address+(i))
#define _mm_prefetch(...) ((void)0)
using byte = unsigned char;
using word = unsigned short;
using real = float;
struct real_point2d {};
struct real_vector2d {};
struct real_point3d {};
struct real_vector3d {};
struct real_plane3d { real_vector3d n; real distance; };
""",
            section("physics/bsp3d.h", "enum\n{\n\tMAXIMUM_BSP3D_DEPTH", "k_bsp3d_plane_designator_index_mask = MASK(15)\n};"),
            section("tag_files/tag_groups.h", "struct tag_block\n", "\n};"),
            section(d, "struct bsp3d\n{", "struct bsp2d\n{\n\ttag_block nodes;\n};"),
            section(d, "struct collision_bsp\n{", "short material_index;\n};"),
            section(h, "enum\n{\n\tMAXIMUM_COLLISION_FEATURES_PER_TEST", "\n};"),
            section(h, "struct collision_bsp_test_sphere_result\n{", "\n};"),
            section(h, "struct collision_bsp_test_pill_result\n{", "\n};"),
            section(cpp, "#define BSP3D_TEST_PILL_EPSILON", "\n"),
            section(cpp, "struct s_bsp3d_test_node\n{", "\n};"),
            section(cpp, "struct test_sphere_data\n{", "\n};"),
            section(cpp, "struct test_pill_data\n{", "\n};"),
            r"""
static real plane3d_distance_to_point(real_plane3d const *plane, real_point3d const *) { return plane->distance; }
static real dot_product3d(...) { return 0; }
static short projection_from_vector3d(...) { assert(false); return 0; }
static bool projection_sign_from_vector3d(...) { assert(false); return false; }
static void point_from_line3d(...) { assert(false); }
static void project_point3d(...) { assert(false); }
static void plane3d_negate(...) { assert(false); }
static void bsp2d_test_sphere_recursive(...) { assert(false); }
static bool bsp2d_test_pill_recursive(...) { assert(false); return false; }
static long bsp2d_test_point(...) { assert(false); return NONE; }
static bool collision_surface_test_point(...) { assert(false); return false; }
""",
            r"""
static bool debug_bsp;
static struct bsp3d *tree;
static struct { struct { real_point3d position; } camera; } render;
static struct bsp3d *global_bsp3d_get() { return tree; }
static long displayed;
static void render_debug_string(char const *) { displayed++; }
#define csstrnzcpy(...) ((void)0)
#define csstrnzcat(...) ((void)0)
#define csnzappendf(...) ((void)0)
#define input_key_frames_down(k) 0
#define fopen(...) nullptr
#define fprintf(...) assert(false)
#define fclose(...) assert(false)
""",
            section("render/old_render_debug.cpp", "static void render_debug_bsp(void)\n{"),
            section(cpp, "inline void prefetch_node(\n"),
            section(cpp, "static void bsp3d_test_sphere_recursive(\n"),
            section(cpp, "static bool bsp3d_test_pill_recursive(\n"),
            section(cpp, "bool collision_bsp_test_sphere(\n"),
            section(cpp, "bool collision_bsp_find_leaf_for_sphere(\n"),
            section(cpp, "bool collision_bsp_test_pill(\n"),
            r"""
int main()
{
	byte const packed[] = {0x34, 0x12, 0xFF, 0xFF, 0x7F, 0, 0, 0x80};
	bsp3d_node node;
	static_assert(sizeof(node) == sizeof(packed));
	std::memcpy(&node, packed, sizeof(node));
	assert(node.plane_index == 0x1234);
	assert(node.get_child_index(false) == 0x7FFFFF && node.get_child_index(true) == -0x800000);

	bsp3d_node nodes[MAXIMUM_BSP3D_DEPTH + 1] = {};
	real_plane3d plane = {};
	collision_leaf leaves[2] = {};
	collision_bsp bsp = {};
	bsp.bsp3d.nodes = {MAXIMUM_BSP3D_DEPTH + 1, nodes};
	bsp.bsp3d.planes = {1, &plane};
	bsp.leaves = {2, leaves};
	real_point3d center = {};
	real_vector3d vector = {};
	collision_bsp_test_sphere_result sphere = {};
	collision_bsp_test_pill_result pill = {};
	auto query = [&](long depth, bool above, real distance) {
		plane.distance = distance;
		for (long i = 0; i < depth; i++)
		{
			long next = i + 1 < depth ? i + 1 : -long(k_bsp3d_leaf_flag);
			long other = i ? NONE : 1 - long(k_bsp3d_leaf_flag);
			nodes[i].below_child_index = above ? other : next;
			nodes[i].above_child_index = above ? next : other;
		}
		bool valid = depth <= MAXIMUM_BSP3D_DEPTH;
		bool both = !distance;
		tree = &bsp.bsp3d;
		debug_bsp = false;
		displayed = 0;
		render_debug_bsp();
		assert(!displayed);
		debug_bsp = true;
		render_debug_bsp();
		assert(displayed == (valid || (both && !above)));
		try
		{
			assert(!collision_bsp_test_sphere(&bsp, 0, nullptr, &center, 1, &sphere));
			assert(valid && sphere.leaf_count == 1 + both);
			assert(sphere.leaf_indices[0] == (both && above));
		}
		catch (std::runtime_error const &) { assert(!valid && !sphere.leaf_count); }
		try
		{
			assert(!collision_bsp_test_pill(&bsp, &center, &vector, 1, 1, &pill));
			assert(valid && pill.leaf_count == 1 + both && pill.t == 1);
			assert(pill.leaf_indices[0] == (both && !above));
		}
		catch (std::runtime_error const &) { assert(!valid && !pill.leaf_count && !pill.t); }
		long first = NONE;
		try
		{
			assert(collision_bsp_find_leaf_for_sphere(&bsp, &center, 1, &first));
			assert((valid || (both && above)) && first == (both && above));
		}
		catch (std::runtime_error const &) { assert(!valid && !(both && above) && first == NONE); }
	};
	for (long side = 0; side < 2; side++)
	{
		for (long split = 0; split < 2; split++)
		{
			real distance = split ? 0 : side ? 2 : -2;
			query(MAXIMUM_BSP3D_DEPTH, side, distance);
			query(MAXIMUM_BSP3D_DEPTH + 1, side, distance);
			query(2, side, distance);
		}
	}
}
""",
        ))
        for checks in ("#define DEBUG\n#define match_assert(f,l,x) assert(x)", "#define match_assert(...) ((void)0)"):
            with self.subTest(checks=checks):
                run_probe(checks + "\n" + source, ms_extensions=True)
