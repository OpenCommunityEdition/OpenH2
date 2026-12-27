"""Compare TU built-in ranking, hoppers and candidate ordering on desktop x86."""

import hashlib
import re
import struct
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


# Digests of the pinned executable's initialized records, without UI tags.
LEADERBOARD = "a7e3b5429cd08e442f537d26133fb927982af50ff464705de59e7a4efc9841d5"
HOPPERS = "62a2b8332ba5b43c8ddc6208a850af30be3e111dbab702e8de12f774e632f753"
PLAYLISTS = "40903a03c25138d547d988665ec89508771d06b11fca04f29252a85967bc14b5"
COUNTS = (14, 24, 6, 12, 24, 12, 24) + (0,) * 9
# Desirability, default QoS complete, median ping, skill gap, players needed.
CANDIDATES = (
    (151, 1, 300, 4, 4), (150, 1, 50, 2, 2), (150, 1, 75, 1, 1),
    (150, 1, 75, 2, 1), (150, 1, 75, 2, 2), (150, 0, 90, 0, 1),
)
THRESHOLDS = [*range(0, 1300, 100), 1400, 1600, 1800, *range(2000, 10251, 250)]
GAP_ADJUSTMENT = [0, 8, 15, 21, 26, 30, 34, 37, 40, 42, 44, 46, 47, 48, 49, 50]
LOSS = [0, 2, 5, 7, 10, 15, 20, 27, 35, 40, 45, 50, 55, 57, 60, 62, 65, 67,
        70, 72, 75, 77, 80, 82, 85, 87, 90, 92, 95, 97] + [100] * 20
WIN = [100] * 41 + [95, 90, 85, 80, 70, 65, 60, 55, 50]


def levels():
    for skill, xp in enumerate(THRESHOLDS):
        yield (0, xp), skill
        if skill:
            yield (0, xp - 1), skill - 1
            midpoint = (xp + THRESHOLDS[skill - 1]) // 2
            for offset in (-1, 0, 1):
                yield (skill, midpoint + offset), skill if offset > 0 else skill - 1


