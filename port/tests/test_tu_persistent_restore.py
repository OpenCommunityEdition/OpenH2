"""Check the TU campaign restore caller without touching player storage."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUPersistentRestore(unittest.TestCase):
    def test_restore(self):
        game = "saved_games/game_state.cpp"
        files = "saved_games/saved_game_files.h"
        run_probe("\n".join((
            r"""
#include <assert.h>
#include <memory>
#include <string.h>
#define OPENH2_NATIVE
#define match_assert(...) ((void)0)
#define csmemcpy memcpy
#define error(...) ((void)0)
#define FLAG(bit) (1 << (bit))
#define BUILD_STRING "test"
typedef unsigned char byte;
typedef float real;
enum e_saved_game_file_error { _saved_game_file_error_unknown };
enum { _flush_networking_bit, _rebuild_players_bit };
struct game_options { char scenario_path[16]; };
""",
            section(game, "struct game_state_header\n", "\n};"),
            section(files, "struct s_mini_saved_game_io_completion\n", "\n};"),
            section(files, "struct s_saved_game_io_completion ", "\n};"),
            r"""
struct snapshot { game_state_header header; long tick; };
static snapshot live, pending;
const long k_game_state_file_size = sizeof(snapshot);
const bool k_tracked_build = true;
static bool recover_saved_games_hack;
static struct
{
	game_state_header *header;
	void *base_address;
	unsigned long allocation_size_checksum;
	bool loaded_from_persistent_storage;
} game_state_globals = {&live.header, &live, 7};
static struct { struct { long count; } structure_bsp_references; } scenario = {{1}};
static auto *global_scenario_get() { return &scenario; }
static game_options const *game_options_get() { return &live.header.options; }
static bool game_in_progress() { return true; }
static bool game_options_verify(game_options *) { return true; }
static bool shell_build_string_is_compatible(char const *s) { return !strcmp(s, BUILD_STRING); }
static bool game_options_match(game_options const *a, game_options const *b)
{
	return !strcmp(a->scenario_path, b->scenario_path);
}
static bool queued, complete, cancelled;
static long reads, prepares, before, after, saves;
static bool saved_game_file_read_auxilary_data_nonblocking(long file, void *header, long first,
	void *body, long rest, s_saved_game_io_completion *completion)
{
	assert(file == 3 && header != &live && first == sizeof(game_state_header));
	assert(body == (byte *)header + first && first + rest == sizeof(pending));
	if (!queued)
		return false;
	reads++;
	memcpy(header, &pending, first);
	if (complete)
		memcpy(body, (byte *)&pending + first, rest);
	completion->success = complete;
	completion->cancel = cancelled;
	completion->done = true;
	return true;
}
static void async_yield_until_done(bool volatile *done, bool) { assert(*done); }
static bool game_state_header_prepare_to_load(game_state_header *, bool, bool, bool *)
{
	prepares++;
	return true;
}
static void game_state_call_before_load_procs(long) { assert(live.tick == 1); before++; }
static void game_state_call_after_load_procs(long) { assert(live.tick == 2); after++; }
static void game_state_verify() {}
static void game_state_save() { saves++; }
static void main_menu_launch() { assert(false); }
""",
            section(game, "static bool game_state_header_valid(game_state_header *header)\n{"),
            section(game, "static bool game_state_header_matches(game_state_header const *current_header, game_state_header *file_header)\n{"),
            section(game, "static bool game_state_read_persistent_snapshot("),
            section(game, "void game_state_try_and_load_from_persistent_storage("),
            r"""
int main()
{
	char const name[] = "maps\\test";
	memcpy(live.header.map_name, name, sizeof(name));
	memcpy(live.header.build_number, BUILD_STRING, sizeof(BUILD_STRING));
	memcpy(live.header.options.scenario_path, name, sizeof(name));
	live.header.base_address = &live;
	live.header.allocation_size_checksum = 7;
	live.tick = 1;
	pending = live;
	pending.tick = 2;
	snapshot original = live;
	auto reject = [&]()
	{
		game_state_try_and_load_from_persistent_storage(3);
		assert(!memcmp(&original, &live, sizeof(live)));
		assert(!prepares && !before && !after && !saves && !game_state_globals.loaded_from_persistent_storage);
	};
	reject();
	queued = true;
	reject();
	complete = cancelled = true;
	reject();
	cancelled = false;
	pending.header.cache_file_checksum++;
	reject();
	pending.header = live.header;
	pending.header.base_address = nullptr;
	reject();
	pending.header.base_address = &live;
	pending.header.structure_bsp_index = 1;
	reject();
	pending.header.structure_bsp_index = 0;
	memset(pending.header.map_name, 'a', sizeof(pending.header.map_name));
	reject();
	pending.header = live.header;
	pending.header.options.scenario_path[0] = 'q';
	reject();
	pending.header = live.header;
	long previous = reads;
	game_state_try_and_load_from_persistent_storage(3);
	assert(reads == previous + 1 && prepares == 1 && before == 1 && after == 1 && saves == 1);
	assert(live.tick == 2 && game_state_globals.loaded_from_persistent_storage);
}
""",
        )))
