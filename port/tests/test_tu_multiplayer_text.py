"""Exercise TU multiplayer text with isolated game state and logging."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUMultiplayerText(unittest.TestCase):
    def test_multiplayer_string(self):
        run_probe("\n".join((
            r"""
#include <assert.h>
#include <wchar.h>
#include <limits.h>
#define OPENH2_NATIVE
#define MIN(a,b) ((a) < (b) ? (a) : (b))
#define MAX(a,b) ((a) > (b) ? (a) : (b))
#define match_assert(file, line, expression) assert(expression)
#define ustrlen wcslen
#define ustrchr wcschr
#define ustrncpy wmemcpy
#define ustrncmp wcsncmp
enum
{
	NONE = -1,
	_game_engine_event_type_general,
	_game_engine_general_event_game_start_team_notification,
	_game_engine_general_event_player_switched_team,
	k_multiplayer_team_count = 8
};
template<int size> struct c_static_wchar_string
{
	wchar_t const *text = L"";
	operator wchar_t const *() const { return text; }
	wchar_t const *get_string() const { return text; }
};
struct s_game_engine_event_data
{
	long cause_player_index, effect_player_index, cause_team_index, effect_team_index, event_type, event;
};
struct player_datum
{
	struct { long team_index; } configuration;
	long respawn_timer_seconds;
	struct { long remaining_lives; } multiplayer;
};
static player_datum *player_get(long) { return nullptr; }
static struct { int user_index; } render;
static long player_index_from_user_index(long) { return NONE; }
static struct game_engine
{
	long parse_multiplayer_string_token(wchar_t const *, long, s_game_engine_event_data const *, wchar_t *, long)
	{
		return 0;
	}
} engine;
static game_engine *current_game_engine() { return &engine; }
static struct { int round_timer_in_seconds; } globals;
static auto *game_engine_globals = &globals;
static struct { int score_to_win_round; } variant;
static auto *current_game_variant() { return &variant; }
static long game_engine_get_team_score(long) { return 5; }
static long game_engine_get_player_score(long) { return 5; }
static void game_engine_get_team_name(long, c_static_wchar_string<256> *s) { s->text = L"Green"; }
static void game_engine_get_player_name(long, c_static_wchar_string<256> *s) { s->text = L"Sam"; }
static void game_engine_get_score_string(long, c_static_wchar_string<256> *s) { s->text = L"Five"; }
static bool game_engine_has_teams() { return true; }
static bool game_engine_is_team_active(long) { return true; }
static long calls;
static long usnprintf(wchar_t *output, long available, wchar_t const *format, wchar_t const *text)
{
	assert(available > 0 && !wcscmp(format, L"%s"));
	++calls;
	long length = wcslen(text);
	wmemcpy(output, text, MIN(length, available));
	return length;
}
static long usnprintf(wchar_t *, long, wchar_t const *, long) { assert(false); return 0; }
""",
            section("game/game_engine_util.cpp", "static long parse_multiplayer_string_token(wchar_t const *token, "
                    "long token_length, s_game_engine_event_data const *event_data, wchar_t *destination, "
                    "long available_characters_to_write)\n{"),
            section("game/game_engine_util.cpp", "void build_multiplayer_string("),
            r"""
int main()
{
	wchar_t output[9] = L"........";
	build_multiplayer_string(L"Test", nullptr, 0, output);
	assert(output[0] == L'.');
	build_multiplayer_string(nullptr, nullptr, 8, output);
	assert(!output[0]);
	output[0] = L'.';
	build_multiplayer_string(L"Test", nullptr, 1, output);
	assert(!*output && output[1] == L'.');
	build_multiplayer_string(L"Hello", nullptr, 4, output);
	assert(!wcscmp(output, L"Hel") && output[4] == L'.');
	build_multiplayer_string(L"Test#score_to_win", nullptr, 5, output);
	assert(!wcscmp(output, L"Test") && !calls);
	build_multiplayer_string(L"A#score_to_win", nullptr, 4, output);
	assert(!wcscmp(output, L"AFi") && calls == 1);
	build_multiplayer_string(L"X#local_spawn_time", nullptr, 8, output);
	assert(!wcscmp(output, L"X") && calls == 1);
	build_multiplayer_string(L"#local_spawn_time No", nullptr, 8, output);
	assert(!wcscmp(output, L"No") && calls == 1);
	build_multiplayer_string(L"A#score_to_win!", nullptr, 7, output);
	assert(!wcscmp(output, L"AFive!") && calls == 2);
	build_multiplayer_string(L"#cause_team_opponent_score", nullptr, 7, output);
	assert(!wcscmp(output, L"#cause") && calls == 2);
	s_game_engine_event_data event = {};
	build_multiplayer_string(L"#cause_team_opponent_score", &event, 7, output);
	assert(!wcscmp(output, L"Five") && calls == 3);
}
""",
        )))

    def test_event_log(self):
        network = "networking/network_event.cpp"
        run_probe("\n".join((
            r"""
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define OPENH2_NATIVE
enum { _error_category_networking, _error_log };
static int calls;
static struct { bool halt_on_critical_events; } network_globals;
#define match_vassert(file, line, expression, message) assert(false)
#define csnzprintf snprintf
static void error(int category, int level, char const *format, char const *text)
{
	assert(category == _error_category_networking && level == _error_log && !strcmp(format, "%s"));
	assert(!strcmp(text, "critical network event encountered: 100% complete"));
	++calls;
}
int main()
{
	char const *message = "100% complete";
""",
            section(network, "enum\n{\n\tk_network_event_maximum_length", "\n};"),
            section(network, "static bool ignore_critical_events = false;", "\n\t\t\t}"),
            "assert(calls == 1);\n}",
        )))
