"""Build the sep27 defaults and replay client decisions on x86 without an SDK."""

import re
import struct
import sys
from pathlib import Path
from typing import NamedTuple

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, sep27_section as section


# Desirability, default QoS complete, median ping, skill gap, spaces needed.
# The comparator tests only the first operand's QoS flag.
CANDIDATES = (
	(151, 1, 300, 4, 4),
	(150, 1, 50, 2, 2),
	(150, 1, 75, 1, 1),
	(150, 1, 75, 2, 1),
	(150, 1, 75, 2, 2),
	(150, 0, 90, 0, 1),
)


def check_order(values):
	for i, a in enumerate(CANDIDATES):
		for j, b in enumerate(CANDIDATES):
			after = (-a[0], a[2] if a[1] else 0, *a[3:]) > (-b[0], b[2] if a[1] else 0, *b[3:])
			if next(values) != after:
				raise ValueError(f"client comparison differs for candidates {i}, {j}")


class Hopper(NamedTuple):
	board: int
	ranked: int
	clan_based: int
	minimum_players: int
	maximum_players: int
	minimum_squad: int
	maximum_squad: int
	start_ms: int
	give_up_ms: int


def probe():
	config = "networking/network_configuration.cpp"
	header = "networking/network_configuration.h"
	hopper = "game/multiplayer_game_hopper_file.cpp"
	types = "game/multiplayer_game_hopper.h"
	composition = "networking/session/network_session.cpp"
	seeker = "networking/logic/logic_matchmaking_seeker.cpp"
	leaderboard = "networking/logic/network_leaderboard.cpp"
	build = section(hopper, "void c_hopper_configuration::build(e_network_game_hopper", "\n}")
	# Localised strings require tag data. Use the no-UI path and discard string IDs.
	strings = re.findall(r"string_id \w+ = (_string_id_\w+);", build)
	return "\n".join([
		r"""
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define match_assert(file, line, condition) assert(condition)
#define match_unreachable(file, line) abort()
#define NUMBEROF(a) (sizeof(a) / sizeof(*(a)))
#define NONE (-1)
#define csmemset memset
#define MAX(a,b) ((a) > (b) ? (a) : (b))
#define MIN(a,b) ((a) < (b) ? (a) : (b))
#define PIN(a,b,c) ((a) < (b) ? (b) : (a) > (c) ? (c) : (a))
typedef unsigned char byte;
typedef char utf8;
typedef float real;
typedef int e_bungienet_user;
// The header names only the sentinel and count. The builder switches on numeric slots.
typedef int e_network_game_hopper;
struct s_leaderboard_identifier { long value; };
static_assert(sizeof(long) == 4 && sizeof(void *) == 4);
""",
        "enum string_id { " + ", ".join(strings) + " };",
        section("game/game.h", "enum\n{\n\tk_maximum_players =", "\n};"),
        section("game/game.h", "enum\n{\n\tk_maximum_player_skill_level", "\n};"),
        section("cseries/cseries.h", "enum e_language\n", "\n};"),
        section(header, "enum\n{\n\tk_ping_interval_count", "\n};"),
        section(header, "struct s_life_cycle_handler_matchmaking_configuration\n", "\n};"),
        section(header, "struct s_logic_matchmaking_seeker_configuration\n", "\n};"),
        section(header, "struct s_logic_leaderboard_configuration\n", "\n};"),
        "enum { " + section(types, "k_network_game_hopper_count =", "\n") + " };",
        section(types, "enum\n{\n\tk_maximum_hoppers", "k_hopper_status_count\n};"),
        section(types, "struct s_ffa_hopper_configuration\n", "\n};\n\n/* ---------- prototypes */"),
        section(hopper, "enum\n{\n\tk_hopper_timeout_never", "\n};"),
        section(hopper, "long c_hopper_configuration::get_maximum_match_skill_level",
                "return minimum_match_skill_level;\n}"),
        section(hopper, "long c_hopper_configuration::get_minimum_squad_size",
                "long c_hopper_configuration::get_minimum_team_size").rsplit("\n", 1)[0],
        section(hopper, "bool c_hopper_configuration::is_ranked", "\n}"),
        section(hopper, "bool c_hopper_configuration::is_clan_based", "\n}"),
        section(hopper, "bool c_hopper_configuration::is_valid", "long give_up_timeout_msec)\n{"),
        section(hopper, "m_hopper_type = hopper_type;", "m_leaderboard_identifier = leaderboard_identifier;"),
        section(hopper, "for (long skill_level = 0; skill_level <= 5;", "match_assert(THIS_FILE, 1039, is_valid());\n}"),
        build,
        """
static c_hopper_configuration hoppers[7];
static c_hopper_configuration const *multiplayer_game_hoppers_get_hopper_configuration(e_network_game_hopper index)
{
	return &hoppers[index];
}
struct c_network_matchmaking_composition
{
	long m_squad_count, m_player_count, m_player_squad_indices[3], m_player_skill_levels[3];
	long get_squad_maximum_skill_level(long) const;
	long get_player_adjusted_skill_level(long, e_network_game_hopper) const;
};
""",
        section(composition, "long c_network_matchmaking_composition::get_squad_maximum_skill_level", "\n}"),
        section(composition, "long c_network_matchmaking_composition::get_player_adjusted_skill_level", "\n}"),
        """
struct s_logic_configuration
{
	s_logic_matchmaking_seeker_configuration seeker;
	s_logic_leaderboard_configuration leaderboard;
};
static struct
{
	struct { long good_host_upstream_bandwidth_bps, good_host_downstream_bandwidth_bps; } bandwidth;
	s_logic_configuration logic;
} g_network_configuration;
""",
        section(leaderboard, "static long network_leaderboard_calculate_experience_delta(\n", "\n}"),
        section(seeker, "enum\n{\n\tk_maximum_available_sessions", "\n};"),
        """
static bool expand(long m_total_sessions_searched, long m_search_session_count,
				   long &m_skill_level_tolerance, long m_maximum_skill_level_tolerance,
				   bool m_hopper_is_ranked)
{
""",
        section(seeker, "bool search_again = false;", "if (!search_again)").rsplit("\n", 1)[0],
        """
	return search_again;
}

static real interpolate_linear(real a, real b, real t) { return a + (b - a) * t; }

static void check_query(long m_skill_level_tolerance, long low, long high, long score)
{
	long m_squad_adjusted_minimum_skill_level = 19, m_squad_maximum_skill_level = 20;
	long m_squad_minimum_match_skill_level = 14, m_squad_maximum_match_skill_level = 26;
	long m_maximum_skill_level_tolerance = 6;
	bool m_query_minimum_skill_valid, m_query_maximum_skill_valid;
	long m_query_minimum_skill_level = NONE, m_query_maximum_skill_level = NONE;
	long m_minimum_suitable_desirability;
""",
        section(seeker, "if (m_skill_level_tolerance != NONE)\n\t{",
                "m_minimum_suitable_desirability = g_network_configuration.logic.seeker.final_minimum_suitable_desirability;"),
        """
	}
	assert(m_query_minimum_skill_valid == (low != NONE));
	assert(m_query_maximum_skill_valid == (high != NONE));
	assert(m_query_minimum_skill_level == low && m_query_maximum_skill_level == high);
	assert(m_minimum_suitable_desirability == score);
}

enum { _transport_qos_type_default = 0 };
struct s_available_matchmaking_session
{
	long skill_level_difference, desirability, wait_time;
	bool status_data_valid, qos_completed[1];
	struct { long best_host_estimated_downstream_bandwidth, best_host_estimated_upstream_bandwidth,
				  language, player_space_needed; } status_data;
	struct { long ping_msec_median; } qos_result;
};
""",
        section(seeker, "static bool compare_available_matchmaking_sessions(void const *a, void const *b,"
                " void const *context)\n{", "\n}"),
        """
static long desirability(long average_skill_level, long squad_players_needed, long adjusted_wait_time,
						 long ping, long bandwidth, long language)
{
	s_available_matchmaking_session candidate = {};
	auto *available_session = &candidate;
	candidate.status_data_valid = true;
	candidate.status_data = {bandwidth, bandwidth, language, squad_players_needed};
	candidate.qos_completed[0] = ping >= 0;
	candidate.qos_result.ping_msec_median = ping;
	long m_squad_average_skill_level = 20, m_squad_player_count = 2, m_squad_language = _language_english;
	long m_squad_best_host_downstream_bps = 262144, m_squad_best_host_upstream_bps = 262144;
""",
        section(seeker, "available_session->skill_level_difference = abs(",
                "available_session->desirability += interval_bonus;"),
        """
	}
	return candidate.desirability;
}

struct c_game_teams
{
	long players, skill, pairwise;
	long get_player_count_imbalance() const { return players; }
	long get_skill_level_imbalance() const { return skill; }
	long get_pairwise_total_skill_imbalance() const { return pairwise; }
};

static bool improve(c_game_teams m_teams, c_game_teams test_teams)
{
	bool m_improved_teams_valid = false;
	c_game_teams m_improved_teams = {};
""",
        section("networking/network_team_picker.cpp", "bool better = false;",
                "m_improved_teams = test_teams;"),
        """
	}
	return m_improved_teams_valid;
}

// Supply the draw and map availability independently of the RNG and game data.
#ifndef _MSC_VER
#define __int64 long long
#endif
#define SET_FLAG(mask, index, value) ((mask) |= 1ULL << (index))
#define NETWORK_EVENT(level, message) ((void)0)
#define _random_range(seed, context, file, line, low, high) (assert(draw >= (low) && draw < (high)), draw)
static bool multiplayer_game_hopper_file_map_exists(long map_id) { return map_id != NONE; }

static long select_entry(long draw, bool missing)
{
	struct { long number_of_entries; struct { long map_id, preference; } entry[3]; }
		playlist = {3, {{missing ? NONE : 0, 0}, {NONE, 500}, {missing ? NONE : 2, 2000}}};
	long playlist_index = NONE;
""",
        section("game/multiplayer_game_hopper.cpp", "long preference_total = 0;",
                "match_assert(THIS_FILE, 320, playlist_index!=NONE);"),
        """
	}
	return playlist_index;
}

template<typename T> void dump(T const &value)
{
	for (size_t i = 0; i < sizeof(value); i++)
		printf("%02x", ((byte const *)&value)[i]);
	puts("");
}

int main()
{
	auto *bandwidth_configuration = &g_network_configuration.bandwidth;
	s_life_cycle_handler_matchmaking_configuration matchmaking = {};
	auto *matchmaking_configuration = &matchmaking;
	auto *logic_configuration = &g_network_configuration.logic;
""",
        section(config, "bandwidth_configuration->good_host_upstream_bandwidth_bps =",
                "bandwidth_configuration->good_host_downstream_bandwidth_bps = 0x40000;"),
        section(config, "matchmaking_configuration->waiting_timeout_msec =",
                "matchmaking_configuration->strict_nat_search_limit = 5;"),
        section(config, "s_logic_matchmaking_seeker_configuration *seeker_configuration",
                "seeker_configuration->default_qos_refresh_interval_msec = 20000;"),
        section(config, "long experience_position;", "leaderboard_configuration->minimum_experience_delta = -200;"),
        r"""
	dump(g_network_configuration.bandwidth);
	dump(matchmaking);
	dump(*seeker_configuration);
	dump(*leaderboard_configuration);
	printf("%d\n", k_maximum_available_sessions);
	for (long i = 0; i < 7; i++)
	{
		auto &h = hoppers[i];
		h.build(i);
		assert(h.is_valid());
		dump(h);
		printf("%ld %ld %ld %ld %d %d\n", h.get_minimum_player_count(), h.get_maximum_player_count(),
			   h.get_minimum_squad_size(), h.get_maximum_squad_size(), h.is_ranked(), h.is_clan_based());
	}

	c_network_matchmaking_composition party = {2, 3, {0, 0, 1}, {0, 20, 49}};
	e_network_game_hopper ffa = 0;
	e_network_game_hopper small_team = 1;
	assert(party.get_player_adjusted_skill_level(0, ffa) == 0);
	assert(party.get_player_adjusted_skill_level(0, small_team) == 14);
	assert(party.get_player_adjusted_skill_level(1, small_team) == 20);
	party.m_player_skill_levels[0] = NONE;
	assert(party.get_player_adjusted_skill_level(0, small_team) == NONE);

	long tolerance = 0;
	assert(expand(0, 0, tolerance, 1, true) && tolerance == 1);
	assert(!expand(0, 0, tolerance, 1, true));
	assert(expand(0, 0, tolerance, 1, false) && tolerance == NONE);
	assert(!expand(0, 49, tolerance, 1, false));
	assert(expand(99, 50, tolerance, 1, false));
	assert(!expand(100, 50, tolerance, 1, false));
	check_query(0, 19, 20, 200);
	check_query(3, 16, 23, 150);
	check_query(6, 14, 26, 100);
	check_query(NONE, NONE, NONE, 100);

	assert(desirability(20, 2, 0, -1, 262144, 0) == 150);
	assert(desirability(24, 3, 0, -1, 262144, 0) == 40);
	assert(desirability(25, 3, 0, -1, 262144, 0) == 0);
	assert(desirability(20, 2, 181, 150, 262143, 2) == 625);
	assert(desirability(20, 2, -1, 999, 262144, 1) == -150);

	const long cases[][5] = {
""",
        ",\n".join("{" + ", ".join(map(str, row)) + "}" for row in CANDIDATES),
        r"""
	};
	s_available_matchmaking_session sessions[NUMBEROF(cases)] = {};
	for (long i = 0; i < NUMBEROF(cases); i++)
	{
		sessions[i].desirability = cases[i][0];
		sessions[i].qos_completed[0] = cases[i][1];
		sessions[i].qos_result.ping_msec_median = cases[i][2];
		sessions[i].skill_level_difference = cases[i][3];
		sessions[i].status_data.player_space_needed = cases[i][4];
	}
	for (auto const &a : sessions)
		for (auto const &b : sessions)
			printf("%d\n", compare_available_matchmaking_sessions(&a, &b, NULL));

	assert(improve({2, 0, 0}, {0, 9, 9}));
	assert(!improve({0, 9, 9}, {2, 0, 0}));
	assert(improve({0, 2, 0}, {0, 1, 2}));
	assert(!improve({0, 3, 0}, {0, 0, 7}));
	assert(select_entry(1, false) == 0);
	assert(select_entry(2, false) == 2);
	assert(select_entry(1001, false) == 2);
	assert(select_entry(1, true) == NONE);

	long expected[] = {100, 33, -33, -100};
	for (long standing = 0; standing < 4; standing++)
	{
		long experience_delta = 0, opponent_count = 0, player_experience = 8000;
		for (long opponent = 0; opponent < 4; opponent++)
		{
			if (opponent == standing)
				continue;
			experience_delta += network_leaderboard_calculate_experience_delta(standing, 20, opponent, 20);
			opponent_count++;
		}
""",
        section(leaderboard, "if (opponent_count > 0)", "experience_delta = k_maximum_player_experience - player_experience;"),
        """
		}
		assert(experience_delta == expected[standing]);
	}
}
"""])


def defaults():
    lines = iter(run_probe(probe()).splitlines())
    blocks = {name: bytes.fromhex(next(lines)) for name in ("bandwidth", "matchmaking", "seeker", "leaderboard")}
    limit = int(next(lines))
    hoppers = []
    for i in range(7):
        data = blocks[f"hopper {i}"] = bytes.fromhex(next(lines))
        minimum, maximum, small, large, ranked, clan_based = map(int, next(lines).split())
        board, = struct.unpack_from("<i", data, 8)
        give_up, start = struct.unpack_from("<ii", data, 0x59C)
        hoppers.append(Hopper(board, ranked, clan_based, minimum, maximum, small, large, start, give_up))
    check_order(map(int, lines))
    return blocks, limit, hoppers
