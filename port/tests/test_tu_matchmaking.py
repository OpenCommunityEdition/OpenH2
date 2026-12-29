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
ENTRIES = "13dc4f8c5597f3346d636355d348e502a02c8599e44a7b64fbce484bd19470ff"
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


# Seed, test index and missing map ID (0 means no maps available).
# The first 130 seeds cover every weighted interval in all seven lists.
DRAWS = [(seed, -1, -1) for seed in range(0, 2600, 20)] + [
    (0, 0, -1), (0, 100, -1), (0, 0, 10), (0, -1, 0),
]
# First three entries of slot 0 with map 50 unavailable.
LIMITS = [(seed, -1, 50) for seed in (1972, 1974, 1969)]
WEIGHTS = (0, 500, 2000)


def picks(entries, cases):
    visited = set()
    for seed, override, missing in cases:
        # Keep the list short enough to enumerate individual tickets in order.
        tickets = []
        for index, (map_id, preference) in enumerate(entries):
            if missing and map_id != missing:
                tickets.extend([index] * min(1000, max(1, preference)))
        if not tickets:
            yield -1, seed
        elif override in tickets:
            yield override, seed
        else:
            seed = (1664525 * seed + 1013904223) & 0xFFFFFFFF
            index = tickets[((seed >> 16) * len(tickets)) >> 16]
            visited.add(index)
            yield index, seed
    if cases is DRAWS and len(visited) != len(entries):
        raise ValueError("incomplete TU playlist draw coverage")


def scores():
    # Offsets within the pinned TU result prefix. No live player records.
    data = bytearray(0xDC4 + 16 * 24)
    data[1] = 1  # finalized
    data[4] = 1  # team hopper

    def player(index, team, standing, skill=20, xp=3000, *, guest=0, hopper=1):
        base = 0x384 + index * 164
        data[base] = 1
        data[base + 10] = guest
        struct.pack_into("<b7xih2xib", data, base + 0x8C, team, hopper, skill, xp, standing)

    def team(index, standing, skill=20, xp=3000):
        struct.pack_into("<Bb2xh2xi", data, 0xDC4 + index * 24, 1, standing, skill, xp)

    player(0, 0, 0)
    yield "player", "alone", bytes(data), 0
    player(1, 1, 1)
    yield "player", "one win", bytes(data), 100
    player(2, 0, 0, 49)
    player(3, -1, 0)
    for guest in (2, 3):
        player(4, 2, 0, guest=guest)
        yield "player", f"exclude guest {guest}", bytes(data), 100
    player(4, 2, 0, guest=1)
    player(5, 3, 0, hopper=2)
    player(6, 4, 0, -1)
    yield "player", "exclude teammate, observer, guest, other hopper and unknown skill", bytes(data), 100
    player(15, 5, 1, 21)
    yield "player", "average including last slot", bytes(data), 104
    player(0, 0, -1)
    yield "player", "unplaced loss", bytes(data), -72
    player(0, 0, 0, xp=0x3FFFFFFF - 4)
    yield "player", "XP ceiling", bytes(data), 4

    data[0x12B] = 1  # team game
    player(0, 0, 0)
    team(0, 1)
    team(1, 0)
    team(5, 0)
    yield "player", "team standing replaces individual", bytes(data), -72
    player(0, 0, 0, xp=7)
    yield "player", "XP floor", bytes(data), -7
    team(0, 0)
    yield "player", "team tie", bytes(data), 0

    data[4] = 4  # clan hopper
    team(1, 1, -1)
    team(5, 1, -1)
    yield "clan", "no ranked opponent", bytes(data), 0
    team(15, 1, 21)
    yield "clan", "last slot", bytes(data), 108
    team(5, 0)
    yield "clan", "win and tie", bytes(data), 54
    team(0, 2)
    yield "clan", "loss average", bytes(data), -72
    team(15, 1, 25)
    yield "clan", "truncate negative average", bytes(data), -63
    team(0, 2, xp=3)
    yield "clan", "XP floor", bytes(data), -3
    team(0, 0, xp=0x3FFFFFFF)
    yield "clan", "XP ceiling", bytes(data), 0


