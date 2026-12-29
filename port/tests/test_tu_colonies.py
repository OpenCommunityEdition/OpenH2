"""Check the first pass of TU colony growth with isolated spore data."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUColony(unittest.TestCase):
    def test_growth(self):
        path = "effects/colonies.cpp"
        source = "\n".join((
            r"""
#include <cassert>
#include <cstring>
#define OPENH2_NATIVE
#define NONE (-1)
#define MIN(a,b) ((a)<(b)?(a):(b))
#define csmemset std::memset
#define align_pointer(p,b) (p)
#define match_vassert(f,l,x,m) match_assert(f,l,x)
using real = float;
using byte = unsigned char;
using word = unsigned short;
struct c_allocation_base;
""",
            section("memory/data.h", "#define DATUM_INDEX_TO_ABSOLUTE_INDEX", "\n\n"),
            section("memory/data.h", "struct s_datum_header\n{", "\n};"),
            section("memory/data.h", "struct s_data_array\n{", "\n};"),
            section("memory/data.cpp", "void *datum_try_and_get_unsafe(s_data_array const *data, long index)\n{"),
            section(path, "enum\n{\n\tk_maximum_colonies_per_map", "\n};"),
            "#ifdef DEBUG",
            section("memory/data.cpp", "void *datum_get(s_data_array *data, long index)\n{"),
            "#endif",
            section("memory/data.h", "#ifdef DEBUG\n#define DATUM_GET(", "\n#endif"),
            r"""
struct colony_datum : s_datum_header { long spore_count, first_spore_index; real growth_amount; };
struct spore_datum : s_datum_header { long colony_next_spore_index; };
enum { k_colony_priority_count = 1 };
struct spore_growth_info { real growth_desire[1]; };
struct growth_candidate {};
struct growth_action {};
static colony_datum colony;
static spore_datum spores[k_maximum_spores_per_colony];
static s_data_array colonies, data;
static struct { s_data_array *colonies, *spores; } globals = {&colonies, &data};
static auto *colony_globals = &globals;
static long evaluated;
static void spore_build_growth_info(long, long index, spore_growth_info *info)
{
	assert(index == BUILD_DATUM_INDEX(1, evaluated));
	evaluated++;
	info->growth_desire[0] = 0;
}
""",
            section(path, "static void colony_grow(long colony_index)\n{",
                    "match_assert(THIS_FILE, 1853, spore_count==colony->spore_count);"),
            r"""
}

static void check(long count, long first, bool accepted)
{
	colony = {{1}, count, first, 1.5f};
	evaluated = 0;
	colony_grow(BUILD_DATUM_INDEX(1, 0));
	assert(colony.growth_amount == (accepted ? 0.5f : 1.5f));
	assert(evaluated == (accepted ? count : 0));
}

int main()
{
	colonies.data = &colony;
	colonies.valid = true;
	colonies.count = colonies.maximum_count = 1;
	colonies.size = sizeof(colony);
	data.data = spores;
	data.valid = true;
	data.count = data.maximum_count = k_maximum_spores_per_colony;
	data.size = sizeof(spore_datum);
	for (long i = 0; i < data.count; i++)
	{
		spores[i].identifier = 1;
		spores[i].colony_next_spore_index = i + 1 < data.count ? BUILD_DATUM_INDEX(1, i + 1) : NONE;
	}
	long first = BUILD_DATUM_INDEX(1, 0);
	check(0, NONE, true);
	check(data.count, first, true);
	check(-1, first, false);
	check(data.count + 1, first, false);
	check(data.count - 1, first, false);
	check(2, BUILD_DATUM_INDEX(1, data.count - 1), false);
	check(1, BUILD_DATUM_INDEX(1, data.count), false);
	spores[1].identifier++;
	check(data.count, first, false);
	spores[1].identifier--;
	check(data.count, first, true);
}
""",
        ))
        for checks in ("#define DEBUG\n#define match_assert(f,l,x) assert(x)", "#define match_assert(...) ((void)0)"):
            with self.subTest(checks=checks):
                run_probe(checks + "\n" + source)
