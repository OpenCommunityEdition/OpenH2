/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "cutscene/cinematics.h"
#include "game/game.h"
#include "game/game_options.h"
#include "game/game_time.h"
#include "main/main_screenshot.h"
#include "math/real_math.h"
#include "saved_games/game_state.h"
#include "simulation/simulation.h"
#include "tag_files/tag_files.h"
#include <stdio.h>
#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\game\\game_time.cpp"

#ifdef _XBOX
#define GAME_TIME_STATISTICS_FILE_NAME "d:\\game_time_statistics.txt"
#else
#define GAME_TIME_STATISTICS_FILE_NAME "game_time_statistics.txt"
#endif

/* ---------- types */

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

static void game_time_set_rate_scale_direct(real rate_scale);
static void game_time_statistics_start(void);
static void game_time_statistics_frame(real world_dt, real game_dt, real ticks_desired, long ticks_target, long ticks_limit, long ticks_available, long ticks_elapsed, real ticks_leftover, bool discontinuity);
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
	csmemset(game_time_globals, 0, sizeof(game_time_globals_definition));
}

bool game_time_initialized(void)
{
	return game_time_globals && game_time_globals->initialized;
}

void game_time_initialize_for_new_map(void)
{
	match_assert(THIS_FILE, 110, game_time_globals && !game_time_globals->initialized);
	csmemset(game_time_globals, 0, sizeof(game_time_globals_definition));
	game_time_globals->tick_rate = game_options_get()->game_tick_rate;
	match_assert(THIS_FILE, 116, game_time_globals->tick_rate>0);
	game_time_globals->tick_length = 1.0f / (real)game_time_globals->tick_rate;
	game_time_globals->speed = 1.0f;
	game_time_statistics_start();
	game_time_globals->initialized = true;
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
	match_assert(THIS_FILE, 158, game_time_globals && game_time_globals->initialized);

	return game_time_globals->time;
}

void game_time_set(long game_time)
{
	match_assert(THIS_FILE, 168, game_time_globals && game_time_globals->initialized);
	match_assert(THIS_FILE, 169, game_is_networked() && !simulation_in_progress());

	match_assert(THIS_FILE, 171, game_time>=0);
	game_time_globals->time = game_time;
}

