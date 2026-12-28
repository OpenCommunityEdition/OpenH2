"""Verify TU breakable surface selection with isolated geometry and damage state."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section
from test_tu_collision import SETUP, surface_definitions


class TUBreakableSurfaces(unittest.TestCase):
    def test_damage(self):
        unit = "physics/breakable_surfaces.cpp"
        source = "\n".join((
            surface_definitions(),
            r"""
#include <stddef.h>
#define NUMBEROF(a) (sizeof(a) / sizeof((a)[0]))
#define FLAG(i) (1UL << (i))
#define MASK(i) (FLAG(i) - 1)
#define TEST_BIT(flags, i) ((flags) & FLAG(i))
#define NONE (-1)
""",
            section("cseries/cseries.h", "#define VALID_INDEX(", "\n"),
            section("physics/bsp3d.h", "enum\n{\n\tk_bsp3d_plane_designator_back_flag", "\n};"),
            section("physics/breakable_surfaces.h", "enum\n{\n\tk_maximum_breakable_surfaces_per_structure_bsp", "\n};"),
            section("physics/collision_bsp_definitions.h", "enum\n{\n\t_collision_surface_two_sided_bit", "\n};"),
            section(unit, "enum\n{\n\tMAXIMUM_STRUCTURE_BSPS_PER_SCENARIO", "\n};"),
            section(unit, "enum\n{\n\tMAXIMUM_BREAKABLE_SURFACE_QUEUE_SIZE", "\n};"),
            r"""
struct structure_instanced_geometry_instance { short definition_block_index; };
struct structure_instanced_geometry_definition { collision_bsp bsp; };
struct structure_bsp { tag_block instanced_geometry_instances, instanced_geometry_definitions, collision_materials; };
static structure_bsp structure;
static structure_bsp *global_structure_bsp = &structure;
static collision_bsp *global_collision_bsp;
static long global_structure_bsp_index;
static structure_bsp *global_structure_bsp_get() { assert(global_structure_bsp); return global_structure_bsp; }
static collision_bsp *global_collision_bsp_get() { assert(global_collision_bsp); return global_collision_bsp; }
static struct { bool enabled; } state = {true};
static auto *breakable_surface_globals = &state;
struct s_damage_data { long definition_index; };
static bool game_is_predicted() { return true; }
static long effects;
static void breakable_surface_effect(long, long, s_damage_data const *, long) { effects++; }
""",
            section(unit, "static bool breakable_surface_effect_valid("),
            section(unit, "bool breakable_surface_valid("),
            section(unit, "void distributed_client_breakable_surface_damage_effect("),
            r"""
int main()
{
""",
            SETUP,
            r"""
	global_collision_bsp = &bsp;
	bsp.bsp3d.planes.count = 1;
	structure.collision_materials.count = 1;
	surface.flags = FLAG(_collision_surface_breakable_bit);
	s_damage_data damage = {};
	auto apply = [&](long instance, long group, long seed)
	{
		long before = effects;
		distributed_client_breakable_surface_damage_effect(instance, group, &damage, seed);
		return effects != before;
	};
	global_structure_bsp = nullptr;
	assert(!apply(NONE, 0, 0));
	global_structure_bsp = &structure;
	global_collision_bsp = nullptr;
	assert(!apply(NONE, 0, 0));
	global_collision_bsp = &bsp;
	assert(apply(NONE, 0, 0));
	assert(!apply(NONE, 0, 1));
	assert(!apply(NONE, 1, 0));
	assert(!apply(0, 0, 0));
	edges[0].surface_indices[1] = 1;
	assert(!apply(NONE, 0, 0));
	edges[0].surface_indices[1] = NONE;
	edges[count - 1].edge_indices[1] = 1;
	assert(!apply(NONE, 0, 0));
	edges[count - 1].edge_indices[1] = 0;

	structure_instanced_geometry_instance instance = {1};
	structure_instanced_geometry_definition definition = {bsp};
	structure.instanced_geometry_instances = {1,&instance};
	structure.instanced_geometry_definitions = {1,&definition};
	assert(!apply(0, 0, 0));
	instance.definition_block_index = 0;
	surface.breakable_surface_index = k_maximum_breakable_surfaces_per_instanced_geometry_instance;
	assert(!apply(0, surface.breakable_surface_index, 0));
	surface.breakable_surface_index--;
	assert(apply(0, surface.breakable_surface_index, 0));

	/* Three edges per face. Each face reaches the next one. */
	constexpr long limit = MAXIMUM_BREAKABLE_SURFACE_QUEUE_SIZE;
	static collision_surface faces[limit + 1];
	static collision_edge links[3 * (limit + 1)];
	bsp.surfaces = {limit + 1,faces};
	bsp.edges = {NUMBEROF(links),links};
	for (long i = 0; i <= limit; i++)
	{
		faces[i].first_edge_index = 3 * i;
		faces[i].flags = FLAG(_collision_surface_breakable_bit);
		for (long j = 0; j < 3; j++)
		{
			auto &edge = links[3 * i + j];
			edge.vertex_indices[0] = j;
			edge.edge_indices[0] = 3 * i + (j + 1) % 3;
			edge.surface_indices[0] = i;
			edge.surface_indices[1] = j == 0 && i < limit ? i + 1 : NONE;
		}
	}
	assert(!apply(NONE, 0, 0));
	links[3 * (limit - 1)].surface_indices[1] = NONE;
	assert(apply(NONE, 0, 0));
	assert(effects == 3);
}
""",
        ))
        for debug in (False, True):
            with self.subTest(debug=debug):
                run_probe(("#define DEBUG\n" if debug else "") + source)
