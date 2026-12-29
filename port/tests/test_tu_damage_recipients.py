"""Exercise TU damage recipient selection before a damage roll."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUDamageRecipients(unittest.TestCase):
    def test_recipients(self):
        cpp = "objects/damage.cpp"
        source = "\n".join((
            r"""
#include <cassert>
#include <cstddef>
#include <initializer_list>
#define OPENH2_NATIVE
#define NONE (-1)
#define NUMBEROF(a) (sizeof(a)/sizeof(a[0]))
#define TEST_BIT(f,b) ((f)&(1U<<(b)))
#define align_pointer(p,b) (p)
using word = unsigned short;
using byte = unsigned char;
struct c_allocation_base;
enum { _object_mask_all = NONE };
""",
            section("memory/data.h", "#define DATUM_INDEX_TO_ABSOLUTE_INDEX", "\n\n"),
            section("memory/data.h", "struct s_datum_header\n{", "\n};"),
            section("memory/data.h", "struct s_data_array\n{", "\n};"),
            section("memory/data.cpp", "void *datum_try_and_get_unsafe(s_data_array const *data, long index)\n{"),
            section(cpp, "enum\n{\n\tMAXIMUM_MODEL_TARGETS_PER_MODEL", "\n};"),
            section("objects/damage.h", "enum\n{\n\t_damage_area_of_effect_bit", "\n};"),
            r"""
struct object_datum { struct { long parent_object_index; } object; };
struct object_header_datum : s_datum_header { long type; object_datum *datum; };
struct s_damage_data { unsigned long flags; };
static s_data_array headers, *object_header_data = &headers;
""",
            section("objects/objects.cpp", "void *object_try_and_get_unsafe_and_verify_type("),
            section(cpp, "static long damage_get_recipients("),
            "struct real_vector3d; static long events;",
            "#define profile_enter(section) (++events)",
            section(cpp, "void object_cause_damage(s_damage_data *damage_data, long object_index, short node_index, "
                    "short region_index, short material_index, real_vector3d const *object_normal)\n{",
                    "\n\tprofile_enter(profile_section_object_cause_damage);"),
            r"""
}
int main()
{
	object_datum objects[MAXIMUM_OBJECTS_DAMAGED_AT_ONCE + 1] = {};
	object_header_datum entries[NUMBEROF(objects)] = {};
	headers.valid = true;
	headers.count = headers.maximum_count = NUMBEROF(entries);
	headers.size = sizeof(entries[0]);
	headers.data = entries;
	auto id = [](long i) { return BUILD_DATUM_INDEX(1, i); };
	for (long i = 0; i < headers.count; i++)
	{
		entries[i].identifier = 1;
		entries[i].datum = objects + i;
		objects[i].object.parent_object_index = i ? id(i - 1) : NONE;
	}
	long indices[MAXIMUM_OBJECTS_DAMAGED_AT_ONCE];
	s_damage_data damage = {};
	auto collect = [&](long index) { return damage_get_recipients(&damage, index, indices); };
	long last = MAXIMUM_OBJECTS_DAMAGED_AT_ONCE - 1;
	assert(!collect(NONE));
	assert(!collect(id(last + 1)));
	object_cause_damage(&damage, id(last + 1), NONE, NONE, NONE, nullptr);
	assert(!events);
	object_cause_damage(&damage, id(last), NONE, NONE, NONE, nullptr);
	assert(events == 1);
	assert(collect(id(last)) == MAXIMUM_OBJECTS_DAMAGED_AT_ONCE);
	for (long i = 0; i <= last; i++)
		assert(indices[i] == id(last - i));
	objects[0].object.parent_object_index = id(1);
	assert(!collect(id(1)));
	objects[0].object.parent_object_index = NONE;
	entries[0].identifier++;
	assert(!collect(id(1)));
	for (long flag : {_damage_area_of_effect_bit, _damage_kill_instantly_bit, _damage_transferred_bit})
	{
		damage.flags = 1U << flag;
		assert(collect(id(1)) == 1 && indices[0] == id(1));
		assert(!collect(id(0)));
	}
	damage.flags = 0;
	entries[0].identifier--;
	assert(collect(id(1)) == 2 && indices[1] == id(0));
}
""",
        ))
        for checks in ("#define DEBUG\n#define match_assert(f,l,x) assert(x)", "#define match_assert(...) ((void)0)"):
            with self.subTest(checks=checks):
                run_probe(checks + "\n" + source)
