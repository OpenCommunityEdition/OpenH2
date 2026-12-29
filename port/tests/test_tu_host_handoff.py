"""Check TU host handoff without a live session."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUHostHandoff(unittest.TestCase):
    def test_handoff(self):
        membership = "networking/session/network_session_membership.h"
        session = "networking/session/network_session"
        source = "\n".join((
            r"""
#include <cassert>
#include <cstring>
#define OPENH2_NATIVE
#define NONE (-1)
#define NETWORK_EVENT(...) ((void)0)
#define FLAG(i) (1UL << (i))
#define TEST_BIT(mask, i) ((mask) & FLAG(i))
#define NUMBEROF(a) (sizeof(a) / sizeof((a)[0]))
#define MASK(n) (FLAG(n)-1)
#define SET_BIT(m,i,b) ((m)=(b)?((m)|FLAG(i)):((m)&~FLAG(i)))
#define csmemset std::memset
#define csmemcpy std::memcpy
typedef unsigned char byte;
typedef unsigned short word;
typedef unsigned long dword;
typedef long e_controller_index, s_transport_secure_address, s_transport_secure_nonce, s_transport_secure_identifier;
struct s_network_session_peer_properties
{
	struct { dword connectivity_mask; } connectivity;
	bool get_host_banned() const { return false; }
};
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
            section(session + ".h", "struct s_local_state_data_host_handoff\n", "\n\t};"),
            r"""
struct s_local_session_peer { long membership_update_number, parameters_update_number; };
struct s_network_message_host_transition { long session_id; };
struct s_network_message_host_handoff { long session_id, new_host_peer_index, new_host_address; };
static struct
{
	bool unknown17d5;
	struct
	{
		long host_handoff_connectivity_wait_msec, host_handoff_initiate_timeout_msec;
		long host_handoff_selection_timeout_msec, host_handoff_selection_delay_msec;
	} session;
} g_network_configuration = {false, {10, 10, 10, 10}};

enum { _network_session_state_host_handoff, _session_message_reliable,
	_network_message_host_handoff, _network_message_host_transition };
static bool network_life_cycle_matchmaking_is_in_progress() { return false; }
static long network_time_since(dword) { return 0; }
static long network_time_get() { return 0; }
static bool compare_peers_as_hosts(long, long, long, s_network_session_peer const *) { return false; }
static long tied;
#define _random_range(seed, name, file, line, first, count) (tied = (count), tied - 1)

struct c_network_session
{
	struct { s_local_state_data_host_handoff host_handoff; } m_local_state_data;
	s_network_session_membership m_session_membership;
	s_local_session_peer peers[k_network_maximum_machines_per_session];
	struct { long update_number; } m_session_parameters;
	long m_local_state, m_local_peer_index, m_session_host_peer_index, m_session_id, m_session_host_transition_peer_index;
	long sent, retained, leaves;
	bool established() { return true; }
	bool is_host() { return true; }
	s_local_session_peer *get_local_peer(long index) { return &peers[index]; }
	void send_message_to_all_peers(long, long, long, void *) { sent++; }
	void send_message_to_peer(long, long, long, long, void *) { assert(false); }
	void change_local_state_host_established()
	{
		m_local_state_data = {};
		m_local_state = NONE;
		retained++;
	}
	void initiate_leave_protocol(bool leave) { assert(leave && m_local_state == NONE); leaves++; }
	void begin_handoff(bool leaving, dword eligible)
	{
		m_local_state = _network_session_state_host_handoff;
		m_local_state_data = {};
		m_local_state_data.host_handoff.host_leaving = leaving;
		m_local_state_data.host_handoff.handoff_eligable_peer_mask = eligible;
		m_local_state_data.host_handoff.handoff_peer_index = NONE;
	}
	void handoff_remove_peer_from_consideration(long) { assert(false); }
	void idle_host_handoff();
};
""",
            section(session + ".cpp", "void c_network_session::idle_host_handoff()"),
            r"""
int main()
{
	c_network_session session = {};
	auto &roster = session.m_session_membership;
	auto &handoff = session.m_local_state_data.host_handoff;
	for (auto &peer : roster.peers)
	{
		for (auto &index : peer.user_player_indices)
			index = NONE;
		peer.properties.connectivity.connectivity_mask = MASK(k_network_maximum_machines_per_session);
	}
	roster.peer_count = k_network_maximum_machines_per_session;
	session.begin_handoff(false, MASK(roster.peer_count) & ~FLAG(0));
	roster.peer_count++;
	session.idle_host_handoff();
	assert(!session.sent && !session.retained && !session.leaves);

	roster.peer_count -= 2;
	session.idle_host_handoff();
	assert(session.retained == 1 && !session.leaves && !session.sent);
	session.begin_handoff(true, 0);
	handoff.handoff_peer_index = roster.peer_count;
	session.idle_host_handoff();
	assert(session.retained == 2 && session.leaves == 1 && !session.sent);

	roster.peer_count++;
	session.begin_handoff(false, MASK(roster.peer_count) & ~FLAG(0));
	handoff.handoff_randomize_selection = true;
	session.idle_host_handoff();
	assert(tied == roster.peer_count && session.sent == 1 && handoff.handoff_peer_index == tied - 1);

	session.begin_handoff(false, FLAG(2) | FLAG(5));
	session.idle_host_handoff();
	assert(session.retained == 3 && session.sent == 1 && session.leaves == 1);

	session.begin_handoff(true, FLAG(2) | FLAG(5));
	session.idle_host_handoff();
	assert(handoff.handoff_peer_index == 2 && session.sent == 2);
}
""",
        ))
        for check in ("assert(expression)", "((void)0)"):
            with self.subTest(check=check):
                run_probe(f"#define match_assert(file, line, expression) {check}\n" + source)