def score_calls():
    for kind, _, record, _ in scores():
        yield "\tmemset(&results, 0, sizeof(results));"
        for i, value in enumerate(record):
            if value:
                yield f"\t((byte *)&results)[{i}] = {value};"
        yield f'\tprintf("%ld\\n", network_leaderboard_calculate_{kind}_experience_delta(&results, 0));'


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
        section("math/random_math.h", "#define RANDOM_A", "#define RANDOM_C 1013904223"),
        section("math/random_math.h", "#define advance_random_seed", "\n"),
        "#define random_seed_debug(...) ((void)0)",
        section("math/random_math.h", "inline short _random_range(unsigned long *seed, char const *purpose, "
                "char const *source_file, unsigned long source_line, short lower_bound, short upper_bound)\n{"),
        r"""
#ifndef _MSC_VER
#define __int64 long long
#endif
#define THIS_FILE __FILE__
#define OPENH2_NATIVE
#define csmemcpy memcpy
#define SIZEOF_BITS(value) (8 * sizeof(value))
#define NETWORK_EVENT(level, message) ((void)0)
typedef long e_map_id;
struct s_game_variant { byte data[304]; };
""",
        section("saved_games/playlist.h", "enum\n{\n\tk_playlist_name_length", "\n};"),
        # Both unused name fields store 16-bit characters, including on Linux.
        section("saved_games/playlist.h", "struct s_playlist_map_name\n", "\n};\n\n/* ---------- prototypes */")
        .replace("wchar_t name", "unsigned short name"),
        r"""
static_assert(sizeof(s_game_variant_playlist_entry) == 892);
static_assert(sizeof(s_game_variant_playlist) == 0x15CB8);
static s_game_variant_playlist source;
static unsigned long seed;
static long g_network_test_matchmaking_playlist_index, missing;
static unsigned long *get_local_random_seed_address() { return &seed; }
static e_hopper_status multiplayer_game_hopper_get_status(long) { return _hopper_status_ok; }
static bool multiplayer_game_hopper_file_map_exists(long map) { return missing && map != missing; }
static bool multiplayer_game_hopper_file_read_variant_playlist(long, s_game_variant_playlist *out)
{
	*out = source;
	return true;
}
""",
        section(playlist, "bool multiplayer_game_hopper_pick_game("),
        r"""
static void pick(long hopper, unsigned long initial, long override_index, long missing_map)
{
	seed = initial;
	g_network_test_matchmaking_playlist_index = override_index;
	missing = missing_map;
	e_map_id map = NONE;
	s_game_variant variant;
	memset(&variant, 0xFF, sizeof(variant));
	bool success = multiplayer_game_hopper_pick_game(hopper, &map, &variant);
	long index = success ? variant.data[0] : NONE;
	if (success)
	{
		assert(index < source.number_of_entries && map == source.entry[index].map_id);
		assert(!memcmp(&variant, &source.entry[index].variant, sizeof(variant)));
	}
	else
	{
		assert(map == NONE);
		for (byte value : variant.data)
			assert(value == 0xFF);
	}
	printf("%ld %lu\n", index, seed);
}
""",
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
		source.entry[i].map_id = entry.map_id;
		source.entry[i].preference = entry.preference;
		memset(&source.entry[i].variant, (int)i, sizeof(s_game_variant));
	}
	source.number_of_entries = default_playlist_count;
""",
        *(f"\tpick(hopper, {seed}, {override}, {missing});" for seed, override, missing in DRAWS),
        "\tif (hopper == 0)\n\t{",
        f"\t\tsource.number_of_entries = {len(WEIGHTS)};",
        *(f"\t\tsource.entry[{i}].preference = {weight};" for i, weight in enumerate(WEIGHTS)),
        *(f"\t\tpick(hopper, {seed}, {override}, {missing});" for seed, override, missing in LIMITS),
        "\t}\n}",
        "enum { " + section("game/game.h", "k_maximum_teams =", "\n") + " };",
        section("game/game.h", "struct s_player_identifier\n", "\n};"),
        section("game/game.h", "struct s_clan_identifier\n", "\n};"),
        section("networking/online/online.h", "enum\n{\n\tk_online_xuid_guest_mask", "\n};"),
        section("networking/online/online.h", "#pragma pack(push, 4)\nstruct s_xuid", "#pragma pack(pop)"),
        section("networking/online/online.h", "inline bool online_xuid_is_guest("),
        section("game/players.cpp", "bool player_identifier_is_guest(s_player_identifier const *player_id)\n{"),
        # Only the result prefix through teams and the configuration from team_index are read.
        "struct s_player_configuration { byte unused[124];",
        section("game/game.h", "char team_index;\n\tchar handicap_level;", "long hopper_experience;\n};"),
        section("game/game_results.h", "struct s_game_results_player_data\n", "s_clan_identifier clan_identifier;\n};"),
        r"""
