/* ---------- headers */

#include "cseries/cseries_windows.h"
#include "game/game.h"
#include "game/game_options.h"
#include "game/game_time.h"
#include "math/random_math.h"
#include "simulation/simulation_update.h"
#include "tu_memset.inc"
#undef THIS_FILE

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

#ifdef _WIN32
#define READ_VALUES scanf_s
#else
#define READ_VALUES scanf
#endif

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d failed: %s\n", __LINE__, #test); exit(1); } } while (0)

/* ---------- globals */

bool g_catch_exceptions = true;
static game_options options;
static unsigned long seed;
static long vblank_rate;
static bool cinematic;
static long available;
static bool match_remote;

static long rasterizer_get_vblank_rate(void) { return vblank_rate; }
#include "tu_time.inc"

static game_time_globals_definition clock_state;
static_assert(sizeof(clock_state) == 36);
static_assert(sizeof(player_action) == 0x5C);
static_assert(offsetof(simulation_update, valid_player_mask) == 8);
static_assert(offsetof(simulation_update, player_actions) == 12);
static_assert(offsetof(player_action, desired_facing_angles) == 4);
static_assert(offsetof(game_time_globals_definition, time) == 8);
static_assert(offsetof(game_time_globals_definition, leftover_ticks) == 16);

/* ---------- test services */

void *game_state_malloc(char const *, char const *, long size)
{
	CHECK(size == sizeof(clock_state));
	return &clock_state;
}

game_options const *game_options_get(void) { return &options; }
bool game_in_progress(void) { return true; }
bool game_is_networked(void) { return available >= 0; }
bool game_is_playback(void) { return false; }
bool simulation_in_progress(void) { return true; }
bool cinematic_in_progress(void) { return cinematic; }
bool movie_recording(void) { return false; }

long simulation_time_get_maximum_available(bool *match_remote_time)
{
	CHECK(available >= 0);
	*match_remote_time = match_remote;
	return available;
}

unsigned long *get_random_seed_address(void) { return &seed; }
void random_seed_debug(unsigned long *, char const *, char const *, char const *, unsigned long) {}

#ifdef DEBUG
bool is_debugger_present(void) { return false; }
#endif
void display_assert(char const *, char const *, long, bool) { CHECK(false); }
void system_exit(int) { CHECK(false); }
unsigned long system_milliseconds(void) { CHECK(false); return 0; }
void system_get_date_and_time(char *, short, bool) { CHECK(false); }
char const *tag_name_strip_path(char const *) { CHECK(false); return NULL; }

/* ---------- checkpoint observers */

static long save_step;
static short written_slot;
static bool const debug_game_save = false;

void console_printf(char const *, ...) { CHECK(false); }
void console_warning(char const *, ...) { CHECK(false); }
void game_state_call_before_save_procs(long flags) { CHECK(!flags && save_step++ == 0); }
void game_state_write_to_file(short index)
{
	CHECK(save_step++ == 1);
	written_slot = index;
}
void game_state_call_after_save_procs(long flags) { CHECK(!flags && save_step++ == 2); }
void main_time_reset(void) { CHECK(save_step++ == 3); }

#include "tu_checkpoints.inc"
static_assert(sizeof(game_state_header) == 0x1288);
static_assert(offsetof(s_game_state_globals, saved_game_valid) == 2);
static_assert(offsetof(s_game_state_globals, fallback_valid) == 3);
static_assert(offsetof(s_game_state_globals, current_saved_game_index) == 4);
static_assert(offsetof(s_game_state_globals, saved_game_headers) == 8);
static_assert(offsetof(s_game_state_globals, game_time_at_last_save) == 0x2518);
static_assert(offsetof(s_game_state_globals, number_of_bad_reverts) == 0x251C);
static_assert(offsetof(s_game_state_globals, header) == 0x2534);

static void check_checkpoints(short rate)
{
	game_state_header header = {};
	s_game_state_globals &state = game_state_globals;
	state.header = &header;
	options.game_tick_rate = rate;
	game_time_initialize_for_new_map();
	long tick, fill;
	while (READ_VALUES("%ld %ld", &tick, &fill) == 2)
	{
		clock_state.time = tick;
		save_step = 0;
		if (fill)
		{
			memset(&header, (int)fill, sizeof(header));
			game_state_save();
			CHECK(save_step == 4 && written_slot == state.current_saved_game_index);
		}
		else
		{
			game_state_prepare_for_revert();
			CHECK(!save_step);
		}
		printf("%d %d %d %d %lu", state.saved_game_valid, state.current_saved_game_index,
			state.fallback_valid, state.number_of_bad_reverts, state.game_time_at_last_save);
		for (game_state_header const &saved : state.saved_game_headers)
		{
			byte const *data = (byte const *)&saved;
			for (unsigned int i = 1; i < sizeof(saved); i++)
				CHECK(data[i] == data[0]);
			printf(" %d", data[0]);
		}
		printf("\n");
	}
	CHECK(feof(stdin));
	game_time_dispose_from_old_map();
	state.header = NULL;
}

/* ---------- code */

static unsigned int bits(real value)
{
	unsigned int result;
	memcpy(&result, &value, sizeof(result));
	return result;
}

int main(int argc, char **argv)
{
	game_time_initialize();
	if (argc == 2)
	{
		short rate = (short)atoi(argv[1]);
		CHECK(rate == 25 || rate == 30);
		check_checkpoints(rate);
		game_time_dispose();
		return 0;
	}
	long rate;
	while (READ_VALUES("%ld", &rate) == 1)
	{
		if (rate >= 0)
		{
			game_time_dispose_from_old_map();
			vblank_rate = rate;
			options.game_tick_rate = (short)main_time_get_native_tick_rate();
			seed = 42;
			game_time_initialize_for_new_map();
			CHECK(!game_time_get() && !game_time_get_paused() && clock_state.leftover_ticks == 0.0f);
		}

		simulation_update update = {};
		update.simulation_in_progress = true;
		unsigned int delta;
		long movie, paused, remote, limit, yaw, pitch;
		CHECK(READ_VALUES("%u %ld %ld %ld %ld %ld %ld %lu %ld %ld", &delta, &movie, &paused, &available,
			&remote, &limit, &options.game_mode, &update.valid_player_mask, &yaw, &pitch) == 10);
		cinematic = movie != 0;
		match_remote = remote != 0;
		update.player_actions[0].desired_facing_angles.yaw = (real)yaw;
		update.player_actions[0].desired_facing_angles.pitch = (real)pitch;
		game_time_set_paused(paused != 0);
		real world_dt, game_dt;
		long elapsed;
		memcpy(&world_dt, &delta, sizeof(delta));
		game_time_update(world_dt, &game_dt, &elapsed);
		CHECK(elapsed >= 0 && elapsed <= 10);
		long actual = limit < 0 || elapsed < limit ? elapsed : limit;
		for (long i = 0; i < actual; i++)
		{
			game_tick_pulse_random_seed_deterministic(&update);
			game_time_advance();
			printf("%ld %lu\n", game_time_get(), seed);
		}
		if (actual < elapsed)
			game_time_discard(elapsed, actual, &game_dt);
		printf("%ld %ld %u %u %ld %lu\n", game_tick_rate(), elapsed, bits(game_dt),
			bits(clock_state.leftover_ticks), game_time_get(), seed);
	}
	CHECK(feof(stdin));
	game_time_dispose_from_old_map();
	CHECK(!clock_state.initialized);
	game_time_dispose();
	return 0;
}
