"""Exercise the TU collision logger during nested and interrupted queries."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUCollisionUsage(unittest.TestCase):
    def test_scopes(self):
        cpp = "physics/collision_usage.cpp"
        h = "physics/collision_usage.h"
        source = "\n".join((
            r"""
#include <cassert>
#include <cstring>
#include <stdexcept>
#define OPENH2_NATIVE
#define NONE (-1)
#define NUMBEROF(a) (sizeof(a)/sizeof(a[0]))
#define csmemset std::memset
#define csmemcpy std::memcpy
#define error(...) ((void)0)
static bool game_in_progress() { return true; }
static bool game_in_editor() { return false; }
static bool main_time_halted() { return false; }
""",
            section("cseries/cseries.h", "#define VALID_INDEX(", "\n"),
            section(h, "enum\n{\n\t_collision_function_vector", "MAXIMUM_COLLISION_USER_STACK_DEPTH = 32\n};"),
            section(cpp, "enum\n{\n\tk_collision_period_total", "\n};"),
            section(cpp, "struct collision_log\n{", "collision_function function[NUMBER_OF_COLLISION_FUNCTION_TYPES];\n};"),
            section(cpp, "bool global_collision_log_enable = ", "collision_usage_last_frame_buffer[k_collision_period_total + 1];"),
            section(h, "class c_collision_log_user\n{", "\n};"),
            section(h, "#define collision_log_begin_user(", "\n#else").split("#else")[0],
            section(cpp, "static short collision_log_get_current_period(void)\n{"),
            section(cpp, "static void collision_log_store_period(short collision_period)\n{"),
            section(cpp, "void collision_log_initialize("),
            section(cpp, "void collision_log_dispose("),
            section(cpp, "void collision_log_enable("),
            section(cpp, "void collision_log_begin_frame("),
            section(cpp, "void collision_log_begin_period("),
            section(cpp, "void collision_log_end_period("),
            section(cpp, "static short collision_log_get_current_user(short collision_function)\n{"),
            section(cpp, "void collision_log_usage("),
            r"""
static void query(long depth, bool interrupt)
{
	short before = global_current_collision_user_depth;
	collision_log_begin_user(nullptr, 0, _collision_user_ai_path);
	assert(global_current_collision_user_depth == before + (global_collision_log_enable && before < MAXIMUM_COLLISION_USER_STACK_DEPTH));
	if (depth)
		query(depth - 1, interrupt);
	else if (interrupt)
		throw std::runtime_error("Query interrupted");
	else
		collision_log_usage(_collision_function_vector);
	collision_log_end_user(nullptr, 0);
	assert(global_current_collision_user_depth == before);
}
int main()
{
	collision_log_initialize();
	query(1, false);
	collision_log_enable(true);
	collision_log_begin_frame();
	long period = _collision_period_game_tick;
	collision_log_begin_period(period);
	auto &sample = collision_usage_current.function[_collision_function_vector];
	query(MAXIMUM_COLLISION_USER_STACK_DEPTH, false);
	assert(sample.usage_by_user[_collision_user_ai_path].calls == 1);
	try { query(3, true); assert(false); }
	catch (std::runtime_error const &) {}
	assert(global_current_collision_user_depth == 1);
	collision_log_begin_period(period);
	collision_log_end_period();
	assert(global_collision_period_depth == 1 && sample.total_all_users.calls == 1);
	auto reject = [](auto call) {
		short depth = global_collision_period_depth;
		short current = collision_log_get_current_period();
		try { call(); assert(false); }
		catch (std::runtime_error const &) {}
		assert(global_collision_period_depth == depth && collision_log_get_current_period() == current);
	};
	reject([] { collision_log_begin_period(NONE); });
	reject([] { collision_log_begin_period(NUMBER_OF_COLLISION_TIME_PERIODS); });
	assert(sample.total_all_users.calls == 1);
	for (long i = 1; i < MAXIMUM_COLLISION_PERIOD_STACK_DEPTH; i++)
		collision_log_begin_period(i % 2);
	assert(global_collision_period_depth == MAXIMUM_COLLISION_PERIOD_STACK_DEPTH);
	query(1, false);
	reject([] { collision_log_begin_period(_collision_period_camera); });
	assert(sample.total_all_users.calls == 1);
	for (long i = MAXIMUM_COLLISION_PERIOD_STACK_DEPTH; i; i--)
		collision_log_end_period();
	assert(!global_collision_period_depth);
	reject([] { collision_log_end_period(); });
	collision_log_begin_period(period);
	query(0, false);
	collision_log_begin_period(_collision_period_camera);
	assert(collision_usage_this_frame_buffer[period].valid);
	query(0, false);
	collision_log_begin_frame();
	assert(!global_collision_period_depth && !sample.total_all_users.calls);
	assert(!collision_usage_this_frame_buffer[period].valid);
	collision_log_begin_period(period);
	collision_log_enable(true);
	collision_log_dispose();
	assert(!global_collision_period_depth && !global_current_collision_user_depth);
	collision_log_initialize();
	collision_log_begin_frame();
	assert(global_current_collision_user_depth == 1 && !global_collision_log_enable);
	collision_log_dispose();
}
""",
        ))
        for checks in ("#define DEBUG\n#define match_assert(f,l,x) assert(x)", "#define match_assert(...) ((void)0)"):
            with self.subTest(checks=checks):
                run_probe(checks + "\n" + source, ms_extensions=True)
