"""Check TU statborg changes and the order of player and team notifications."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUStatborg(unittest.TestCase):
    def test_updates(self):
        header = "game/game_statborg.h"
        game = "game/game_statborg.cpp"
        source = "\n".join((
            r"""
#include <cassert>
#include <cstring>
#include <stdexcept>
#define OPENH2_NATIVE
#define NONE -1
#define FLAG(bit) (1UL<<(bit))
#define PIN(n,l,h) ((n)<(l)?(l):(n)>(h)?(h):(n))
using byte = unsigned char;
using real = float;
enum { k_maximum_multiplayer_players = 16, k_maximum_players = 16, k_multiplayer_team_count = 8 };
""",
            section("memory/data.h", "#define DATUM_INDEX_TO_ABSOLUTE_INDEX(", "\n"),
            section(header, "enum e_statborg_entry", "\n};"),
            section(header, "struct s_game_statborg_player_stats\n", "\n};"),
            section(header, "struct s_game_statborg_team_stats\n", "\n};"),
            section(header, "class c_game_statborg\n", "\n};"),
            section("game/game_results.h", "enum e_game_results_statistic\n", "\n};"),
            section("simulation/game_interface/simulation_game_statborg.h", "enum e_simulation_game_statborg_update", "\n};"),
            section(game, "enum\n{\n\tk_stat_minimum_value", "\n};"),
            r"""
c_game_statborg::c_game_statborg() { std::memset(this, 0, sizeof(*this)); }
static struct player_datum { struct { long team_index; } configuration; } player;
static auto *player_data = &player;
static bool teams = true;
static bool current_game_engine() { return true; }
static bool game_engine_has_teams() { return teams; }
static player_datum *datum_try_and_get_absolute(player_datum *data, long i)
{
	assert(i >= 0 && i < k_maximum_multiplayer_players);
	return i == 15 ? data : nullptr;
}
static long updates, results;
static unsigned long flags[12];
static void simulation_action_game_statborg_update(unsigned long mask)
{
	assert(updates < 12);
	flags[updates++] = mask;
}
static void game_results_statistic_set(long p, long t, e_game_results_statistic s, long value)
{
	assert(s == 0 && value == k_stat_maximum_value);
	assert((!results && p == 15 && t == NONE) || (results == 1 && p == NONE && t == 7));
	results++;
}
""",
            section(game, "static void statborg_check_stat("),
            section(game, "static long statborg_get_team("),
            section(game, "void c_game_statborg::reset_player_stat(", "return m_team_stats[team_index].stats[statistic];\n}"),
            r"""
int main()
{
	c_game_statborg stats;
	long index = 0x1000F;
	long entry = k_statborg_entry_total_stat_count-1;
	stats.player_stat_max_candidate(index, entry, 10, false);
	assert(updates == 1 && flags[0] == FLAG(15));
	updates = 0;
	auto reject = [&](auto change) {
		unsigned char before[sizeof(stats)];
		std::memcpy(before, &stats, sizeof(stats));
		try { change(); assert(false); }
		catch (std::runtime_error const &) {}
		assert(!updates && !results && !std::memcmp(before, &stats, sizeof(stats)));
	};
	player.configuration.team_index = 8;
	reject([&]{ stats.adjust_player_stat(index, entry, 1, 0, true); });
	reject([&]{ stats.player_stat_max_candidate(index, entry, 12, true); });
	reject([&]{ stats.reset_player_stat(NONE, entry); });
	reject([&]{ stats.get_player_stat(16, entry); });
	reject([&]{ stats.get_team_stat(7, entry+1); });
	reject([&]{ stats.reset_team_stat(-1, 0); });
	reject([&]{ stats.team_stat_max_candidate(8, 0, 1); });
	reject([&]{ stats.adjust_team_stat(0, -1, 1, NONE); });
	reject([&]{ stats.adjust_player_stat(index, entry, 1, k_game_results_statistic_count, false); });
	reject([&]{ stats.adjust_team_stat(7, entry, 1, -2); });
	player.configuration.team_index = 7;
	stats.player_stat_max_candidate(index, entry, 12, true);
	stats.adjust_player_stat(index, entry, 30000, 0, true);
	assert(updates == 4 && results == 2);
	assert(flags[0] == FLAG(15) && flags[1] == FLAG(23) && flags[2] == flags[0] && flags[3] == flags[1]);
	assert(stats.get_player_stat(index, entry) == 30000 && stats.get_team_stat(7, entry) == 30000);
	stats.reset_player_stat(index, entry);
	stats.reset_team_stat(7, entry);
	assert(!stats.get_player_stat(index, entry) && !stats.get_team_stat(7, entry));
	player.configuration.team_index = NONE;
	stats.adjust_player_stat(index, 0, 1, NONE, true);
	stats.adjust_player_stat(0, 0, 1, NONE, true);
	teams = false;
	player.configuration.team_index = 7;
	stats.adjust_player_stat(index, 0, 1, NONE, true);
	assert(stats.get_player_stat(index, 0) == 2 && updates == 9 && !stats.get_team_stat(7, 0));
}
""",
        ))
        for checks in ("#define DEBUG\n#define match_assert(f,l,x) assert(x)", "#define match_assert(...) ((void)0)"):
            with self.subTest(checks=checks):
                run_probe(checks + "\n" + source)
