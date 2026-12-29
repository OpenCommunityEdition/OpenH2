"""Check TU inventory selection before external weapon effects."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUUnitInventory(unittest.TestCase):
    def test_selection(self):
        units = "units/units.cpp"

        def lookup(path, start, end):
            return section(path, start, end).removesuffix(end)

        source = "\n".join((
            r"""
#include <cassert>
#include <initializer_list>
#include <stdexcept>
#define OPENH2_NATIVE
#define NONE -1
#define SET_BIT(f,i,v) ((f)|=1UL<<(i))
#define TEST_FLAG(f,i) (((f)&(1UL<<(i))) != 0)
#define TEST_BIT(f,i) TEST_FLAG(f,i)
#define TEST_MASK(f,m) false
using real = float;
using string_id = long;
enum { _unit_weapon_set_primary, _unit_weapon_set_secondary, k_unit_weapon_set_count };
enum { k_maximum_weapons_per_unit = 4, _item_in_unit_inventory_bit = 0, _item_hidden_in_unit_inventory_bit };
enum e_unit_drop_type { _unit_drop_type_default };
""",
            section("units/unit_control.h", "struct s_unit_weapon_set\n", "\n};"),
            r"""
static struct unit_datum
{
	struct
	{
		s_unit_weapon_set current_weapon_set, desired_weapon_set;
		long weapon_object_indices[k_maximum_weapons_per_unit];
	} unit;
} player;
static struct weapon_datum { struct { unsigned long flags; long inventory_unit_index; } item; } weapon;
static unit_datum *unit_get(long i) { assert(i == 1); return &player; }
static weapon_datum *weapon_get(long i) { assert(i == 42); return &weapon; }
static bool game_is_distributed() { return true; }
static bool game_is_predicted() { return true; }
static long selected;
""",
            section(units, "static void unit_check_inventory_index("),
            section(units, "static void unit_check_desired_weapon_set("),
            section(units, "static long unit_get_weapon(unit_datum *unit, short inventory_index)\n{"),
            section(units, "long unit_inventory_get_weapon(long unit_index, short inventory_index)\n{"),
            section(units, "void unit_set_desired_weapon_set("),
            "#ifdef DEBUG",
            section(units, "void unit_verify_inventory(long unit_index)\n{"),
            "#else\n#define unit_verify_inventory(i) ((void)0)\n#endif",
            *(lookup(units, "void " + name + "(", "\n\tif (weapon_index != NONE)") +
              "\n\tselected = weapon_index;\n}" for name in (
                  "unit_inventory_drop_weapon", "unit_set_weapon_state", "unit_set_weapon_type")),
            lookup("units/unit_action_system.cpp",
                   "static void unit_action_weapon_ready(long unit_index, string_id desired_mode, bool immediate, bool silent, bool primary_weapon)\n{",
                   "\n\tif (desired_weapon_index != NONE)"),
            r"""
	selected = desired_weapon_index;
}
int main()
{
	auto &inventory = player.unit;
	inventory.current_weapon_set = {0, {NONE, NONE}};
	for (long &index : inventory.weapon_object_indices)
		index = NONE;
	inventory.weapon_object_indices[3] = 42;
	weapon.item = {3, 1};
	s_unit_weapon_set valid = {7, {3, NONE}};
	s_unit_weapon_set invalid = {7, {4, NONE}};
	s_unit_weapon_set duplicate = {8, {3, 3}};
	unit_set_desired_weapon_set(1, &valid);
	auto reject = [](auto action) {
		selected = NONE;
		try { action(); assert(false); }
		catch (std::runtime_error const &) {}
		assert(selected == NONE);
	};
	reject([&]{ unit_set_desired_weapon_set(1, &invalid); });
	reject([&]{ unit_set_desired_weapon_set(1, &duplicate); });
	reject([&]{ unit_set_desired_weapon_set(1, nullptr); });
	reject([&]{ unit_set_weapon_type(1, 3, 0, 0, &invalid); });
	assert(inventory.desired_weapon_set.set_identifier == 7 && inventory.current_weapon_set.set_identifier == 7 &&
		inventory.desired_weapon_set.weapon_indices[0] == 3);
	for (long i : {-2, 4, 32767})
	{
		reject([&]{ unit_inventory_get_weapon(1, (short)i); });
		reject([&]{ unit_inventory_drop_weapon(1, (short)i, _unit_drop_type_default, false); });
		reject([&]{ unit_set_weapon_type(1, i, 0, 0, &valid); });
		reject([&]{ unit_set_weapon_state(1, i, 0, 0, 0); });
	}
	reject([&]{ unit_set_weapon_state(1, 65539, 0, 0, 0); });
	assert(unit_inventory_get_weapon(1, NONE) == NONE);
#ifdef DEBUG
	inventory.current_weapon_set.weapon_indices[0] = 4;
	reject([&]{ unit_verify_inventory(1); });
	inventory.current_weapon_set.weapon_indices[0] = NONE;
#endif
	inventory.desired_weapon_set = invalid;
	reject([&]{ unit_action_weapon_ready(1, 0, false, false, true); });
	reject([&]{ unit_action_weapon_ready(1, 0, false, false, false); });
	unit_set_desired_weapon_set(1, &valid);
	unit_action_weapon_ready(1, 0, false, false, true);
	assert(selected == 42);
	unit_action_weapon_ready(1, 0, false, false, false);
	assert(selected == NONE);
	unit_set_weapon_type(1, 3, 0, 0, &valid);
	assert(selected == 42);
	unit_set_weapon_state(1, 0, 0, 0, 0);
	assert(selected == NONE);
	unit_inventory_drop_weapon(1, 3, _unit_drop_type_default, false);
	assert(selected == 42);
}
""",
        ))
        for checks in ("#define DEBUG\n#define match_assert(f,l,x) assert(x)", "#define match_assert(...) ((void)0)"):
            with self.subTest(checks=checks):
                run_probe(checks + "\n" + source)
