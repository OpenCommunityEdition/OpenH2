"""Check TU script conversions with an isolated procedure table."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUScriptCast(unittest.TestCase):
    def test_cast(self):
        runtime = "hs/hs_runtime.cpp"
        source = "\n".join((
            r"""
#include <cassert>
#include <initializer_list>
#include <stdexcept>
#define OPENH2_NATIVE
""",
            section("hs/hs.h", "enum e_hs_type\n", "\n};"),
            section("hs/hs.h", "#define hs_type_valid(", "LAST_HS_OBJECT_NAME_TYPE)"),
            section(runtime, "long (*g_typecasting_procedures[", ";"),
            r"""
static short const hs_object_type_masks[NUMBER_OF_HS_OBJECT_TYPES] = {-1, 3, 2, 4, 8, 16};
static long calls;
static long object_index_from_name_index(short i) { calls++; return i+1; }
static long convert(long i) { calls++; return (short)i; }
""",
            section(runtime, "static bool hs_object_type_can_cast(short actual_type, short desired_type)\n{"),
            section(runtime, "bool hs_can_cast(short actual_type, short desired_type)\n{"),
            section(runtime, "long hs_cast(long thread_index, short actual_type, short desired_type, long value)\n{"),
            r"""
int main()
{
	g_typecasting_procedures[_hs_type_long_integer][_hs_type_short_integer] = convert;
	auto reject = [](short actual, short desired) {
		assert(!hs_can_cast(actual, desired));
		try { hs_cast(0, actual, desired, 2); assert(false); }
		catch (std::runtime_error const &) {}
		assert(!calls);
	};
	for (short type : {-1, (int)_hs_unparsed, (int)NUMBER_OF_HS_NODE_TYPES, 32767})
	{
		reject(type, _hs_type_long_integer);
		reject(_hs_type_short_integer, type);
		reject(type, type);
		reject(_hs_passthrough, type);
	}
	reject(_hs_type_long_integer, _hs_type_string);
	reject(_hs_type_unit, _hs_type_vehicle);
	assert(hs_cast(0, _hs_passthrough, _hs_type_boolean, 1) == 1);
	assert(hs_cast(0, _hs_type_scenery_name, _hs_type_scenery_name, 2) == 2);
	assert(hs_cast(0, _hs_type_vehicle_name, _hs_type_unit_name, 3) == 3);
	assert(hs_cast(0, _hs_type_vehicle, _hs_type_unit, 4) == 4);
	assert(!calls);
	assert(hs_cast(0, _hs_type_scenery_name, _hs_type_object, 5) == 6);
	assert(hs_cast(0, _hs_type_short_integer, _hs_type_long_integer, 65535) == -1);
	assert(calls == 2);
}
""",
        ))
        for checks in ("#define DEBUG\n#define match_assert(f,l,x) assert(x)", "#define match_assert(...) ((void)0)"):
            with self.subTest(checks=checks):
                run_probe(checks + "\n" + source)
