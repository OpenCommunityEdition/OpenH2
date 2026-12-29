"""Exercise TU object function variables with isolated map and datum state."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUObjectVariables(unittest.TestCase):
    def test_variables(self):
        p = "objects/object_scripting.cpp"
        source = "\n".join((
            r"""
#include <cassert>
#include <cstddef>
#include <climits>
#include <cstring>
#define OPENH2_NATIVE
#define NONE (-1)
#define NUMBEROF(a) (sizeof(a)/sizeof(a[0]))
#define MAX(a,b) ((a)>(b)?(a):(b))
#define IN_RANGE(x,l,h) ((x)>=(l)&&(x)<=(h))
#define TEST_BIT(f,b) ((f)&(1U<<(b)))
#define align_pointer(p,b) (p)
#define error(...) ((void)0)
using word = unsigned short;
using byte = unsigned char;
using string_id = long;
using real = float;
struct c_allocation_base;
enum { _object_mask_all = NONE, _string_id_empty_string = 0, _string_id_invalid = NONE,
	_object_has_scripted_function_variables_bit = 0 };
""",
            section("memory/data.h", "#define DATUM_INDEX_TO_ABSOLUTE_INDEX", "\n\n"),
            section("memory/data.h", "struct s_datum_header\n{", "\n};"),
            section("memory/data.h", "struct s_data_array\n{", "\n};"),
            section("memory/data.cpp", "void *datum_try_and_get_unsafe(s_data_array const *data, long index)\n{"),
            section(p, "enum\n{\n\tk_maximum_object_function_variables", "\n};"),
            section(p, "struct s_object_function_variable\n{", "\n};"),
            section(p, "struct s_object_scripting_state\n{", "\n};"),
            r"""
struct flags { bool set_value; void set(long, bool value) { set_value = value; } };
struct object_datum { struct { flags physics_flags; } object; };
struct object_header_datum : s_datum_header { long type; object_datum *datum; };
static s_data_array headers, *object_header_data = &headers;
static s_object_scripting_state state, *g_object_scripting_state = &state;
static long tick;
static long game_time_get() { return tick; }
static long game_seconds_to_ticks_round(real seconds) { return long(30 * seconds); }
""",
            section("objects/objects.cpp", "void *object_try_and_get_unsafe_and_verify_type("),
            r"""
static object_datum *object_get(long index)
{
	auto *object = (object_datum *)object_try_and_get_unsafe_and_verify_type(index, _object_mask_all);
	assert(object);
	return object;
}
""",
            section(p, "void object_scripting_initialize_for_new_map("),
            section(p, "void object_scripting_dispose_from_old_map("),
            section(p, "static bool object_scripting_get_function_variable(long object_index, string_id function_variable_string, real *value, long *result_variable_index)\n{"),
            section(p, "void object_scripting_set_function_variable("),
            r"""
int main()
{
	object_datum object = {};
	object_header_datum header = {{1}, 0, &object};
	headers.valid = true;
	headers.count = headers.maximum_count = 1;
	headers.size = sizeof(header);
	headers.data = &header;
	long owner = BUILD_DATUM_INDEX(1, 0);
	auto unchanged = [&](long index) {
		s_object_scripting_state before;
		std::memcpy(&before, &state, sizeof(state));
		object.object.physics_flags.set_value = false;
		object_scripting_set_function_variable(index, 100, 1, 0);
		assert(!std::memcmp(&before, &state, sizeof(state)) && !object.object.physics_flags.set_value);
	};
	unchanged(owner);
	object_scripting_initialize_for_new_map();
	unchanged(BUILD_DATUM_INDEX(2, 0));
	unchanged(BUILD_DATUM_INDEX(1, 1));
	tick = LONG_MAX;
	for (long i = 0; i < k_maximum_object_function_variables; i++)
		object_scripting_set_function_variable(owner, i + 1, 2, 0);
	assert(state.variable_owner_indexes[k_maximum_object_function_variables - 1] == owner);
	unchanged(owner);
	state.variables[2].new_value_set_time--;
	object_scripting_set_function_variable(owner, 100, 4, 0);
	assert(object.object.physics_flags.set_value && state.variables[2].function_variable_string == 100);
	object_scripting_set_function_variable(owner, 100, 6, 0);
	assert(state.variables[2].old_value == 4 && state.variables[2].new_value == 6);
	object_scripting_dispose_from_old_map();
	unchanged(owner);
	object_scripting_initialize_for_new_map();
	object_scripting_set_function_variable(owner, 101, 5, 0);
	assert(state.variables[0].function_variable_string == 101 && state.variable_owner_indexes[1] == NONE);
}
""",
        ))
        for checks in ("#define DEBUG\n#define match_assert(f,l,x) assert(x)", "#define match_assert(...) ((void)0)"):
            with self.subTest(checks=checks):
                run_probe(checks + "\n" + source)