void game_time_update(real world_dt, real *elapsed_game_dt, long *elapsed_game_ticks)
{
	real game_dt = 0.0f;
	real game_ticks_desired = 0.0f;
	long game_ticks_target = 0;
	long game_ticks_limit = 0;
	long game_ticks_available = 0;
	long game_ticks_elapsed = 0;
	real game_ticks_leftover = 0.0f;
	bool game_time_discontinuity = false;

	if (debug_pause_game != debug_pause_game_active)
	{
		game_time_set_paused(debug_pause_game);
		debug_pause_game_active = debug_pause_game;
	}

	if (debug_game_speed != game_time_get_speed())
	{
		game_time_set_speed(debug_game_speed);
	}

	if (game_in_progress() && game_time_globals->rate_scale_duration > 0.0f)
	{
		game_time_globals->rate_scale_timer += world_dt;

		if (game_time_globals->rate_scale_timer < game_time_globals->rate_scale_duration)
		{
			real fraction = game_time_globals->rate_scale_timer / game_time_globals->rate_scale_duration;
			real rate_scale = (1.0f - fraction) * game_time_globals->rate_scale_initial + fraction * game_time_globals->rate_scale_final;

			game_time_set_rate_scale_direct(rate_scale);
		}
		else
		{
			game_time_set_rate_scale_direct(game_time_globals->rate_scale_final);
			game_time_globals->rate_scale_duration = 0.0f;
		}
	}

	if (game_in_progress() && !game_time_globals->paused && game_time_get_speed() > 0.0f)
	{
		bool match_network_time = false;
		bool match_world_time = false;

		if (cinematic_in_progress())
		{
			match_world_time = true;
		}

		if (game_is_networked() || game_is_playback())
		{
			game_ticks_limit = simulation_time_get_maximum_available(&match_network_time);
		}
		else
		{
			game_ticks_limit = 5 * game_time_globals->tick_rate;
		}

		if (match_network_time || match_world_time)
		{
		}
		else
		{
			real speed_limit = PIN(game_time_get_speed(), 1.0f, 5.0f);
			long speed_limit_ticks = real_to_long_round(2.0f * speed_limit);

			game_ticks_limit = MIN(game_ticks_limit, speed_limit_ticks);
		}

		if (debug_game_time_lock || movie_recording())
		{
			game_dt = game_time_globals->tick_length;
			game_ticks_desired = 1.0f;
			game_ticks_target = 1;
		}
		else
		{
			game_dt = game_time_get_speed() * world_dt;
			game_ticks_desired = (real)game_time_globals->tick_rate * game_dt + game_time_globals->leftover_ticks;
			game_ticks_target = real_to_long_chop(game_ticks_desired);
		}

		if (match_network_time)
		{
			long const backoff_time = 1;
			long const easein_time = 6;

			if (game_ticks_target > game_ticks_limit)
			{
				game_ticks_elapsed = MAX(0, game_ticks_limit - backoff_time);
				game_time_discontinuity = true;
			}
			else if (game_ticks_target + backoff_time + easein_time < game_ticks_limit)
			{
				game_ticks_elapsed = MAX(0, game_ticks_limit - backoff_time);
				game_time_discontinuity = true;
			}
			else if (game_ticks_target + backoff_time < game_ticks_limit)
			{
				game_ticks_elapsed = game_ticks_target + backoff_time;
				game_time_discontinuity = true;
			}
			else if (game_ticks_target + backoff_time > game_ticks_limit)
			{
				game_ticks_elapsed = MAX(0, game_ticks_target - backoff_time);
				game_time_discontinuity = true;
			}
			else
			{
				game_ticks_elapsed = game_ticks_target;
			}
		}
		else if (game_ticks_target > game_ticks_limit)
		{
			game_ticks_elapsed = game_ticks_limit;
			game_time_discontinuity = true;
		}
		else
		{
			game_ticks_elapsed = game_ticks_target;
		}

		match_assert(THIS_FILE, 362, game_ticks_elapsed>=0 && game_ticks_elapsed<=game_ticks_limit);

		if (game_time_discontinuity)
		{
			game_ticks_elapsed = game_ticks_limit;
			game_dt = (real)game_ticks_elapsed * game_time_globals->tick_length;
		}
		else
		{
			game_ticks_leftover = game_ticks_desired - (real)game_ticks_elapsed;

			match_assert(THIS_FILE, 387, abs(game_ticks_elapsed - game_ticks_target)<=1);
			match_assert(THIS_FILE, 388, game_ticks_leftover>=-1.0f && game_ticks_leftover<=2.0f);
		}
	}

	game_time_statistics_frame(world_dt, game_dt, game_ticks_desired, game_ticks_target, game_ticks_limit, game_ticks_available, game_ticks_elapsed, game_ticks_leftover, game_time_discontinuity);

	game_time_globals->leftover_ticks = game_ticks_leftover;

	if (elapsed_game_dt)
	{
		*elapsed_game_dt = game_dt;
	}

	if (elapsed_game_ticks)
	{
		*elapsed_game_ticks = game_ticks_elapsed;
	}
}

void game_time_discard(long desired_ticks, long actual_ticks, real *elapsed_game_dt)
{
	match_assert(THIS_FILE, 413, game_time_globals);
	match_assert(THIS_FILE, 414, game_time_globals->initialized);

	match_assert(THIS_FILE, 416, desired_ticks>0);
	match_assert(THIS_FILE, 417, actual_ticks<desired_ticks);
	match_assert(THIS_FILE, 418, elapsed_game_dt);

	if (actual_ticks == 0)
	{
		*elapsed_game_dt = 0.0f;
	}
	else
	{
		real lost_dt = game_ticks_to_seconds((real)(desired_ticks - actual_ticks));

		match_assert(THIS_FILE, 441, *elapsed_game_dt-lost_dt>-_real_epsilon);
		*elapsed_game_dt = MAX(*elapsed_game_dt - lost_dt, 0.0f);
	}
}

void game_time_advance(void)
{
	match_assert(THIS_FILE, 452, game_time_globals);
	match_assert(THIS_FILE, 453, game_time_globals->initialized);

	game_time_globals->time++;
}

bool game_time_get_paused(void)
{
	match_assert(THIS_FILE, 462, game_time_globals);

	return game_time_globals->initialized && game_time_globals->paused;
}

void game_time_set_paused(bool paused)
{
	match_assert(THIS_FILE, 469, game_time_globals);
	match_assert(THIS_FILE, 470, game_time_globals->initialized);

	game_time_globals->paused = paused;
}

real game_time_get_speed(void)
{
	match_assert(THIS_FILE, 479, game_time_globals);
	match_assert(THIS_FILE, 480, game_time_globals->initialized);

	return game_time_globals->speed;
}

void game_time_set_speed(real speed)
{
	match_assert(THIS_FILE, 487, game_time_globals);
	match_assert(THIS_FILE, 488, game_time_globals->initialized);

	game_time_globals->speed = speed;
}

