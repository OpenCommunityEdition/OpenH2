#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "cutscene/cinematics.h"
#include "game/game.h"
#include "game/game_options.h"
#include "game/game_time.h"
#include "main/main_screenshot.h"
#include "main/main_time.h"
#include "math/real_math.h"
#include "saved_games/game_state.h"
#include "shell/shell.h"
#include "simulation/simulation.h"
#include "tag_files/tag_files.h"
#include <stdio.h>
#include <stdlib.h>

#undef memset

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\game_time.cpp"

#ifdef _XBOX
#define GAME_TIME_STATISTICS_FILE_NAME "d:\\game_time_statistics.txt"
#else
#define GAME_TIME_STATISTICS_FILE_NAME "game_time_statistics.txt"
#endif

/* ---------- types */

class c_report_directory
{
public:
	c_report_directory();
	char const *get_path();
	char const *get_path(char const *name);

private:
	char m_path[260];
	char m_full_path[260];
};

struct game_time_globals_definition
{
	bool initialized;
	bool paused;
	short tick_rate;
	real tick_length;
	long time;
	real speed;
	real leftover_ticks;
	real rate_scale_timer;
	real rate_scale_duration;
	real rate_scale_initial;
	real rate_scale_final;
	long unknown24;
	real unknown28;
};

struct s_game_time_statistics
{
	FILE *file;
	bool active;
	bool reset;
	bool first_line;
	unsigned long last_milliseconds;
};

/* ---------- prototypes */

bool game_time_initialized(void);
void game_time_set(long game_time);

void game_time_set_rate_scale_direct(real rate_scale);
static void game_time_statistics_start(void);
static void game_time_statistics_stop(void);

/* ---------- globals */

real debug_game_speed = 1.0f;
bool debug_pause_game;
bool debug_pause_game_active;
bool debug_game_time_lock;
bool debug_game_time_statistics;

static s_game_time_statistics game_time_statistics;
static game_time_globals_definition *game_time_globals;

/* ---------- code */

void game_time_initialize(void)
{
	game_time_globals = (game_time_globals_definition *)game_state_malloc("game time globals", NULL, sizeof(game_time_globals_definition));
	memset(game_time_globals, 0, sizeof(game_time_globals_definition));
}

bool game_time_initialized(void)
{
	return game_time_globals && game_time_globals->initialized;
}

void game_time_initialize_for_new_map(void)
{
	match_assert(THIS_FILE, 125, game_time_globals && !game_time_globals->initialized);
	memset(game_time_globals, 0, sizeof(game_time_globals_definition));
	game_time_globals->tick_rate = game_options_get()->game_tick_rate;
	match_assert(THIS_FILE, 131, game_time_globals->tick_rate>0);
	game_time_globals->tick_length = 1.0f / (real)game_time_globals->tick_rate;
	game_time_globals->speed = 1.0f;
	game_time_statistics_start();
	game_time_globals->initialized = true;
	game_time_globals->unknown28 = 0.0f;
}

void game_time_dispose_from_old_map(void)
{
	if (game_time_globals && game_time_globals->initialized)
	{
		game_time_statistics_stop();
		game_time_globals->initialized = false;
	}
}

void game_time_dispose(void)
{
}

real game_time_get_safe_in_seconds(void)
{
	if (game_time_globals && game_time_globals->initialized)
	{
		return game_ticks_to_seconds((real)game_time_globals->time);
	}

	return 0.0f;
}

long game_time_get(void)
{
	match_assert(THIS_FILE, 193, game_time_globals && game_time_globals->initialized);

	return game_time_globals->time;
}

void game_time_set(long game_time)
{
	match_assert(THIS_FILE, 203, game_time_globals && game_time_globals->initialized);
	match_assert(THIS_FILE, 205, game_is_networked() && !simulation_in_progress());
	match_assert(THIS_FILE, 208, game_time>=0);
	game_time_globals->time = game_time;
}

void game_time_discard(long desired_ticks, long actual_ticks, real *elapsed_game_dt)
{
	match_assert(THIS_FILE, 572, game_time_globals);
	match_assert(THIS_FILE, 573, game_time_globals->initialized);

	match_assert(THIS_FILE, 575, desired_ticks>0);
	match_assert(THIS_FILE, 576, actual_ticks<desired_ticks);
	match_assert(THIS_FILE, 577, elapsed_game_dt);

	if (actual_ticks == 0)
	{
		*elapsed_game_dt = 0.0f;
	}
	else
	{
		real lost_dt = game_ticks_to_seconds((real)(desired_ticks - actual_ticks));

		match_assert(THIS_FILE, 605, *elapsed_game_dt-lost_dt>-(_real_epsilon + game_tick_length()));
		*elapsed_game_dt = MAX(*elapsed_game_dt - lost_dt, 0.0f);
	}
}

void game_time_advance(void)
{
	match_assert(THIS_FILE, 616, game_time_globals);
	match_assert(THIS_FILE, 617, game_time_globals->initialized);

	game_time_globals->time++;
}

