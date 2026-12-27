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

bool is_debugger_present(void) { return false; }
void display_assert(char const *, char const *, long, bool) { CHECK(false); }
void system_exit(int) { CHECK(false); }
unsigned long system_milliseconds(void) { CHECK(false); return 0; }
void system_get_date_and_time(char *, short, bool) { CHECK(false); }
char const *tag_name_strip_path(char const *) { CHECK(false); return NULL; }

/* ---------- code */

static unsigned int bits(real value)
{
	unsigned int result;
	memcpy(&result, &value, sizeof(result));
	return result;
}

int main(void)
{
	game_time_initialize();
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