void game_time_set_rate_scale(real rate_scale_initial, real rate_scale_final, real interpolation_seconds)
{
	match_assert(THIS_FILE, 499, game_time_globals);
	match_assert(THIS_FILE, 500, game_time_globals->initialized);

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

static void game_time_set_rate_scale_direct(real rate_scale)
{
	game_options const *options = game_options_get();
	long target_rate = real_to_long_round((real)options->game_tick_rate / MAX(rate_scale, 0.01f));

	game_time_globals->tick_rate = (short)target_rate;
	game_time_globals->tick_length = 1.0f / (real)target_rate;
	game_time_globals->speed = ((real)options->game_tick_rate) / (real)target_rate;
	debug_game_speed = game_time_globals->speed;
}

long game_tick_rate(void)
{
	match_assert(THIS_FILE, 546, game_time_globals);
	match_assert(THIS_FILE, 547, game_time_globals->initialized);

	return game_time_globals->tick_rate;
}

real game_tick_length(void)
{
	match_assert(THIS_FILE, 554, game_time_globals);
	match_assert(THIS_FILE, 555, game_time_globals->initialized);

	return game_time_globals->tick_length;
}

real game_ticks_to_seconds(real ticks)
{
	match_assert(THIS_FILE, 562, game_time_globals);
	match_assert(THIS_FILE, 563, game_time_globals->initialized);

	return ticks * game_time_globals->tick_length;
}

long game_seconds_integer_to_ticks(long seconds)
{
	match_assert(THIS_FILE, 570, game_time_globals);
	match_assert(THIS_FILE, 571, game_time_globals->initialized);

	return seconds * game_time_globals->tick_rate;
}

real game_seconds_to_ticks_real(real seconds)
{
	match_assert(THIS_FILE, 578, game_time_globals);
	match_assert(THIS_FILE, 579, game_time_globals->initialized);

	return (real)game_time_globals->tick_rate * seconds;
}

long game_seconds_to_ticks_round(real seconds)
{
	match_assert(THIS_FILE, 586, game_time_globals);
	match_assert(THIS_FILE, 587, game_time_globals->initialized);

	return real_to_long_round((real)game_time_globals->tick_rate * seconds);
}

static void game_time_statistics_start(void)
{
	if (debug_game_time_statistics)
	{
		if (!game_time_statistics.file)
		{
			game_time_statistics.file = fopen(GAME_TIME_STATISTICS_FILE_NAME, "w");
		}

		game_time_statistics.active = true;
		game_time_statistics.reset = true;
		game_time_statistics.first_line = true;
	}
}

static void game_time_statistics_frame(real world_dt, real game_dt, real ticks_desired, long ticks_target, long ticks_limit, long ticks_available, long ticks_elapsed, real ticks_leftover, bool discontinuity)
{
	if (game_time_statistics.active)
	{
		short milliseconds_elapsed;

		if (game_time_statistics.reset)
		{
			game_time_statistics.last_milliseconds = system_milliseconds();
			game_time_statistics.reset = false;
		}

		{
			unsigned long milliseconds = system_milliseconds();

			milliseconds_elapsed = (short)(milliseconds - game_time_statistics.last_milliseconds);
			game_time_statistics.last_milliseconds = milliseconds;
		}

		if (game_time_statistics.file)
		{
			if (game_time_statistics.first_line)
			{
				char date_string[256];

				system_get_date_and_time(date_string, sizeof(date_string), false);
				fprintf(game_time_statistics.file, "\nSTATISTICS FOR %s %s\n", tag_name_strip_path(game_options_get()->scenario_path), date_string);
				fprintf(game_time_statistics.file, "  time= game time, msec= milliseconds elapsed, w-dt= elapsed world dt, g-dt= elapsed game dt\n");
				fprintf(game_time_statistics.file, "  ticks= real desired ticks, tgt= target updates, lim= limit of updates, avl= currently available updates\n");
				fprintf(game_time_statistics.file, "  ela= actual elapsed ticks, left= leftover fractional tick, d= discontinuity\n");
				fprintf(game_time_statistics.file, "\n");
				fprintf(game_time_statistics.file, "  time msec  w-dt  g-dt    ticks tgt lim avl     ela   left (d)\n");
				game_time_statistics.first_line = false;
			}

			fprintf(game_time_statistics.file, "%6d %4d %5.3f %5.3f    %5.2f %3d %3d %3d     %3d %6.3f  %s\n",
				game_time_globals->time, milliseconds_elapsed, world_dt, game_dt, ticks_desired,
				ticks_target, ticks_limit, ticks_available, ticks_elapsed, ticks_leftover,
				discontinuity ? "*" : " ");
		}
	}
}

static void game_time_statistics_stop(void)
{
	game_time_statistics.active = false;
}