bool game_time_get_paused(void)
{
	match_assert(THIS_FILE, 626, game_time_globals);

	return game_time_globals->initialized && game_time_globals->paused;
}

void game_time_set_paused(bool paused)
{
	match_assert(THIS_FILE, 635, game_time_globals);
	match_assert(THIS_FILE, 636, game_time_globals->initialized);

	game_time_globals->paused = paused;
}

real game_time_get_speed(void)
{
	match_assert(THIS_FILE, 645, game_time_globals);
	match_assert(THIS_FILE, 646, game_time_globals->initialized);

	return game_time_globals->speed;
}

void game_time_set_speed(real speed)
{
	match_assert(THIS_FILE, 653, game_time_globals);
	match_assert(THIS_FILE, 654, game_time_globals->initialized);

	game_time_globals->speed = speed;
}

void game_time_set_rate_scale(real rate_scale_initial, real rate_scale_final, real interpolation_seconds)
{
	match_assert(THIS_FILE, 665, game_time_globals);
	match_assert(THIS_FILE, 666, game_time_globals->initialized);

	rate_scale_initial = PIN(rate_scale_initial, 0.2f, 5.0f);
	rate_scale_final = PIN(rate_scale_final, 0.2f, 5.0f);

	if (interpolation_seconds > 0.0f)
	{
		game_time_globals->rate_scale_timer = 0.0f;
		game_time_globals->rate_scale_duration = interpolation_seconds;
		game_time_globals->rate_scale_initial = rate_scale_initial;
		game_time_globals->rate_scale_final = rate_scale_final;
		game_time_set_rate_scale_direct(rate_scale_initial);
	}
	else
	{
		game_time_set_rate_scale_direct(rate_scale_final);
	}
}

long game_tick_rate(void)
{
	match_assert(THIS_FILE, 752, game_time_globals);
	match_assert(THIS_FILE, 753, game_time_globals->initialized);

	return game_time_globals->tick_rate;
}

real game_tick_length(void)
{
	match_assert(THIS_FILE, 760, game_time_globals);
	match_assert(THIS_FILE, 761, game_time_globals->initialized);

	return game_time_globals->tick_length;
}

real game_ticks_to_seconds(real ticks)
{
	match_assert(THIS_FILE, 768, game_time_globals);
	match_assert(THIS_FILE, 769, game_time_globals->initialized);

	return ticks * game_time_globals->tick_length;
}

long game_seconds_integer_to_ticks(long seconds)
{
	match_assert(THIS_FILE, 776, game_time_globals);
	match_assert(THIS_FILE, 777, game_time_globals->initialized);

	return seconds * game_time_globals->tick_rate;
}

real game_seconds_to_ticks_real(real seconds)
{
	match_assert(THIS_FILE, 784, game_time_globals);
	match_assert(THIS_FILE, 785, game_time_globals->initialized);

	return (real)game_time_globals->tick_rate * seconds;
}

/* the name is a guess */

static void game_time_statistics_stop(void)
{
	game_time_statistics.active = false;
}

__declspec(noinline) long game_tick_rate_scalar(void)
{
	match_assert(THIS_FILE, 744, game_time_globals);
	match_assert(THIS_FILE, 745, game_time_globals->initialized);

	return game_time_globals->tick_rate / 30;
}

long game_ticks_to_scaled_ticks(long ticks)
{
	return ticks * game_tick_rate_scalar();
}

long game_seconds_to_ticks_round(real seconds)
{
	match_assert(THIS_FILE, 792, game_time_globals);
	match_assert(THIS_FILE, 793, game_time_globals->initialized);

	real ticks = (real)game_time_globals->tick_rate * seconds;
	return ticks >= 0.0f ? (long)(ticks + 0.5f) : (long)(ticks - 0.5f);
}

void game_time_set_rate_scale_direct(real rate_scale)
{
	game_options const *options = game_options_get();
	real ticks = (real)options->game_tick_rate / MAX(rate_scale, 0.01f);
	long target_rate = ticks >= 0.0f ? (long)(ticks + 0.5f) : (long)(ticks - 0.5f);

	game_time_globals->tick_rate = (short)target_rate;
	game_time_globals->tick_length = 1.0f / (real)target_rate;
	game_time_globals->speed = ((real)options->game_tick_rate) / (real)target_rate;
	debug_game_speed = game_time_globals->speed;
}

real game_time_until_next_tick(void)
{
	match_assert(THIS_FILE, 799, game_time_globals);
	match_assert(THIS_FILE, 800, game_time_globals->initialized);

	return MAX(game_time_globals->tick_length - game_time_globals->leftover_ticks / (real)game_time_globals->tick_rate, 0.0f);
}

static void game_time_statistics_start(void)
{
	if (debug_game_time_statistics)
	{
		if (!game_time_statistics.file)
		{
			c_report_directory directory;
			fopen_s(&game_time_statistics.file, directory.get_path(GAME_TIME_STATISTICS_FILE_NAME), "w");
		}

		game_time_statistics.active = true;
		game_time_statistics.reset = true;
		game_time_statistics.first_line = true;
	}
}
