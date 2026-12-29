"""Exercise TU clump membership with isolated actor and prop storage."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUClumps(unittest.TestCase):
    def test_membership(self):
        clump = "ai/clump.cpp"
        source = "\n".join((
            r"""
#include <cassert>
#include <cstddef>
#define OPENH2_NATIVE
#define NONE (-1)
#ifdef ASSERTS_ENABLED
#define match_assert(file, line, condition) assert(condition)
#else
#define match_assert(file, line, condition) ((void)0)
#endif
#define profile_enter(name) (++profiles)
#define profile_exit(name) (--profiles)
typedef float real;
enum { _object_mask_unit = 1, _object_mask_projectile = 2, _object_mask_creature = 4 };
enum { _object_type_creature = 1, _ai_creature_state_swarm = 1 };
""",
            section(clump, "enum\n{\n\tMAX_PROPS_PER_CLUMP", "\n};"),
            r"""
struct actor_datum
{
	struct { long clump_index, team_index; } meta;
	struct { struct { long body_position; } position; } input;
};
struct clump_datum
{
	long first_prop_index, position, team_index, importance_threshold;
	long max_clump_perception_distance, enemy_sighted_vocalized, last_new_enemy_sighted_time;
	long behavior_state, behavior_state_timer;
};
struct prop_datum { long object_index, next_prop_index, importance; };
struct object_datum { struct { struct { long get_type() { return 0; } } object_identifier; } object; };
struct creature_datum { struct { long ai_state_type; } creature; };
struct swarm_creature_state { long swarm_index; };
struct swarm_creature_iterator { long creature_index; };
#define OBJECT_HEADER_BLOCK_GET(...) nullptr
static void swarm_creature_iterator_new(long, swarm_creature_iterator *) {}
static void *swarm_creature_iterator_next(swarm_creature_iterator *) { return nullptr; }
struct actor_iterator { long index; };
struct clump_iterator { long index; };
struct clump_prop_iterator { long index, next_index; };
static actor_datum actor;
static clump_datum groups[2];
static prop_datum props[4 * MAX_PROPS_PER_CLUMP];
static object_datum object;
static bool marked[4 * MAX_PROPS_PER_CLUMP], marking, existing;
static long profiles, allocations, moves, copies, used;
static clump_datum *clump_get(long i) { return &groups[i]; }
#define PROP_GET(index) (&props[index])
#define PROP_TRY_AND_GET(index) PROP_GET(index)
static void object_marker_begin()
{
	assert(!marking);
	marking = true;
	for (bool &value : marked) value = false;
}
static void object_marker_end() { assert(marking); marking = false; }
static object_datum *object_try_and_get(long i) { return i == NONE ? nullptr : &object; }
static bool object_unmarked(long i) { assert(marking); return !marked[i]; }
static bool object_mark(long i)
{
	bool fresh = object_unmarked(i);
	marked[i] = true;
	return fresh;
}
static long clump_new_prop(clump_datum *to, prop_datum *source)
{
	if (source->importance < to->importance_threshold)
		return NONE;
	props[used] = *source;
	copies++;
	return used++;
}
static void clump_add_prop(clump_datum *to, long index)
{
	props[index].next_prop_index = to->first_prop_index;
	to->first_prop_index = index;
}
static void actor_iterator_new(actor_iterator *it, bool) { it->index = NONE; }
static actor_datum *actor_iterator_next(actor_iterator *it) { return ++it->index ? nullptr : &actor; }
static void clump_iterator_new(clump_iterator *it) { it->index = 0; }
static clump_datum *clump_iterator_next(clump_iterator *it) { return existing && ++it->index == 1 ? &groups[1] : nullptr; }
static real score_clump(actor_datum *, clump_datum *) { return 1; }
static long new_clump(long *, long) { allocations++; return 1; }
static void clump_delete(long) { allocations--; }
static void clump_remove_actor(long i, long) { assert(actor.meta.clump_index == i); actor.meta.clump_index = NONE; }
static void clump_add_actor(long i, long) { assert(actor.meta.clump_index == NONE); actor.meta.clump_index = i; moves++; }
""",
            section(clump, "void clump_prop_iterator_new(clump_prop_iterator *iterator, long clump_index)\n{"),
            section(clump, "prop_datum *clump_prop_iterator_next(clump_prop_iterator *iterator)\n{"),
            section(clump, "short clump_num_props(long clump_index)\n{"),
            "#ifdef OPENH2_NATIVE",
            section(clump, "bool clump_absorb_memory(long to_index, long from_index)\n#else"),
            section(clump, "void clumps_update_actor_membership(void)\n{"),
            r"""
int main()
{
	for (int mode = 0; mode < 2; mode++)
	{
		existing = mode != 0;
		actor = {};
		groups[0] = groups[1] = {};
		groups[0].first_prop_index = groups[1].first_prop_index = NONE;
		groups[0].behavior_state = 1;
		copies = used = allocations = moves = 0;
		for (long i = 0; i <= MAX_PROPS_PER_CLUMP; i++)
		{
			props[used] = {i, NONE, 1};
			clump_add_prop(&groups[0], used++);
		}
		clumps_update_actor_membership();
		assert(!copies && !moves && !allocations && !profiles && !marking);
		assert(!actor.meta.clump_index && !groups[1].behavior_state);
		groups[0].first_prop_index = MAX_PROPS_PER_CLUMP - 1;
		if (existing)
		{
			props[used] = {MAX_PROPS_PER_CLUMP, NONE, 1};
			clump_add_prop(&groups[1], used++);
			clumps_update_actor_membership();
			assert(!copies && !moves && !profiles && !marking && clump_num_props(1) == 1);
			props[groups[1].first_prop_index].object_index = MAX_PROPS_PER_CLUMP - 1;
		}
		clumps_update_actor_membership();
		assert(actor.meta.clump_index == 1 && moves == 1 && allocations == !existing);
		assert(!profiles && !marking && groups[1].behavior_state == 1);
		assert(clump_num_props(1) == MAX_PROPS_PER_CLUMP && copies == MAX_PROPS_PER_CLUMP - mode);
		long expected = 0;
		for (long i = groups[1].first_prop_index; i != NONE; i = props[i].next_prop_index)
			assert(props[i].object_index == expected++);
	}
	groups[0].first_prop_index = NONE;
	assert(clump_absorb_memory(1, 0) && !marking);
}
""",
        ))
        for enabled in (False, True):
            with self.subTest(assertions=enabled):
                run_probe(("#define ASSERTS_ENABLED\n" if enabled else "") + source)