def deltas():
    for skill in range(50):
        for opponent in range(50):
            adjustment = GAP_ADJUSTMENT[min(15, abs(skill - opponent))]
            if skill > opponent:
                adjustment = -adjustment
            # Xbox integer division truncates towards zero, including losses.
            yield (0, skill, 1, opponent), (100 + adjustment) * WIN[skill] // 100
            yield (1, skill, 1, opponent), 0
            yield (2, skill, 1, opponent), -((100 - adjustment) * LOSS[skill] // 100)


def order():
    for i, a in enumerate(CANDIDATES):
        for j, b in enumerate(CANDIDATES):
            # TU consults only the first candidate's completion flag.
            left = (-a[0], a[2] if a[1] else 0, *a[3:])
            right = (-b[0], b[2] if a[1] else 0, *b[3:])
            yield (i, j), left > right


def probe_source():
    leaderboard = "networking/logic/network_leaderboard.cpp"
    playlist = "game/multiplayer_game_hopper.cpp"
    types = "game/multiplayer_game_hopper.h"
    hopper = "game/multiplayer_game_hopper_file.cpp"
    build = section(hopper, "void c_hopper_configuration::build(e_network_game_hopper")
    strings = re.findall(r"string_id \w+ = (_string_id_\w+);", build)
    return "\n".join((
        r"""
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define match_assert(file, line, condition) assert(condition)
#define match_unreachable(file, line) assert(false)
#define NUMBEROF(a) (sizeof(a) / sizeof(*(a)))
#define NONE (-1)
#define csmemset memset
#define PIN(x, a, b) ((x) < (a) ? (a) : (x) > (b) ? (b) : (x))
typedef unsigned char byte;
typedef char utf8;
typedef int e_bungienet_user;
// TU names only the sentinel and count. The switch uses numeric slots.
typedef int e_network_game_hopper;
struct s_leaderboard_identifier { long value; };
static_assert(sizeof(long) == 4 && sizeof(void *) == 4);
""",
        section("game/game.h", "enum\n{\n\tk_maximum_player_skill_level", "\n};"),
        section("networking/network_configuration.h", "struct s_logic_leaderboard_configuration\n", "\n};"),
        r"""
struct s_logic_configuration { s_logic_leaderboard_configuration leaderboard; };
static struct { s_logic_configuration logic; } g_network_configuration;
static_assert(sizeof(s_logic_leaderboard_configuration) == 2316);
""",
        section(leaderboard, "static long network_leaderboard_calculate_experience_delta(\n"),
        section(leaderboard, "long network_leaderboard_calculate_skill_level(\n"),
        section("game/game.h", "enum\n{\n\tk_maximum_players =", "\n};"),
        section("cseries/cseries.h", "enum e_language\n", "\n};"),
        "enum { " + section(types, "k_network_game_hopper_count =", "\n") + " };",
        section(types, "enum\n{\n\tk_maximum_hoppers", "k_hopper_status_count\n};"),
        "enum string_id { " + ", ".join(strings) + " };",
        section(types, "struct s_ffa_hopper_configuration\n", "\n};\n\n/* ---------- prototypes */"),
        section(hopper, "enum\n{\n\tk_hopper_timeout_never", "\n};"),
        # Keep the original assignments and validation. No UI strings exist in this fixture.
        section(hopper, "bool c_hopper_configuration::is_valid", "long give_up_timeout_msec)\n{"),
        section(hopper, "m_hopper_type = hopper_type;", "m_leaderboard_identifier = leaderboard_identifier;"),
        section(hopper, "char *maximum_match_skill_levels =", "long unicode_string_list_index = NONE;"),
        section(hopper, "csmemset(this, 0, sizeof(c_hopper_configuration));"),
        section("saved_games/game_variant.h", "enum e_built_in_game_variant\n", "\n};"),
        section(playlist, "enum\n{\n\t_map_id_cyclotron", "\n};"),
        section(playlist, "struct s_default_playlist_entry\n", "\n};"),
        section(playlist, "static s_default_playlist_entry const k_free_for_all_playlist_entries",
                "/* ---------- public code */"),
        # Observe the original table selection before building game variants.
        "static void print_playlist(long hopper) {",
        section(playlist, "s_default_playlist_entry const *default_playlist = NULL;", "long default_playlist_count = 0;"),
        section(playlist, "if (hopper == 2)\n\t{\n\t\tdefault_playlist =",
                "default_playlist_count = NUMBEROF(k_team_slayer_playlist_entries);\n\t}"),
        r"""
	for (long i = 0; i < default_playlist_count; i++)
	{
		auto const &entry = default_playlist[i];
		printf("%ld %ld %ld %d\n", hopper, entry.map_id, entry.preference, entry.built_in_game_variant);
	}
}
""",
        section("networking/transport/transport_qos.h", "enum e_transport_qos_type\n", "\n};"),
        r"""
static_assert(sizeof(c_hopper_configuration) == 0x614);
struct s_available_matchmaking_session
{
	long desirability;
	bool qos_completed[k_transport_qos_type_count];
	struct { long ping_msec_median; } qos_result;
	long skill_level_difference;
	struct { long player_space_needed; } status_data;
};
static s_available_matchmaking_session const candidates[] = {
""",
        *(f"\t{{ {d}, {{ {q} }}, {{ {p} }}, {gap}, {{ {needed} }} }}," for d, q, p, gap, needed in CANDIDATES),
        "};",
        section("networking/logic/logic_matchmaking_seeker.cpp",
                "static bool compare_available_matchmaking_sessions(void const *a, void const *b, void const *context)\n{"),
        r"""
static void print_record(void const *data, long size)
{
	byte const *record = (byte const *)data;
	for (long i = 0; i < size; i++)
		printf("%02x", (unsigned)record[i]);
	puts("");
}

int main()
{
	s_logic_configuration *logic_configuration = &g_network_configuration.logic;
""",
        section("networking/network_configuration.cpp", "s_logic_leaderboard_configuration *leaderboard_configuration =",
                "leaderboard_configuration->minimum_experience_delta = -200;"),
        r"""
	print_record(leaderboard_configuration, sizeof(*leaderboard_configuration));
	c_hopper_configuration hoppers[k_network_game_hopper_count];
	for (long i = 0; i < k_network_game_hopper_count; i++)
		hoppers[i].build(i);
	print_record(hoppers, sizeof(hoppers));
	for (long i = 0; i < k_network_game_hopper_count; i++)
	{
		bool valid = hoppers[i].is_valid();
		assert(valid == (i < 7));
		if (valid)
			print_playlist(i);
	}
	static long const levels[][2] = {
""",
        *(f"\t\t{{ {skill}, {xp} }}," for (skill, xp), _ in levels()),
        r"""
	};
	for (auto const &level : levels)
		printf("%ld\n", network_leaderboard_calculate_skill_level(level[0], level[1]));
	for (long skill = 0; skill < 50; skill++)
		for (long opponent = 0; opponent < 50; opponent++)
			for (long standing = 0; standing < 3; standing++)
				printf("%ld\n", network_leaderboard_calculate_experience_delta(standing, skill, 1, opponent));
	for (auto const &a : candidates)
		for (auto const &b : candidates)
			printf("%d\n", compare_available_matchmaking_sessions(&a, &b, NULL));
	return 0;
}
"""))


class TUMatchmaking(unittest.TestCase):
    def test_defaults(self):
        lines = iter(run_probe(probe_source()).splitlines())
        for digest in (LEADERBOARD, HOPPERS):
            self.assertEqual(hashlib.sha256(bytes.fromhex(next(lines))).hexdigest(), digest)
        playlists = hashlib.sha256()
        for slot, count in enumerate(COUNTS):
            for _ in range(count):
                hopper, map_id, preference, variant = map(int, next(lines).split())
                self.assertEqual(hopper, slot)
                playlists.update(struct.pack("<4I", slot, map_id, preference, variant))
        self.assertEqual(playlists.hexdigest(), PLAYLISTS)
        results = map(int, lines)
        for cases in (levels, deltas, order):
            for case, expected in cases():
                self.assertEqual(next(results), expected, f"{cases.__name__} {case}")
        self.assertIsNone(next(results, None))
