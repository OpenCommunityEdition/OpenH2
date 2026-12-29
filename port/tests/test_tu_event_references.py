"""Check TU event reference handling without a live session."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUEventReferences(unittest.TestCase):
    def test_references(self):
        events = "simulation/game_interface/simulation_game_events.cpp"
        internal = "simulation/game_interface/simulation_game_internal.cpp"
        run_probe("\n".join((
            r"""
#include <cassert>
#include <cstddef>
#include <initializer_list>
#define OPENH2_NATIVE
#define NONE (-1)
#define match_assert(...) ((void)0)
#define NETWORK_EVENT(...) ((void)0)
#define NUMBEROF(a) (sizeof(a) / sizeof((a)[0]))
#define TEST_BIT(...) false
#define FLAG(i) (1UL << (i))
#define SET_BIT(mask, i, value) ((mask) &= ~FLAG(i))
#define DATUM_GET(...) (&test_player)
typedef float real;
""",
            section("simulation/simulation_event_definition.h", "enum\n{\n\tk_simulation_event_maximum_payload_size", "\n};"),
            section("networking/replication/replication_event.h", "enum\n{\n\tk_replication_event_maximum_type_count", "\n};"),
            r"""
struct player_datum { long machine_index; };
static player_datum test_player = {1};
struct s_machine_identifier {};
static s_machine_identifier machine;
static auto *players_get_machine_identifier(long) { return &machine; }
static long resolved, sent, read_count;
static unsigned long recipients;
static long simulation_object_get_authoritative_entity(long index) { resolved++; return index + 10; }
static long simulation_object_get_predictive_entity(long index) { resolved++; return index + 20; }
struct c_simulation_event_handler
{
	long count, first, last;
	void send_event(long, long size, long *indices, unsigned long mask, long, void const *, long)
	{
		assert((size == 0) == (indices == nullptr));
		sent++;
		recipients = mask;
		count = size;
		if (size)
		{
			first = indices[0];
			last = indices[size - 1];
		}
	}
};
struct c_simulation_world
{
	c_simulation_event_handler handler;
	bool authority;
	bool is_distributed() { return true; }
	bool is_authority() { return authority; }
	auto *get_event_handler() { return &handler; }
	long get_machine_index_by_identifier(s_machine_identifier const *) { return 1; }
};
static c_simulation_world world;
static auto *simulation_get_world() { return &world; }
struct c_simulation_event_definition
{
	long count;
	long number_of_entity_references() { return count; }
};
struct c_replication_outgoing_event
{
	long get_entity_reference(long i) const { read_count++; return 7 + i; }
};
struct s_simulation_view_telemetry_data {};
static real simulation_calculate_entity_relevance(long n, long const *indices, real distance,
	s_simulation_view_telemetry_data const *, bool *in_set)
{
	for (long i = 0; i < n; i++)
		assert(indices[i] == 7 + i);
	if (in_set)
		*in_set = true;
	return distance;
}
""",
            section(events, "void simulation_event_generate("),
            section(events, "void simulation_event_generate_exclusive("),
            section(internal, "real simulation_calculate_event_relevance("),
            r"""
int main()
{
	long indices[] = {5, 6};
	auto &handler = world.handler;
	for (int role = 0; role < 2; role++)
	{
		world.authority = role != 0;
		sent = resolved = 0;
		for (auto send : {simulation_event_generate, simulation_event_generate_exclusive})
		{
			send(0, -1, indices, 0, 0, nullptr, 0);
			send(0, 1, nullptr, 0, 0, nullptr, 0);
			send(0, k_simulation_event_maximum_entity_references + 1, indices, 0, 0, nullptr, 0);
		}
		assert(!sent && !resolved);
		simulation_event_generate(0, 0, nullptr, NONE, 0, nullptr, 0);
		assert(sent == 1 && !handler.count && recipients == ~0UL);
		simulation_event_generate(0, NUMBEROF(indices), indices, 0, 0, nullptr, 0);
		assert(sent == 2 && resolved == 2 && handler.count == 2);
		assert(handler.first == (role ? 15 : 25) && handler.last == handler.first + 1);
		assert(recipients == (role ? ~FLAG(1) : ~0UL));
		simulation_event_generate_exclusive(0, 1, indices, 0, 0, nullptr, 0);
		assert(sent == 2 + role && resolved == 3);
		if (role)
			assert(handler.count == 1 && recipients == FLAG(1));
	}

	c_simulation_event_definition definition;
	c_replication_outgoing_event event;
	bool in_set = true;
	for (long n : {-1, 0, k_event_entity_reference_count + 1})
	{
		definition.count = n;
		in_set = true;
		assert(simulation_calculate_event_relevance(&definition, &event, 3, nullptr, &in_set) == 0);
		assert(!in_set && !read_count);
	}
	definition.count = 2;
	assert(simulation_calculate_event_relevance(&definition, &event, 3, nullptr, &in_set) == 3);
	assert(in_set && read_count == 2);
}
""",
        )))
