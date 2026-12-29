"""Exercise TU feedback routing with isolated user and controller mappings."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TURumble(unittest.TestCase):
    def test_feedback(self):
        cpp = "game/player_rumble.cpp"
        source = "\n".join((
            r"""
#include <cassert>
#include <cstddef>
#include <cstring>
#define NONE (-1)
#define OPENH2_NATIVE
#define csmemset std::memset
#define align_pointer(p,b) (p)
using byte = unsigned char;
using word = unsigned short;
using real = float;
struct c_allocation_base;
""",
            section("cseries/cseries.h", "#define VALID_INDEX(", "\n"),
            section("memory/data.h", "#define DATUM_INDEX_TO_ABSOLUTE_INDEX", "\n\n"),
            section("memory/data.h", "struct s_datum_header\n{", "\n};"),
            section("memory/data.h", "struct s_data_array\n{", "\n};"),
            section("memory/data.cpp", "void *datum_try_and_get_unsafe(s_data_array const *data, long index)\n{"),
            section("input/controllers.h", "enum e_controller_index", "\n};"),
            section("game/players.h", "enum\n{\n\tk_number_of_users", "\n};"),
            section(cpp, "enum\n{\n\tk_maximum_rumble_impulses", "scripted_rumble_datum scripted_rumble;\n};"),
            r"""
struct player_datum : s_datum_header { short user_index; e_controller_index controller_index; };
static s_data_array players, *player_data = &players;
static struct
{
	long player_user_mapping[k_number_of_users];
	long player_controller_mapping[k_number_of_controllers];
} mappings, *players_globals = &mappings;
static rumble_global_data state, *rumble_globals = &state;
static long queried, calls[k_number_of_controllers];
static rumble_data output[k_number_of_controllers];
static bool halted, enabled;
static bool main_time_halted() { return halted; }
static bool simulation_starting_up() { return false; }
static bool user_interface_controller_get_rumble_enabled(e_controller_index index)
{
	assert(index == _controller3);
	queried++;
	return enabled;
}
static rumble_data rumble_calculate(player_rumble_datum *) { return {23, 42}; }
static void input_set_gamepad_rumbler_state(short index, word left, word right)
{
	assert(VALID_INDEX(index, k_number_of_controllers));
	calls[index]++;
	output[index] = {left, right};
}
""",
            section("game/players.cpp", "long player_index_from_controller_index("),
            section("game/players.cpp", "long player_index_from_user_index("),
            section(cpp, "inline player_rumble_datum *rumble_get(long user_index)\n{"),
            section(cpp, "void rumble_update("),
            r"""
int main()
{
	player_datum player = {{1}, 1, _controller3};
	players.valid = true;
	players.maximum_count = players.count = 1;
	players.size = sizeof(player);
	players.data = &player;
	std::memset(&mappings, -1, sizeof(mappings));
	long index = BUILD_DATUM_INDEX(1, 0);
	mappings.player_user_mapping[1] = index;
	long &owner = mappings.player_controller_mapping[_controller3];
	owner = index;
	auto step = [&](bool connected) {
		queried = 0;
		std::memset(calls, 0, sizeof(calls));
		real before = state.player_rumble_data[1].time_elapsed[0];
		rumble_update(1);
		assert(queried == (connected && !halted));
		assert(state.player_rumble_data[1].time_elapsed[0] == before + !halted);
		for (long i = 0; i < k_number_of_controllers; i++)
		{
			assert(calls[i] == 1);
			bool active = connected && enabled && !halted && i == _controller3;
			assert(output[i].left_frequency == (active ? 23 : 0));
			assert(output[i].right_frequency == (active ? 42 : 0));
		}
	};
	step(true);
	enabled = true;
	step(true);
	player.controller_index = k_no_controller;
	step(false);
	player.controller_index = k_any_controller;
	step(false);
	player.controller_index = _controller3;
	owner = NONE;
	step(false);
	owner = index;
	player.user_index = 0;
	step(false);
	player.user_index = 1;
	player.identifier++;
	step(false);
	player.identifier--;
	halted = true;
	step(true);
	halted = false;
	step(true);
}
""",
        ))
        for checks in ("#define DEBUG\n#define match_assert(f,l,x) assert(x)", "#define match_assert(...) ((void)0)"):
            with self.subTest(checks=checks):
                run_probe(checks + "\n" + source)
