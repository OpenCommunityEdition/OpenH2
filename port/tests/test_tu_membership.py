"""Check TU session membership without a live session."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUMembership(unittest.TestCase):
    def test_update(self):
        membership = "networking/session/network_session_membership.h"
        session = "networking/session/network_session.cpp"
        messages = "networking/messages/network_messages.h"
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
#define MASK(n) (FLAG(n) - 1)
#define SET_BIT(m,i,b) ((m)=(b)?((m)|FLAG(i)):((m)&~FLAG(i)))
#define match_vassert(file, line, expression, ...) match_assert(file, line, expression)
#define csmemset std::memset
#define csmemcmp std::memcmp
#define csmemcpy std::memcpy
typedef unsigned char byte;
typedef unsigned short word;
typedef unsigned long dword;
typedef long e_controller_index, s_transport_secure_address, s_transport_secure_nonce, s_transport_secure_identifier;
struct s_network_session_peer_properties { long value; };
struct s_network_message_membership_update_peer_properties { long value; };
struct s_player_configuration { long value; };
""",
            section("networking/network_constants.h", "enum\n{\n\tk_network_maximum_machines_per_session", "\n};"),
            section("game/players.h", "enum\n{\n\tk_number_of_users", "\n};"),

            section("game/game.h", "struct s_player_identifier\n", "\n};"),
            section(membership, "struct s_network_session_peer\n", "\n};"),
            section(membership, "struct s_network_session_player\n", "\n};"),
            section(membership, "struct s_network_session_membership\n", "\n};"),
            section(membership, "inline bool network_session_membership_players_valid("),
            section(messages, "enum e_network_player_update_type", "\n};"),
            section(messages, "struct s_network_message_membership_update_peer\n", "\n};"),
            section(messages, "struct s_network_message_membership_update_player\n", "\n};"),
            section(messages, "struct s_network_message_membership_update\n", "\n};"),
            r"""
enum { _network_message_membership_update, _session_message_reliable, _network_session_state_host_reestablish };
enum { k_no_controller = NONE };
struct s_local_session_peer
{
	bool peer_valid, is_remote_peer, peer_needs_reestablishment;
	long membership_update_number, parameters_update_number, observer_channel_index;
};
struct s_network_session_player_reservation { bool reservation_filled; };
struct observer
{
	long channels;
	bool observer_channel_connected(long, long) { return true; }
	bool observer_channel_backlogged(long, long, long) { return false; }
	void observer_channel_set_waiting_on_backlog(long, long, long) { assert(false); }
	long observer_channel_request(long, long const *) { return ++channels; }
	long observer_channel_find_by_network_channel(long, long channel) { return channel; }
};
static bool transport_secure_address_compare(long const *a, long const *b) { return *a == *b; }
struct c_network_session
{
	s_network_session_membership m_session_membership, m_session_transmitted_membership;
	s_local_session_peer m_local_peer_state[k_network_maximum_machines_per_session];
	long m_local_peer_index, m_session_host_peer_index, m_local_membership_update_number, m_session_id, m_local_state;
	bool m_session_membership_invalid;
	observer *m_observer;
	long sends, changes, removals;
	s_network_message_membership_update sent;
	bool is_host() const { return m_local_peer_index == m_session_host_peer_index; }
	bool established() const { return m_session_membership.update_number != NONE; }
	bool peer_joining() const { return !established(); }
	bool disconnected() const { return false; }
	long observer_owner() const { return 0; }
	s_local_session_peer *get_local_peer(long i) { return &m_local_peer_state[i]; }
	void verify_membership() { assert(network_session_membership_players_valid(&m_session_membership, m_local_peer_index)); }
	void verify_local_state() {}
	void membership_updated() { changes++; }
	void disconnect() { assert(false); }
	void handle_disconnection() { assert(false); }
	void create_local_peer(long i, bool remote, long channel)
	{
		m_local_peer_state[i] = {true, remote, false, NONE, NONE, channel};
	}
	void disconnect_local_peer(long) { removals++; }
	void send_message_to_peer(long, long, long, long, s_network_message_membership_update const *message)
	{
		sent = *message;
		sends++;
	}
	void build_peer_properties_update(s_network_session_peer_properties const *p, s_network_session_peer_properties const *,
		s_network_message_membership_update_peer_properties *out) const { out->value = p->value; }
	void apply_peer_properties_update(s_network_session_peer_properties *p,
		s_network_message_membership_update_peer_properties const *in) { p->value = in->value; }
	bool find_reservation(s_player_identifier const *, s_network_session_player_reservation **) { return false; }
	s_network_session_player *get_player(long i) { return &m_session_membership.players[i]; }
	long get_player_from_identifier(s_player_identifier const *) const;
	void session_membership_add_player_internal(long, long, long, s_player_identifier const *);
	void session_membership_remove_player_internal(long);
	long get_peer_from_observer_channel(long) const;
	bool channel_is_authoritative(long);
	void check_to_send_membership_update();
	void build_membership_update(s_network_session_membership const *, s_network_session_membership const *,
		s_network_message_membership_update *) const;
	bool handle_membership_update(s_network_message_membership_update const *);
};
""",
            section(session, "static bool membership_peers_valid("),
            section(session, "static bool membership_player_updates_valid("),
            section(session, "static bool membership_update_valid("),
            section(session, "long c_network_session::get_player_from_identifier("),
            section(session, "void c_network_session::session_membership_add_player_internal("),
            section(session, "void c_network_session::session_membership_remove_player_internal("),
            section(session, "long c_network_session::get_peer_from_observer_channel("),
            section(session, "bool c_network_session::channel_is_authoritative("),
            section(session, "void c_network_session::check_to_send_membership_update("),
            section(session, "void c_network_session::build_membership_update("),
            section(session, "bool c_network_session::handle_membership_update("),
            r"""
static void setup(c_network_session &session, observer *channels, long local)
{
	session.m_observer = channels;
	session.m_local_peer_index = local;
	session.m_session_transmitted_membership.update_number = NONE;
	auto &roster = session.m_session_membership;
	roster.peer_count = 2;
	roster.update_number = local == 0 ? 1 : NONE;
	for (long i = 0; i < roster.peer_count; i++)
	{
		roster.peers[i].secure_address = i + 10;
		for (auto &index : roster.peers[i].user_player_indices)
			index = NONE;
		session.create_local_peer(i, i != local, i + 20);
	}
}

static void reject(c_network_session &client, s_network_message_membership_update const &message)
{
	byte before[sizeof(client)];
	memcpy(before, &client, sizeof(client));
	long channels = client.m_observer->channels;
	assert(!client.handle_membership_update(&message));
	assert(!memcmp(before, &client, sizeof(client)) && channels == client.m_observer->channels);
}

static void replace_players()
{
	observer channels = {};
	c_network_session host = {}, client = {};
	setup(host, &channels, 0);
	setup(client, &channels, 1);
	auto &roster = host.m_session_membership;
	roster.peer_count = 4;
	for (long i = 2; i < roster.peer_count; i++)
	{
		roster.peers[i].secure_address = 10 + i;
		for (auto &slot : roster.peers[i].user_player_indices)
			slot = NONE;
		host.create_local_peer(i, true, 20 + i);
	}
	for (long round = 0; round < 2; round++)
	{
		for (long i = 0; i < k_network_maximum_players_per_session; i++)
		{
			s_player_identifier id = {};
			id.identifier[0] = round * k_network_maximum_players_per_session + i + 1;
			if (round)
				host.session_membership_remove_player_internal(i);
			host.session_membership_add_player_internal(i, i / k_number_of_users, i % k_number_of_users, &id);
		}
		host.check_to_send_membership_update();
		assert(host.sends == 3 * (round + 1) && host.sent.incremental_update_number == NONE);
		assert(host.sent.player_update_count == k_network_maximum_players_per_session);
		assert(client.handle_membership_update(&host.sent));
		assert(client.m_session_membership.players[0].player_identifier.identifier[0] == roster.players[0].player_identifier.identifier[0]);
		roster.update_number++;
	}
}

int main()
{
	replace_players();
	observer channels = {};
	c_network_session host = {}, client = {};
	setup(host, &channels, 0);
	setup(client, &channels, 1);
	assert(client.channel_is_authoritative(20) && !client.channel_is_authoritative(21));
	assert(!host.channel_is_authoritative(21));
	s_player_identifier id = {};
	id.identifier[0] = 1;
	host.session_membership_add_player_internal(3, 1, 0, &id);
	auto &roster = host.m_session_membership;
	roster.peers[1].user_player_indices[0] = NONE;
	host.check_to_send_membership_update();
	assert(!host.sends && !host.changes);
	roster.peers[1].user_player_indices[0] = 3;
	host.check_to_send_membership_update();
	assert(host.sends == 1 && host.sent.incremental_update_number == NONE);
	auto trial = host.sent;
	trial.peer_updates[1].peer_address = trial.peer_updates[0].peer_address;
	reject(client, trial);
	trial = host.sent;
	trial.peer_updates[1].new_peer_index = 0;
	reject(client, trial);
	trial = host.sent;
	trial.player_updates[0].peer_user_index = k_number_of_users;
	reject(client, trial);
	assert(client.handle_membership_update(&host.sent));
	assert(client.changes == 1 && client.m_session_membership.peers[1].user_player_indices[0] == 3);

	roster.update_number++;
	host.session_membership_remove_player_internal(3);
	id.identifier[0] = 2;
	host.session_membership_add_player_internal(3, 1, 1, &id);
	host.check_to_send_membership_update();
	assert(host.sends == 2 && host.sent.incremental_update_number == 1);
	trial = host.sent;
	trial.leader_updated = true;
	trial.leader_peer_index = roster.peer_count;
	reject(client, trial);
	trial = host.sent;
	trial.player_updates[0].player_index = 2;
	reject(client, trial);
	assert(client.handle_membership_update(&host.sent));
	assert(client.m_session_membership.players[3].peer_user_index == 1);
	assert(client.m_session_membership.peers[1].user_player_indices[0] == NONE);

	auto reordered = roster;
	reordered.update_number++;
	reordered.peers[0] = roster.peers[1];
	reordered.peers[1] = roster.peers[0];
	reordered.players[3].peer_index = 0;
	reordered.leader_peer_index = 1;
	host.build_membership_update(&reordered, &roster, &trial);
	auto conflict = trial;
	conflict.peer_updates[1].old_peer_index = conflict.peer_updates[0].old_peer_index;
	reject(client, conflict);
	assert(client.handle_membership_update(&trial));
	assert(client.m_local_peer_index == 0 && client.m_session_host_peer_index == 1);
	assert(client.m_session_membership.players[3].peer_index == 0);
	assert(client.channel_is_authoritative(20));
	reject(client, trial);
}
""",
        ))
        for check in ("assert(expression)", "((void)0)"):
            with self.subTest(check=check):
                run_probe(f"#define match_assert(file, line, expression) {check}\n" + source)
