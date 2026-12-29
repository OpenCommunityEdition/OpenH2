"""Check TU machine tracking without a live session."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUWatcher(unittest.TestCase):
    def test_machines(self):
        membership = "networking/session/network_session_membership.h"
        watcher = "simulation/simulation_watcher.cpp"
        view = "simulation/simulation_view.h"
        source = "\n".join((
            r"""
#include <cassert>
#include <climits>
#include <cstring>
#define OPENH2_NATIVE
#define NONE (-1)
#define NETWORK_EVENT(...) ((void)0)
#define FLAG(i) (1UL << (i))
#define TEST_BIT(mask, i) ((mask) & FLAG(i))
#define NUMBEROF(a) (sizeof(a) / sizeof((a)[0]))
#define MASK(n) (FLAG(n)-1)
#define csmemset std::memset
#define csmemcmp std::memcmp
#define csmemcpy std::memcpy
typedef unsigned char byte;
typedef unsigned short word;
typedef unsigned long dword;
typedef long e_controller_index, s_transport_secure_address, s_transport_secure_nonce, s_transport_secure_identifier;
struct s_network_session_peer_properties {};
struct s_player_configuration {};
""",
            section("networking/network_constants.h", "enum\n{\n\tk_network_maximum_machines_per_session", "\n};"),
            section("game/players.h", "enum\n{\n\tk_number_of_users", "\n};"),
            section("game/game.h", "enum\n{\n\tk_maximum_players", "\n};"),
            section("game/game.h", "struct s_player_identifier\n", "\n};"),
            section(membership, "struct s_network_session_peer\n", "\n};"),
            section(membership, "struct s_network_session_player\n", "\n};"),
            section(membership, "struct s_network_session_membership\n", "\n};"),
            section(membership, "inline bool network_session_membership_players_valid("),
            section("game/game.h", "struct s_machine_identifier\n", "\n};"),
            section("networking/transport/transport_security.h", "struct s_transport_unique_identifier\n", "\n};"),
            r"""
struct s_simulation_world_view_iterator { long next; };
struct c_simulation_view
{
	long m_remote_machine_index;
	s_machine_identifier m_remote_machine_identifier;
	bool removed;
	bool exists() const { return !removed; }
""",
            section(view, "void get_machine_identifier(", "\n\t}"),
            section(view, "long get_machine_index() const", "\n\t}"),
            section(view, "void set_machine_index(", "\n\t}"),
            r"""
};
static void simulation_remove_view_from_world(c_simulation_view *view) { view->removed = true; }
struct c_simulation_world : c_simulation_view
{
	c_simulation_view views[2];
	void set_machine_identifier(s_machine_identifier const *value) { m_remote_machine_identifier = *value; }
	bool is_authority() { return true; }
	bool player_is_active(long) { return false; }
	void get_player_machine(long, s_machine_identifier *) { assert(false); }
	void mark_player_pending_deletion(long) { assert(false); }
	void iterator_begin(s_simulation_world_view_iterator *it, unsigned long) { it->next = 0; }
	bool iterator_next(s_simulation_world_view_iterator *it, c_simulation_view **view)
	{
		while (it->next < 2)
		{
			*view = &views[it->next++];
			if (!(*view)->removed)
				return true;
		}
		return false;
	}
};
static void transport_secure_address_extract_identifier(long const *address, s_transport_unique_identifier *identifier)
{
	memset(identifier, 0, sizeof(*identifier));
	identifier->data[0] = *address;
}
struct c_network_session
{
	s_network_session_membership roster;
	long local;
	s_network_session_membership *get_session_membership_unsafe(long *index, long *host)
	{
		if (index) *index = local;
		if (host) *host = 0;
		return &roster;
	}
	long get_local_session_membership_update_number() { return roster.update_number; }
};
static c_network_session session;
static bool game_is_campaign() { return false; }
static bool game_is_multiplayer() { return true; }
static bool game_is_playback() { return false; }
static bool network_initialized() { return true; }
static bool network_life_cycle_in_game_session(c_network_session **out) { *out = &session; return true; }
enum { _network_observer_owner_simulation };
struct c_network_observer
{
	long registrations;
	void register_owner(long, void *) { registrations++; }
};
static c_network_observer observer;
static void network_life_cycle_get_observer(c_network_observer **out) { *out = &observer; }
struct game_options
{
	struct
	{
		dword machine_valid_mask;
		bool local_machine_exists;
		s_machine_identifier local_machine_identifier, machine_identifiers[k_maximum_machines];
	} machines;
};
static game_options *game_options_get() { assert(false); return nullptr; }

struct c_simulation_watcher
{
	c_simulation_world *m_world;
	c_network_session *m_session;
	c_network_observer *m_observer;
	long m_machine_last_local_membership_update_number, m_machine_last_membership_update_number;
	dword m_machine_valid_mask;
	long m_local_machine_index;
	s_machine_identifier m_machine_identifiers[k_maximum_machines];
	bool m_machine_update_pending, m_changes_pending_acknowledgement;
	void setup_connection();
	bool update_machines(long const *, long, long, long, long, s_network_session_peer const *);
};
""",
            section(watcher, "static bool simulation_peer_machines_valid("),
            section(watcher, "void c_simulation_watcher::setup_connection("),
            section(watcher, "bool c_simulation_watcher::update_machines("),
            r"""
int main()
{
	c_simulation_world world = {};
	c_simulation_watcher watcher = {&world};
	auto &roster = session.roster;
	auto *peers = roster.peers;
	roster.peer_count = 3;
	for (long i = 0; i < roster.peer_count; i++)
	{
		peers[i].secure_address = i + 1;
		for (auto &index : peers[i].user_player_indices)
			index = NONE;
	}
	peers[2].secure_address = 2;
	watcher.setup_connection();
	assert(!observer.registrations && !watcher.m_session);
	peers[2].secure_address = 3;
	watcher.setup_connection();
	assert(observer.registrations == 1 && world.get_machine_index() == 0 && world.m_remote_machine_identifier.identifier[0] == 1);
	for (long i = 0; i < 2; i++)
		world.views[i] = {i + 1, watcher.m_machine_identifiers[i + 1], false};
	auto update = [&](long number, long local, long count) {
		return watcher.update_machines(&peers[0].secure_address, number, number, local, count, peers);
	};
	watcher.m_machine_update_pending = false;
	assert(update(0, 0, 3) && !watcher.m_machine_update_pending);
	assert(!update(1, 0, k_maximum_machines + 1));
	peers[0].secure_address = 3;
	peers[1].secure_address = 1;
	assert(!update(0, 0, 3) && !update(1, 0, 2));
#ifndef DEBUG
	world.views[1].m_remote_machine_index = NONE;
	assert(!update(1, 1, 2));
#endif
	world.views[1].m_remote_machine_index = k_maximum_machines;
	assert(!update(1, 1, 2));
	assert(!watcher.m_machine_update_pending && world.get_machine_index() == 0 && !world.views[0].removed);
	world.views[1].m_remote_machine_index = 2;
	assert(update(1, 1, 2));
	assert(world.get_machine_index() == 1 && world.views[0].removed && world.views[1].get_machine_index() == 0);
	assert(watcher.m_machine_update_pending && watcher.m_machine_valid_mask == MASK(2));
	peers[2].secure_address = 2;
	assert(update(2, 1, 3) && watcher.m_machine_identifiers[2].identifier[0] == 2);
}
""",
        ))
        for checks in ("#define DEBUG\n#define match_assert(f,l,x) assert(x)", "#define match_assert(...) ((void)0)"):
            with self.subTest(checks=checks):
                run_probe(checks + "\n" + source)
