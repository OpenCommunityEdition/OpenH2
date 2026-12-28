"""Exercise TU scenario states with isolated map storage and a fixed clock."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUInterpolators(unittest.TestCase):
    def test_interpolator_states(self):
        scenario = "scenario/scenario_interpolators.cpp"
        source = "\n".join((
            r"""
#include <assert.h>
#include <stdexcept>
#define OPENH2_NATIVE
#define NONE (-1)
#define _string_id_empty_string 0
#define match_assert(file, line, expression) assert(expression)
#define NUMBEROF(a) (sizeof(a) / sizeof((a)[0]))
#define IN_RANGE(x, a, b) ((x) >= (a) && (x) <= (b))
#define FLOOR(x, a) ((x) < (a) ? (a) : (x))
#define CLAMP(x, a, b) ((x) > (b) ? (b) : FLOOR(x, a))
#define TEST_BIT(x, bit) ((x) & (1 << (bit)))
#define SET_BIT(x, bit, on) ((on) ? (x) |= 1 << (bit) : (x) &= ~(1 << (bit)))
typedef unsigned char byte;
typedef float real;
typedef long string_id;
struct c_function_definition
{
	enum { _function_type_periodic };
	long get_function_type() const { return 1; }
	real evaluate(real v, real) const { return v; }
	real evaluate_and_map_to_output_range(real v, real) const { return v; }
	real map_to_output_range(real v) const { return v; }
};
""",
            section("tag_files/tag_groups.h", "struct tag_block\n", "\n};"),
            section("tag_files/tag_groups.h", "#ifdef DEBUG\n#define TAG_BLOCK_GET_ELEMENT", "\n#endif"),
            section("scenario/scenario_interpolators.h", "struct s_scenario_interpolator\n", "\n};"),
            section(scenario, "enum\n{\n\t_scenario_interpolator_state_active_bit", "/* ---------- prototypes */"),
            r"""
static s_scenario_interpolator definitions[MAXIMUM_INTERPOLATORS_PER_SCENARIO];
static struct { tag_block interpolators; } map;
static auto *global_scenario = &map;
static auto *global_scenario_get() { return global_scenario; }
static s_scenario_interpolator_globals globals;
static auto *scenario_interpolator_globals = &globals;
struct s_cache_file_header { long total_tags_size, tag_data_size; };
static s_cache_file_header header = {sizeof(definitions), sizeof(definitions)};
static auto *cache_files_get_header() { return &header; }
static auto *cache_file_globals_get_tags_header() { return definitions; }
#include "cache/cache_file_tag_blocks.h"
static real game_time_get_safe_in_seconds() { return 1.0f; }
static real scenario_interpolator_time_fraction_smooth(real v) { return v; }
real scenario_interpolator_evaluate_at(long, real);
""",
            section(scenario, "static void scenario_interpolators_check_block("),
            section(scenario, "void scenario_interpolators_frame_update("),
            section(scenario, "real scenario_interpolator_get_current_value("),
            section(scenario, "real scenario_interpolator_evaluate_at("),
            section(scenario, "static s_scenario_interpolator_state *scenario_get_interpolator_state(string_id name_id, long *interpolator_index)\n{"),
            section(scenario, "void hs_interpolator_stop_all("),
            section(scenario, "void hs_interpolator_restart_all("),
            r"""
template<typename F> void rejected(F call)
{
	try { call(); assert(false); }
	catch (std::runtime_error const &) {}
}

int main()
{
	long last = NUMBEROF(definitions) - 1;
	map.interpolators = {last + 1, definitions};
	definitions[last].name = 1;
	definitions[last].runtime_multiplier_interpolator_index = NONE;
	definitions[last].runtime_accelerator_interpolator_index = NONE;
	auto &state = globals.states[last];
	assert(scenario_get_interpolator_state(1, nullptr) == &state);
	state.flags = 1;
	state.value_bounds[1] = 1;
	state.time_bounds[1] = 2;
	scenario_interpolators_frame_update(0);
	assert(scenario_interpolator_get_current_value(last) == 0.5f);
	assert(scenario_interpolator_get_current_value(last + 1) == 0);
	assert(scenario_interpolator_evaluate_at(NONE, 1) == 0);
	hs_interpolator_stop_all();
	assert(!state.flags);
	map.interpolators.count++;
	rejected([] { scenario_interpolators_frame_update(0); });
	rejected([] { scenario_get_interpolator_state(1, nullptr); });
	rejected([] { hs_interpolator_restart_all(); });
	assert(!state.flags);
	map.interpolators.count--;
	map.interpolators.address = nullptr;
	rejected([] { scenario_interpolator_get_current_value(0); });
	rejected([] { scenario_interpolator_evaluate_at(0, 1); });
	rejected([] { hs_interpolator_stop_all(); });
	map.interpolators.address = definitions;
	hs_interpolator_restart_all();
	assert(state.flags == 1);
	global_scenario = nullptr;
	assert(scenario_interpolator_get_current_value(last) == 0);
}
""",
        ))
        run_probe(source, includes=[Path(__file__).resolve().parents[1] / "include"])
