"""Check TU session roster handling without a live session."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUSessionRoster(unittest.TestCase):
    def test_roster(self):
        membership = "networking/session/network_session_membership.h"
        logic = "networking/logic/"
        interface = logic + "network_session_interface.cpp"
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
#define MAX(a,b) ((a)>(b)?(a):(b))
#define MIN(a,b) ((a)<(b)?(a):(b))
#define PIN(a,b,c) MIN(MAX(a,b),c)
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
            section(membership, "struct s_network_session_peer_connectivity\n", "\n};"),
            section(interface, "enum\n{\n\tk_network_latency_minimum_msec", "\n};"),
            r"""
struct s_network_session_remote_session_join_data { long platform, session_id, session_key, host_secure_address; };
enum { _network_session_class_xbox_live };
static s_network_session_membership roster;
static long joins, samples;
static s_player_identifier identifiers[k_number_of_users];
static bool present[k_number_of_users];

static bool network_session_interface_get_local_user_identifier(long user, s_player_identifier *id)
{
	assert(user >= 0 && user < k_number_of_users);
	*id = identifiers[user];
	return present[user];
}

struct c_network_session
{
	bool established() { return true; }
	long get_connection_identifier() { return 0; }
	long session_index() { return 0; }
	long session_type() { return 0; }
	bool leaving_session() { return false; }
	bool is_host() { return false; }
	bool is_leader() { return false; }
	long get_language() { return 0; }
	void leader_request_parameters_set_language(long) { assert(false); }
	bool disconnected() { return true; }
	void disconnect() { assert(false); }
	long observer_owner() { return 0; }
	long get_peer_observer_channel(long peer) { return peer; }
	long const *get_session_id() { static long id = 7; return &id; }
	bool get_remote_session_join_data(s_network_session_remote_session_join_data *data) { *data = {}; return true; }
	s_network_session_membership *get_session_membership(long *local, long *) { *local = 0; return &roster; }
	bool join_remote_session(long, long, long *, long *, long *, long count, s_player_identifier *ids,
		long *skills, long *experience, bool, long, long *nonce, void *)
	{
		assert(*nonce == 7 && count == k_number_of_users);
		for (long i = 0; i < count; i++)
			assert(ids[i].identifier[0] == count - i && skills[i] == NONE && experience[i] == NONE);
		joins++;
		return true;
	}
};

struct c_life_cycle_state_manager
{
	c_network_session group, squad;
	c_network_session *get_group_session() { return &group; }
	c_network_session *get_active_squad_session() { return &squad; }
};

struct c_life_cycle_state_handler_matchmaking
{
	c_life_cycle_state_manager manager;
	c_life_cycle_state_manager *get_manager() { return &manager; }
	void check_join_remote_group();
};

struct s_transport_qos_result { long ping_msec_median; };
struct c_network_observer
{
	bool observer_channel_connected(long, long) { return true; }
	bool observer_channel_get_qos_result(long, long channel, s_transport_qos_result *qos)
	{
		qos->ping_msec_median = 100 + channel;
		return true;
	}
};

static void network_life_cycle_get_observer(c_network_observer **out)
{
	static c_network_observer observer;
	*out = &observer;
}

static long network_bandwidth_compute_average(long count, long *values)
{
	samples = count;
	long sum = 0;
	for (long i = 0; i < count; ++i)
		sum += values[i];
	return sum / count;
}
""",
            section(logic + "life_cycle/life_cycle_handler_matchmaking.cpp",
                    "void c_life_cycle_state_handler_matchmaking::check_join_remote_group()"),
            section(interface, "static void network_session_calculate_peer_connectivity(\n"),
            section(interface, "enum e_network_session_interface_user_state", "\n};"),
            r"""
static long publications;
static s_network_session_peer_connectivity connectivity;
static struct { long session_connection_identifier[1]; } session_interface_globals;
typedef long e_network_session_type, e_language;
enum { _network_session_type_squad };
static long get_current_language() { return 0; }
static long network_session_interface_get_local_user_state(c_network_session *, long)
{
	return _network_session_interface_user_state_ready;
}
static void network_session_update_peer_properties(c_network_session *session, s_network_session_peer const *)
{
	network_session_calculate_peer_connectivity(session, &connectivity);
	publications++;
}
#define network_session_interface_reset(...) assert(false)
#define network_session_update_user_addition(...) assert(false)
#define network_session_update_user_properties(...) assert(false)
#define network_session_update_user_removal(...) assert(false)
#define network_session_check_properties(...) assert(false)
#define match_unreachable(...) assert(false)
""",
            section(interface, "void network_session_update_properties(\n"),
            r"""
int main()
{
	for (auto &peer : roster.peers)
		for (auto &index : peer.user_player_indices)
			index = NONE;
	roster.peer_count = 1;
	auto &peer = roster.peers[0];
	assert(network_session_membership_players_valid(&roster, 0));
	assert(!network_session_membership_players_valid(&roster, 1));
	c_life_cycle_state_handler_matchmaking handler;
	handler.check_join_remote_group();
	assert(!joins);

	for (long user = 0; user < k_number_of_users; user++)
	{
		present[user] = true;
		identifiers[user].identifier[0] = user + 1;
		long index = k_maximum_players - 1 - user;
		peer.user_player_indices[user] = index;
		peer.player_count++;
		roster.player_count++;
		roster.player_valid_flags |= FLAG(index);
		roster.players[index].peer_user_index = user;
		roster.players[index].player_identifier = identifiers[user];
	}
	handler.check_join_remote_group();
	assert(joins == 1);
	present[1] = false;
	handler.check_join_remote_group();
	present[1] = true;
	identifiers[1].identifier[1]++;
	handler.check_join_remote_group();
	identifiers[1].identifier[1]--;
	roster.player_valid_flags |= FLAG(0);
	handler.check_join_remote_group();
	roster.player_valid_flags &= ~FLAG(0);
	peer.user_player_indices[1] = k_maximum_players;
	handler.check_join_remote_group();
	peer.user_player_indices[1] = peer.user_player_indices[0];
	handler.check_join_remote_group();
	peer.user_player_indices[1] = k_maximum_players - 2;
	peer.player_count--;
	handler.check_join_remote_group();
	peer.player_count++;
	roster.player_count--;
	handler.check_join_remote_group();
	roster.player_count++;
	roster.players[k_maximum_players - 1].peer_index = 1;
	handler.check_join_remote_group();
	roster.players[k_maximum_players - 1].peer_index = 0;
	assert(joins == 1);
	handler.check_join_remote_group();
	assert(joins == 2);

	auto *session = handler.manager.get_active_squad_session();
	roster.peer_count = k_network_maximum_machines_per_session + 1;
	assert(!network_session_membership_players_valid(&roster, 0));
	network_session_update_properties(session);
	assert(!publications);
	roster.peer_count--;
	assert(network_session_membership_players_valid(&roster, 0));
	network_session_update_properties(session);
	assert(samples == roster.peer_count - 1 && connectivity.latency_estimate_msec == 108);
	roster.peer_count = 1;
	network_session_update_properties(session);
	assert(connectivity.connectivity_mask == 1 && !connectivity.latency_estimate_msec);
	roster.peer_count = 2;
	network_session_update_properties(session);
	assert(publications == 3 && samples == 1 && connectivity.connectivity_mask == 3 && connectivity.latency_estimate_msec == 101);
}
""",
        ))
        for check in ("assert(expression)", "((void)0)"):
            with self.subTest(check=check):
                run_probe(f"#define match_assert(file, line, expression) {check}\n" + source)