struct s_game_results
{
	bool initialized, finalized, unreliable;
	e_network_game_hopper hopper_identifier;
	byte unused[0x12B - 8];
	bool team_game;
	byte unused2[0x384 - 0x12C];
	s_game_results_player_data players[k_maximum_players];
	s_game_results_team_data teams[k_maximum_teams];
};
static_assert(sizeof(s_game_results_player_data) == 164);
static_assert(__builtin_offsetof(s_game_results_player_data, identifier) == 2);
static_assert(sizeof(s_game_results_team_data) == 24);
static_assert(sizeof(s_game_results) == 0xDC4 + 16 * 24);
""",
        section(leaderboard, "long network_leaderboard_calculate_clan_experience_delta(\n"),
        section(leaderboard, "long network_leaderboard_calculate_player_experience_delta(\n"),
        section(hopper, "long c_hopper_configuration::get_maximum_match_skill_level("),
        section(hopper, "long c_hopper_configuration::get_minimum_match_skill_level("),
        r"""
#define MAX(a, b) ((a) > (b) ? (a) : (b))
static c_hopper_configuration hoppers[k_network_game_hopper_count];
static c_hopper_configuration const *multiplayer_game_hoppers_get_hopper_configuration(long hopper)
{
	return &hoppers[hopper];
}
struct c_network_matchmaking_composition
{
	long m_squad_count, m_player_count, m_player_skill_levels[4], m_player_squad_indices[4];
	long get_squad_maximum_skill_level(long) const;
	long get_player_adjusted_skill_level(long, e_network_game_hopper) const;
};
""",
        section("networking/session/network_session.cpp",
                "long c_network_matchmaking_composition::get_squad_maximum_skill_level("),
        section("networking/session/network_session.cpp",
                "long c_network_matchmaking_composition::get_player_adjusted_skill_level("),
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
	c_network_matchmaking_composition party = {2, 4, {0, 20, 49, NONE}, {0, 0, 1, 0}};
	for (long slot = 0; slot < 7; slot++)
		for (long player = 0; player < 4; player++)
			printf("%ld\n", party.get_player_adjusted_skill_level(player, slot));
	s_game_results results;
""",
        *score_calls(),
        r"""
	return 0;
}
"""))


class TUMatchmaking(unittest.TestCase):
    def check_draws(self, lines, slot, entries, cases):
        for case, expected in zip(cases, picks(entries, cases), strict=True):
            self.assertEqual(tuple(map(int, next(lines).split())), expected, f"hopper {slot} draw {case}")

    def test_defaults(self):
        lines = iter(run_probe(probe_source()).splitlines())
        for digest in (LEADERBOARD, HOPPERS):
            self.assertEqual(hashlib.sha256(bytes.fromhex(next(lines))).hexdigest(), digest)
        playlists = hashlib.sha256()
        for slot, count in enumerate(COUNTS):
            entries = []
            for _ in range(count):
                hopper, map_id, preference, variant = map(int, next(lines).split())
                self.assertEqual(hopper, slot)
                playlists.update(struct.pack("<4I", slot, map_id, preference, variant))
                entries.append((map_id, preference))
            if count:
                self.check_draws(lines, slot, entries, DRAWS)
            if slot == 0:
                self.check_draws(lines, slot, [(entries[i][0], w) for i, w in enumerate(WEIGHTS)], LIMITS)
        self.assertEqual(playlists.hexdigest(), PLAYLISTS)
        results = map(int, lines)
        for cases in (levels, deltas, order):
            for case, expected in cases():
                self.assertEqual(next(results), expected, f"{cases.__name__} {case}")
        for slot in range(7):
            self.assertEqual([next(results) for _ in range(4)], [14 if slot else 0, 20, 49, -1])
        for kind, case, _, expected in scores():
            self.assertEqual(next(results), expected, f"{kind} {case}")
        self.assertIsNone(next(results, None))
