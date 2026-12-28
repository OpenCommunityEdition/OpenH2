"""Check TU cluster sound palette selection on an isolated pair of clusters."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUClusterSound(unittest.TestCase):
    def test_palette(self):
        sound = "sound/game_sound.cpp"
        bsp = "structures/structure_bsp_definitions.h"
        source = "\n".join((
            r"""
#include <assert.h>
#include <stdexcept>
#define OPENH2_NATIVE
#define NONE (-1)
#define TEST_BIT(value, bit) ((value) & (1 << (bit)))
#define match_assert(file, line, expression) assert(expression)
#define IN_RANGE(x, a, b) ((x) >= (a) && (x) <= (b))
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
typedef unsigned char byte;
typedef float real, real_decibel;
""",
            section("cseries/cseries.h", "#define VALID_INDEX(", "\n"),
            section("tag_files/tag_groups.h", "struct tag_block\n", "\n};"),
            section("tag_files/tag_groups.h", "struct tag_reference\n", "\n};"),
            section("tag_files/tag_groups.h", "#ifdef DEBUG\n#define TAG_BLOCK_GET_ELEMENT", "\n#endif"),
            section(sound, "enum\n{\n\tk_maximum_tracked_background_sounds", "\n};"),
            section(bsp, "enum e_cluster_portal_bit\n", "\n};"),
            section(bsp, "enum\n{\n\tk_sound_portal_designator_index_mask", "\n};"),
            r"""
template<typename T, long size> struct c_static_array
{
	T entries[size];
	T *get_elements() { return entries; }
	T &operator[](long i) { assert(VALID_INDEX(i, size)); return entries[i]; }
};
template<long size> struct c_static_flags
{
	bool bits[size];
	c_static_flags(long, long) : bits{} {}
	bool test(long i) { assert(VALID_INDEX(i, size)); return bits[i]; }
	void set(long i, bool value) { assert(VALID_INDEX(i, size)); bits[i] = value; }
};
struct real_point3d {};
struct s_structure_sound_cluster { tag_block portal_designators; };
struct cluster_portal { short cluster_indices[2]; long flags; };
struct structure_cluster { short palette, sound; };
struct structure_bsp { tag_block clusters, cluster_portals, palette, sounds; };
struct entry { tag_reference definition; real cutoff_distance; };
static real const k_real_max = 1000, k_maximum_sound_gain_db = 0, k_minimum_sound_gain_db = -100;
static int const _sound_gain_scale_ease_in_out = 0;
static real scale_real_decibel(int, real v, real) { return v; }
static real normalize_and_clamp_linear(real, real, real v, bool) { return v; }
static real structure_get_cluster_distance(structure_bsp *, long, long) { return 1; }
static real game_sound_distance_to_portal(structure_bsp *, cluster_portal const *, real_point3d const *) { return 0; }
""",
            section("cseries/sort.h", "typedef bool (*sort_4byte_compare_function)", ";"),
            section("cseries/sort.cpp", "enum\n{\n\t/* both from the CRT", "\n};"),
            section("cseries/sort.cpp", "template<typename t_type>\nclass templated_sort", "\n};"),
            section("cseries/sort.cpp", "template<typename t_type>\nvoid templated_sort<t_type>::qsort("),
            section("cseries/sort.cpp", "template<typename t_type>\nvoid templated_sort<t_type>::shortsort("),
            section("cseries/sort.cpp", "void qsort_4byte("),
            section(sound, "static bool game_sound_distance_compare(long inA, long inB, void const *distance_array)\n{"),
            section(sound, "/* Finds the palette entries of the clusters"),
            r"""
int main()
{
	long const limit = k_maximum_background_sound_palette_entries;
	structure_cluster clusters[] = {{0,0}, {limit - 1,0}};
	cluster_portal portal = {{1,0},0};
	short id = 0;
	s_structure_sound_cluster sound = {{1, &id}};
	entry entries[limit] = {};
	entries[limit - 1].cutoff_distance = 2;
	structure_bsp structure = {{2,clusters},{1,&portal},{limit,entries},{1,&sound}};
	c_static_array<long, 2> output = {};
	long count = 0;
	auto find = [&]() {
		try
		{
			game_sound_find_cluster_attributes<&structure_cluster::palette, &structure_cluster::sound,
				&structure_bsp::palette, &structure_bsp::sounds, entry, &entry::definition, limit, 2>(
					&structure, 0, nullptr, 0, &output, nullptr, nullptr, nullptr, &count);
		}
		catch (std::runtime_error const &) { return false; }
		return true;
	};
	assert(find() && count == 2 && output[0] == 0 && output[1] == limit - 1);
	structure.palette.count++;
	assert(!find());
	structure.palette.count--;
	clusters[0].palette = limit;
	assert(!find());
	clusters[0].palette = NONE;
	clusters[1].palette = -2;
	assert(!find());
	clusters[1].palette = limit - 1;
	id = 1;
	assert(!find());
	id = 0;
	portal.cluster_indices[0] = 2;
	assert(!find());
	portal.cluster_indices[0] = 1;
	assert(find() && count == 1 && output[0] == limit - 1);
}
""",
        ))
        run_probe(source)
