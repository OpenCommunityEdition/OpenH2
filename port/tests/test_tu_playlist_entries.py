"""Exercise the TU hopper file reader and selection with local file results."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUPlaylist(unittest.TestCase):
    def test_playlist(self):
        source = "\n".join((
            r"""
#include <assert.h>
#include <string.h>
#define OPENH2_NATIVE
#define NONE (-1)
#define match_assert(file, line, expression) assert(expression)
#define NUMBEROF(a) (sizeof(a)/sizeof((a)[0]))
#define SIZEOF_BITS(value) (8 * sizeof(value))
#define NETWORK_EVENT(level, message) ((void)0)
#define PIN(v, a, b) ((v) < (a) ? (a) : (v) > (b) ? (b) : (v))
#define FLAG(bit) (1 << (bit))
#ifndef _MSC_VER
#define __int64 long long
#endif
typedef long e_network_game_hopper;
typedef long e_map_id;
struct s_game_variant { long value; };
""",
            section("saved_games/playlist.h", "enum\n{\n\tk_playlist_name_length", "\n};"),
            section("saved_games/playlist.h", "struct s_playlist_map_name\n", "\n};\n\n/* ---------- prototypes */"),
            r"""
enum { _permission_read_bit, _error_silent, _hopper_status_ok, k_maximum_hoppers = 16 };
static struct { bool valid() { return true; } bool ready() { return true; } } g_multiplayer_hopper_file_interface;
struct c_hopper_configuration {};
struct s_file_reference {};
struct s_hopper_verification_failure {};
static long closes, reports, g_network_test_matchmaking_playlist_index = NONE;
static bool verified = true, complete = true;
static s_game_variant_playlist file;
static bool multiplayer_game_hopper_file_hopper_is_valid(long) { return true; }
static void build_hopper_file_reference(s_file_reference *) {}
static bool file_exists(s_file_reference *) { return true; }
static bool file_open(s_file_reference *, long, unsigned long *) { return true; }
static bool file_set_position(s_file_reference *, long, bool) { return true; }
static bool file_read(s_file_reference *, long size, bool, void *out)
{
	assert(size == sizeof(file));
	memcpy(out, &file, size);
	return complete;
}
static void file_close(s_file_reference *) { closes++; }
static void error(long, const char *) {}
static void online_cheater_record_local_detection(void *, long) { reports++; }
static bool multiplayer_game_hopper_verify_playlist(long, s_game_variant_playlist *, s_hopper_verification_failure *) { return verified; }
static long multiplayer_game_hopper_get_status(long) { return _hopper_status_ok; }
static bool multiplayer_game_hopper_file_map_exists(long) { return true; }
static long get_local_random_seed_address() { return 0; }
static long _random_range(long, const char *, const char *, long, long, long upper) { return upper - 1; }
#define THIS_FILE __FILE__
""",
            section("game/multiplayer_game_hopper_file.cpp", "bool multiplayer_game_hopper_file_read_variant_playlist("),
            section("game/multiplayer_game_hopper.cpp", "bool multiplayer_game_hopper_pick_game("),
            r"""
int main()
{
	s_game_variant_playlist out = {};
	auto read = [&]() { return multiplayer_game_hopper_file_read_variant_playlist(0, &out); };
	assert(read() && !out.number_of_entries);
	file.number_of_entries = k_maximum_playlist_entries;
	file.entry[k_maximum_playlist_entries - 1].map_id = 17;
	s_game_variant variant;
	e_map_id map;
	assert(multiplayer_game_hopper_pick_game(0, &map, &variant) && map == 17);
	file.number_of_entries++;
	assert(!read() && !out.number_of_entries);
	file.number_of_entries = -1;
	assert(!read() && !out.number_of_entries);
	file.number_of_entries = 1;
	verified = false;
	assert(!read() && !out.number_of_entries && reports == 1);
	verified = true;
	assert(read() && out.number_of_entries == 1 && closes == 6);
	assert(!multiplayer_game_hopper_file_read_variant_playlist(k_maximum_hoppers, &out));
	assert(!out.number_of_entries && closes == 6);
	complete = false;
	assert(!read() && !out.number_of_entries && closes == 7 && reports == 1);
	assert(!multiplayer_game_hopper_file_read_variant_playlist(0, NULL));
}
""",
        ))
        run_probe(source)
